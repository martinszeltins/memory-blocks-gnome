/* The playing field: game rules, animation and drawing.
 *
 * This follows the 1991 program closely.  It draws into a plain pixel buffer
 * the size of the original client area, using the original's coordinates, and
 * that buffer is then shown without any smoothing. */

#include "mb-board.h"
#include "sysfont.h"

#define TILE_W       63
#define TILE_H       75
#define PITCH_X      75
#define PITCH_Y      75
#define LEFT         16
#define TOP          10
#define BOTTOM       6
#define STATUS_H     24
#define STATUS_TEXT  4
#define MAX_TILES    60
#define PICTURES     32

#ifndef FRAME_MS             /* the tests run faster */
#define FRAME_MS     50     /* one step of a turning or shrinking tile */
#define MATCH_MS     200    /* a pair stays visible this long */
#endif
#define TIMER_MS     500

enum { SPRITE_FLIP = 0, SPRITE_FACE = 4, SPRITE_REMOVE = 36, N_SPRITES = 41, SPRITE_GONE = -1 };
enum { DOWN, UP, GONE };
typedef enum { EV_CLICK, EV_NEW, EV_BIG, EV_PLAYERS, EV_COLOR } EventType;
typedef enum { ANIM_NONE, ANIM_FLIP, ANIM_HOLD, ANIM_REMOVE } Anim;

typedef struct { EventType type; int a, b; } Event;
typedef struct { int state, slot; } Tile;

struct _MbBoard
{
  GtkWidget     parent_instance;

  guint32      *sprites[2];             /* mono, color */
  guint32      *pixels;
  int           width, height;
  GdkTexture   *texture;

  gboolean      big, color;
  int           players;
  int           cols, rows, n_tiles;
  Tile          tiles[MAX_TILES];
  int           pictures[PICTURES];
  guint32       seed;

  int           first, second;          /* open tiles, or -1 */

  /* One player */
  gint64        started;                /* -1 until the first click */
  int           seconds, pairs, matched;
  /* Two players */
  int           turn, score[2];
  int           flash;

  Anim          anim;
  int           frame;
  int           turning_up, turning_down[2];
  gboolean      pair_flipped;
  gint64        deadline;
  guint         anim_id, timer_id;
  gboolean      timer_pending;
  GQueue        events;
};

G_DEFINE_FINAL_TYPE (MbBoard, mb_board, GTK_TYPE_WIDGET)

enum { GAME_WON, N_SIGNALS };
static guint signals[N_SIGNALS];

static void run_events (MbBoard *self);

/* ---- Random numbers: the original's generator ---- */

static int
random_below (MbBoard *self, int n)
{
  self->seed = self->seed * 0x343fdu + 0x269ec3u;
  return ((self->seed >> 16) * (guint) n) >> 16;
}

static void
seed_random (MbBoard *self)
{
  g_autoptr (GDateTime) now = g_date_time_new_now_local ();
  double s = g_date_time_get_hour (now) * 3600 + g_date_time_get_minute (now) * 60 + g_date_time_get_seconds (now);
  guint ticks = (guint) (s * 1193182.0 / 65536.0) & 0xffff;   /* the BIOS clock */

  self->seed = ticks << 16 | ticks;
}

/* ---- Drawing ---- */

static void
changed (MbBoard *self)
{
  g_clear_object (&self->texture);
  gtk_widget_queue_draw (GTK_WIDGET (self));
}

static void
fill (MbBoard *self, int x, int y, int w, int h, guint32 color)
{
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++)
      self->pixels[j * self->width + i] = color;
}

static guint32
background (MbBoard *self)
{
  return self->color ? 0xff00ffff : 0xffffffff;
}

static void
draw_sprite (MbBoard *self, int tile, int sprite)
{
  int x = LEFT + tile % self->cols * PITCH_X;
  int y = TOP + tile / self->cols * PITCH_Y;

  if (sprite == SPRITE_GONE)
    fill (self, x, y, TILE_W, TILE_H, background (self));
  else
    for (int j = 0; j < TILE_H; j++)
      memcpy (self->pixels + (y + j) * self->width + x,
              self->sprites[self->color] + j * TILE_W * N_SPRITES + sprite * TILE_W,
              TILE_W * sizeof (guint32));
  changed (self);
}

