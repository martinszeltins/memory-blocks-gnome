/* Reaches into the board on purpose */
#define FRAME_MS 2
#define MATCH_MS 8
#include "mb-board.c"

static void
settle (MbBoard *b)
{
  while (b->anim != ANIM_NONE)
    g_main_context_iteration (NULL, TRUE);
}

static void
hit (MbBoard *b, int tile)
{
  mb_board_click (b, LEFT + tile % b->cols * PITCH_X + 5, TOP + tile / b->cols * PITCH_Y + 5);
}

static int
partner (MbBoard *b, int tile)
{
  for (int i = 0; i < b->n_tiles; i++)
    if (i != tile && b->tiles[i].state != GONE && b->tiles[i].slot == b->tiles[tile].slot)
      return i;
  g_assert_not_reached ();
}

static int
stranger (MbBoard *b, int tile, int not)
{
  for (int i = 0; i < b->n_tiles; i++)
    if (i != tile && i != not && b->tiles[i].state != GONE && b->tiles[i].slot != b->tiles[tile].slot)
      return i;
  g_assert_not_reached ();
}

static void
on_won (MbBoard *b, gboolean big, int seconds, int pairs, int *out)
{
  *out = pairs;
}

static void
test_deal (void)
{
  for (int big = 0; big < 2; big++)
    {
      g_autoptr (MbBoard) b = MB_BOARD (g_object_ref_sink (mb_board_new (big, 1)));
      int count[PICTURES] = { 0 }, w, h;

      mb_board_get_pixels (b, &w, &h);
      g_assert_cmpint (w, ==, big ? 766 : 466);
      g_assert_cmpint (h, ==, big ? 490 : 415);
      for (int i = 0; i < b->n_tiles; i++)
        count[mb_board_get_picture (b, i)]++;
      for (int i = 0; i < PICTURES; i++)
        g_assert_true (count[i] == 0 || count[i] == 2);
    }
}

static void
test_open_tiles (void)
{
  g_autoptr (MbBoard) b = MB_BOARD (g_object_ref_sink (mb_board_new (FALSE, 1)));
  int x = 0, y = stranger (b, x, -1), z = stranger (b, x, y);

  g_assert_cmpint (b->started, <, 0);
  mb_board_click (b, 1, 1);             /* a miss still starts the clock */
  g_assert_cmpint (b->started, >=, 0);

  hit (b, x); hit (b, x); hit (b, y); settle (b);
  g_assert_cmpint (b->pairs, ==, 1);
  g_assert_true (b->tiles[x].state == UP && b->tiles[y].state == UP);

  hit (b, x); settle (b);               /* keeps x, closes y */
  g_assert_true (b->first == x && b->second == -1);
  g_assert_true (b->tiles[x].state == UP && b->tiles[y].state == DOWN);

  hit (b, y); hit (b, y); settle (b);   /* keeps y, closes x */
  g_assert_cmpint (b->pairs, ==, 2);
  g_assert_true (b->first == y && b->tiles[x].state == DOWN && b->tiles[y].state == UP);

  hit (b, x); hit (b, z); settle (b);   /* a third tile closes both */
  g_assert_cmpint (b->pairs, ==, 3);
  g_assert_true (b->first == z && b->tiles[z].state == UP);
  g_assert_true (b->tiles[x].state == DOWN && b->tiles[y].state == DOWN);

  mb_board_new_game (b);
  g_assert_true (b->pairs == 0 && b->started == -1 && b->first == -1);
}

static void
test_one_player_win (void)
{
  g_autoptr (MbBoard) b = MB_BOARD (g_object_ref_sink (mb_board_new (FALSE, 1)));
  int pairs = 0;

  g_signal_connect (b, "game-won", G_CALLBACK (on_won), &pairs);
  for (int i = 0; i < b->n_tiles; i++)
    if (b->tiles[i].state != GONE)
      {
        int j = partner (b, i);

        hit (b, i); hit (b, j); settle (b);
        g_assert_true (b->tiles[i].state == GONE && b->tiles[j].state == GONE);
        hit (b, i);                     /* empty space */
        g_assert_false (mb_board_is_busy (b));
      }
  g_assert_cmpint (pairs, ==, 15);
}

static void
test_two_players (void)
{
  g_autoptr (MbBoard) b = MB_BOARD (g_object_ref_sink (mb_board_new (FALSE, 2)));
  int x = 0, y = stranger (b, x, -1), z;

  hit (b, x); hit (b, partner (b, x)); settle (b);
  g_assert_true (b->turn == 0 && b->score[0] == 1);
  x = y; y = stranger (b, x, -1);
  hit (b, x); hit (b, y); settle (b);
  g_assert_true (b->turn == 1 && b->score[1] == 0);
  z = stranger (b, x, y);
  hit (b, z); hit (b, partner (b, z)); settle (b);
  g_assert_true (b->turn == 1 && b->score[1] == 1);
}

int
main (int argc, char **argv)
{
  if (!gtk_init_check ())
    return 77;                          /* no display: skipped */
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/board/deal", test_deal);
  g_test_add_func ("/board/open-tiles", test_open_tiles);
  g_test_add_func ("/board/one-player-win", test_one_player_win);
  g_test_add_func ("/board/two-players", test_two_players);
  return g_test_run ();
}