static int
face_sprite (MbBoard *self, int tile)
{
  return SPRITE_FACE + self->pictures[self->tiles[tile].slot];
}

static int
text_width (const char *s)
{
  int w = 0;

  for (; *s; s++)
    w += sysfont[*s - SYSFONT_FIRST].width;
  return w;
}

static void
draw_text (MbBoard *self, int x, const char *s, guint32 color)
{
  int y = self->height - STATUS_H + STATUS_TEXT;

  for (; *s; s++)
    {
      int g = *s - SYSFONT_FIRST;

      for (int j = 0; j < SYSFONT_HEIGHT; j++)
        for (int i = 0; i < sysfont[g].width; i++)
          if (sysfont[g].rows[j] & (0x8000 >> i))
            self->pixels[(y + j) * self->width + x + i] = color;
      x += sysfont[g].width;
    }
}

static gboolean
game_over (MbBoard *self)
{
  int found = self->players == 1 ? self->matched : self->score[0] + self->score[1];

  return found == self->n_tiles / 2;
}

/* The number is four characters wide and the thousands are never shown as 0 */
static char *
label (const char *text, int n)
{
  return g_strdup_printf ("%s%4d", text, MIN (n, 9999));
}

static void
draw_status (MbBoard *self)
{
  const guint32 yellow = 0xffffff00, magenta = 0xffff00ff, black = 0xff000000, white = 0xffffffff;
  int margin = sysfont['X' - SYSFONT_FIRST].width;
  gboolean over = game_over (self);
  guint32 fg = black, bg = white;

  /* The original steps through its two color pairs on every redraw, not only
   * once the game is over, so either one can come first. */
  if (over)
    {
      fg = self->color ? (self->flash ? yellow : magenta) : (self->flash ? white : black);
      bg = self->color ? (self->flash ? magenta : yellow) : (self->flash ? black : white);
    }
  self->flash = !self->flash;

  fill (self, 0, self->height - STATUS_H, self->width, STATUS_H, bg);

  if (self->players == 1)
    {
      g_autofree char *time = label ("Time: ", self->seconds);
      g_autofree char *pairs = label ("       Total Pairs Flipped:", self->pairs);
      g_autofree char *text = g_strconcat (time, pairs, NULL);

      draw_text (self, self->width - margin - text_width (text), text, fg);
    }
  else
    {
      const guint32 gray = 0xffa6a6a6;
      g_autofree char *one = label ("Player 1 Matches:", self->score[0]);
      g_autofree char *two = label ("Player 2 Matches:", self->score[1]);

      draw_text (self, margin, one, over || self->turn == 0 ? fg : gray);
      draw_text (self, self->width - margin - text_width (two), two, over || self->turn == 1 ? fg : gray);
    }

  fill (self, 0, self->height - STATUS_H, self->width, 1, black);
  changed (self);
}

static void
draw_everything (MbBoard *self)
{
  fill (self, 0, 0, self->width, self->height, background (self));
  for (int i = 0; i < self->n_tiles; i++)
    if (self->tiles[i].state != GONE)
      draw_sprite (self, i, self->tiles[i].state == UP ? face_sprite (self, i) : SPRITE_FLIP);
  draw_status (self);
}

/* ---- Game ---- */

static void
place (MbBoard *self, int slot)
{
  int i = random_below (self, self->n_tiles);

  while (self->tiles[i].state != GONE)
    i = (i + 1) % self->n_tiles;
  self->tiles[i] = (Tile) { DOWN, slot };
}

static void
start_game (MbBoard *self)
{
  int width, height;
  gboolean taken[PICTURES] = { FALSE, };

  self->cols = self->big ? 10 : 6;
  self->rows = self->big ? 6 : 5;
  self->n_tiles = self->cols * self->rows;
  for (int i = 0; i < self->n_tiles; i++)
    self->tiles[i].state = GONE;
  for (int i = 0; i < self->n_tiles / 2; i++)
    {
      place (self, i);
      place (self, i);
    }
  for (int picture = 0; picture < PICTURES; picture++)
    {
      int i = random_below (self, PICTURES);

      while (taken[i])
        i = (i + 1) % PICTURES;
      taken[i] = TRUE;
      self->pictures[i] = picture;
    }

  self->first = self->second = -1;
  self->started = -1;
  self->seconds = self->pairs = self->matched = 0;
  self->turn = self->score[0] = self->score[1] = 0;

  width = LEFT + self->cols * PITCH_X;
  height = TOP + self->rows * PITCH_Y + BOTTOM + STATUS_H;
  if (width != self->width || height != self->height)
    {
      self->width = width;
      self->height = height;
      g_free (self->pixels);
      self->pixels = g_new (guint32, width * height);
      gtk_widget_queue_resize (GTK_WIDGET (self));
    }
  draw_everything (self);
}

static int
elapsed_seconds (MbBoard *self)
{
  return (g_get_monotonic_time () - self->started) / G_USEC_PER_SEC;
}

/* Two different tiles have been turned over and the animation is finished */
static void
pair_done (MbBoard *self, gboolean match)
{
  if (self->players == 2)
    {
      if (match)
        self->score[self->turn]++;
      else
        self->turn = !self->turn;
      draw_status (self);
      return;
    }

  self->pairs++;
  self->matched += match;
  self->seconds = elapsed_seconds (self);
  draw_status (self);
  if (game_over (self))
    g_signal_emit (self, signals[GAME_WON], 0, self->big, self->seconds, self->pairs);
}

static void
draw_frame (MbBoard *self)
{
  if (self->anim == ANIM_FLIP)
    {
      if (self->turning_up >= 0)
        draw_sprite (self, self->turning_up,
                     self->frame < 3 ? SPRITE_FLIP + 1 + self->frame : face_sprite (self, self->turning_up));
      for (int i = 0; i < 2; i++)
        if (self->turning_down[i] >= 0)
          draw_sprite (self, self->turning_down[i], SPRITE_FLIP + 3 - self->frame);
    }
  else if (self->anim == ANIM_REMOVE)
    {
      int sprite = self->frame < 5 ? SPRITE_REMOVE + self->frame : SPRITE_GONE;

      draw_sprite (self, self->first, sprite);
      draw_sprite (self, self->second, sprite);
    }
}

static gboolean anim_step (gpointer data);

static void
anim_wait (MbBoard *self, int ms)
{
  gint64 now = g_get_monotonic_time ();

  /* Keep to the schedule even if a wakeup came late */
  self->deadline = MAX (self->deadline + ms * 1000, now);
  self->anim_id = g_timeout_add_full (G_PRIORITY_HIGH, (self->deadline - now + 999) / 1000, anim_step, self, NULL);
}

static void
anim_start (MbBoard *self, Anim anim)
{
  self->anim = anim;
  self->frame = 0;
  draw_frame (self);
  anim_wait (self, anim == ANIM_HOLD ? MATCH_MS : FRAME_MS);
}

static void
anim_finished (MbBoard *self)
{
  Anim anim = self->anim;

  self->anim = ANIM_NONE;
  if (anim == ANIM_FLIP && self->pair_flipped)
    {
      if (self->tiles[self->first].slot == self->tiles[self->second].slot)
        {
          anim_start (self, ANIM_HOLD);
          return;
        }
      pair_done (self, FALSE);
    }
  else if (anim == ANIM_HOLD)
    {
      self->tiles[self->first].state = self->tiles[self->second].state = GONE;
      anim_start (self, ANIM_REMOVE);
      return;
    }
  else if (anim == ANIM_REMOVE)
    {
      self->first = self->second = -1;
      pair_done (self, TRUE);
    }
  run_events (self);
}

static gboolean
anim_step (gpointer data)
{
  MbBoard *self = data;
  int last = self->anim == ANIM_FLIP ? 3 : self->anim == ANIM_REMOVE ? 5 : 0;

  self->anim_id = 0;
  if (self->frame < last)
    {
      self->frame++;
      draw_frame (self);
      /* Nothing waits after the last, empty, frame of a removal */
      if (!(self->anim == ANIM_REMOVE && self->frame == last))
        {
          anim_wait (self, FRAME_MS);
          return G_SOURCE_REMOVE;
        }
    }
  anim_finished (self);
  return G_SOURCE_REMOVE;
}

static void
flip (MbBoard *self, int up, int down1, int down2, gboolean completes_pair)
{
  self->turning_up = up;
  self->turning_down[0] = down1;
  self->turning_down[1] = down2;
  self->pair_flipped = completes_pair;
  if (up >= 0)
    self->tiles[up].state = UP;
  for (int i = 0; i < 2; i++)
    if (self->turning_down[i] >= 0)
      self->tiles[self->turning_down[i]].state = DOWN;
  self->deadline = g_get_monotonic_time ();
  anim_start (self, ANIM_FLIP);
}

/* The clickable area reaches from one row to the next, as in the original */
static int
tile_at (MbBoard *self, int x, int y)
{
  x -= LEFT;
  y -= TOP;
  if (x < 0 || y < 0 || x / PITCH_X >= self->cols || y / PITCH_Y >= self->rows || x % PITCH_X >= TILE_W)
    return -1;
  return y / PITCH_Y * self->cols + x / PITCH_X;
}

static void
click (MbBoard *self, int x, int y)
{
  int tile, first = self->first, second = self->second;

  /* Any click starts the clock, even one that misses */
  if (self->players == 1 && self->started < 0)
    self->started = g_get_monotonic_time ();

  tile = tile_at (self, x, y);
  if (tile < 0 || self->tiles[tile].state == GONE)
    return;

  if (second >= 0)              /* two different pictures are open */
    {
      self->second = -1;
      if (tile == first)
        flip (self, -1, second, -1, FALSE);
      else if (tile == second)
        {
          self->first = tile;
          flip (self, -1, first, -1, FALSE);
        }
      else
        {
          self->first = tile;
          flip (self, tile, first, second, FALSE);
        }
    }
  else if (first < 0)
    {
      self->first = tile;
      flip (self, tile, -1, -1, FALSE);
    }
  else if (tile != first)
    {
      self->second = tile;
      flip (self, tile, -1, -1, TRUE);
    }
}

static void
timer_fired (MbBoard *self)
{
  if (game_over (self))
    draw_status (self);
  else if (self->players == 1 && self->started >= 0 && elapsed_seconds (self) != self->seconds)
    {
      self->seconds = elapsed_seconds (self);
      draw_status (self);
    }
}

static gboolean
on_timer (gpointer data)
{
  MbBoard *self = data;

  if (self->anim != ANIM_NONE)
    self->timer_pending = TRUE;
  else
    timer_fired (self);
  return G_SOURCE_CONTINUE;
}

/* ---- Input queue ---- */

static void
run_events (MbBoard *self)
{
  while (self->anim == ANIM_NONE)
    {
      g_autofree Event *ev = g_queue_pop_head (&self->events);

      if (!ev)
        {
          if (self->timer_pending)
            timer_fired (self);
          self->timer_pending = FALSE;
          return;
        }

      switch (ev->type)
        {
        case EV_CLICK:
          click (self, ev->a, ev->b);
          break;
        case EV_NEW:
          start_game (self);
          break;
        case EV_BIG:
          if (self->big != ev->a)
            {
              self->big = ev->a;
              start_game (self);
            }
          break;
        case EV_PLAYERS:
          if (self->players != ev->a)
            {
              self->players = ev->a;
              start_game (self);
            }
          break;
        case EV_COLOR:
          if (self->color != ev->a)
            {
              self->color = ev->a;
              self->flash = 0;
              draw_everything (self);
            }
          break;
        default:
          g_assert_not_reached ();
        }
    }
}

static void
post (MbBoard *self, EventType type, int a, int b)
{
  Event *ev = g_new (Event, 1);

  *ev = (Event) { type, a, b };
  g_queue_push_tail (&self->events, ev);
  run_events (self);
}

void mb_board_click (MbBoard *self, int x, int y) { post (self, EV_CLICK, x, y); }
void mb_board_new_game (MbBoard *self) { post (self, EV_NEW, 0, 0); }
void mb_board_set_big (MbBoard *self, gboolean big) { post (self, EV_BIG, !!big, 0); }
void mb_board_set_players (MbBoard *self, int players) { post (self, EV_PLAYERS, players, 0); }
void mb_board_set_color (MbBoard *self, gboolean color) { post (self, EV_COLOR, !!color, 0); }

const guint32 *
mb_board_get_pixels (MbBoard *self, int *width, int *height)
{
  *width = self->width;
  *height = self->height;
  return self->pixels;
}

int
mb_board_get_picture (MbBoard *self, int tile)
{
  if (tile >= self->n_tiles || self->tiles[tile].state == GONE)
    return -1;
  return self->pictures[self->tiles[tile].slot];
}

gboolean
mb_board_is_busy (MbBoard *self)
{
  return self->anim != ANIM_NONE;
}

/* ---- Widget ---- */

static void
on_pressed (GtkGestureClick *gesture, int n_press, double x, double y, MbBoard *self)
{
  mb_board_click (self, (int) x, (int) y);
}

static void
mb_board_measure (GtkWidget *widget, GtkOrientation orientation, int for_size,
                  int *minimum, int *natural, int *minimum_baseline, int *natural_baseline)
{
  MbBoard *self = MB_BOARD (widget);

  *minimum = *natural = orientation == GTK_ORIENTATION_HORIZONTAL ? self->width : self->height;
}

static void
mb_board_snapshot (GtkWidget *widget, GtkSnapshot *snapshot)
{
  MbBoard *self = MB_BOARD (widget);

  if (!self->texture)
    {
      gsize stride = self->width * sizeof (guint32);
      g_autoptr (GBytes) bytes = g_bytes_new (self->pixels, stride * self->height);
      GdkMemoryFormat format = G_BYTE_ORDER == G_LITTLE_ENDIAN ? GDK_MEMORY_B8G8R8A8 : GDK_MEMORY_A8R8G8B8;

      self->texture = gdk_memory_texture_new (self->width, self->height, format, bytes, stride);
    }
  gtk_snapshot_append_scaled_texture (snapshot, self->texture, GSK_SCALING_FILTER_NEAREST,
                                      &GRAPHENE_RECT_INIT (0, 0, self->width, self->height));
}

static guint32 *
load_sprites (const char *name)
{
  g_autofree char *path = g_strconcat ("/lv/martinsz/MemoryBlocks/assets/", name, NULL);
  g_autoptr (GdkTexture) texture = gdk_texture_new_from_resource (path);
  guint32 *data = g_new (guint32, TILE_W * N_SPRITES * TILE_H);

  g_assert (gdk_texture_get_width (texture) == TILE_W * N_SPRITES && gdk_texture_get_height (texture) == TILE_H);
  gdk_texture_download (texture, (guchar *) data, TILE_W * N_SPRITES * sizeof (guint32));
  return data;
}

static void
mb_board_dispose (GObject *object)
{
  MbBoard *self = MB_BOARD (object);

  g_clear_handle_id (&self->anim_id, g_source_remove);
  g_clear_handle_id (&self->timer_id, g_source_remove);
  g_clear_object (&self->texture);
  G_OBJECT_CLASS (mb_board_parent_class)->dispose (object);
}

static void
mb_board_finalize (GObject *object)
{
  MbBoard *self = MB_BOARD (object);

  g_queue_clear_full (&self->events, g_free);
  g_free (self->sprites[0]);
  g_free (self->sprites[1]);
  g_free (self->pixels);
  G_OBJECT_CLASS (mb_board_parent_class)->finalize (object);
}

static void
mb_board_class_init (MbBoardClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = mb_board_dispose;
  object_class->finalize = mb_board_finalize;
  widget_class->measure = mb_board_measure;
  widget_class->snapshot = mb_board_snapshot;

  /* big board, seconds, pairs flipped */
  signals[GAME_WON] = g_signal_new ("game-won", MB_TYPE_BOARD, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
                                    G_TYPE_NONE, 3, G_TYPE_BOOLEAN, G_TYPE_INT, G_TYPE_INT);
}

static void
mb_board_init (MbBoard *self)
{
  GtkGesture *gesture = gtk_gesture_click_new ();

  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), GDK_BUTTON_PRIMARY);
  g_signal_connect (gesture, "pressed", G_CALLBACK (on_pressed), self);
  gtk_widget_add_controller (GTK_WIDGET (self), GTK_EVENT_CONTROLLER (gesture));

  self->sprites[0] = load_sprites ("mono.png");
  self->sprites[1] = load_sprites ("color.png");
  self->color = TRUE;
  g_queue_init (&self->events);
  seed_random (self);
  self->timer_id = g_timeout_add (TIMER_MS, on_timer, self);
}

GtkWidget *
mb_board_new (gboolean big, int players)
{
  MbBoard *self = g_object_new (MB_TYPE_BOARD, "halign", GTK_ALIGN_CENTER, "valign", GTK_ALIGN_START, NULL);

  self->big = !!big;
  self->players = players;
  start_game (self);
  return GTK_WIDGET (self);
}
