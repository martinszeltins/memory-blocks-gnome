#include "mb-window.h"
#include "mb-board.h"
#include "mb-scores.h"

struct _MbWindow
{
  AdwApplicationWindow  parent_instance;

  MbBoard              *board;
  MbSettings           *settings;
};

G_DEFINE_FINAL_TYPE (MbWindow, mb_window, ADW_TYPE_APPLICATION_WINDOW)

#define ONE_PLAYER_TEXT \
  "Welcome to Memory Blocks for one player!\n\n" \
  "Tiles are randomly dealt with the picture side down.\n\n" \
  "Flip over any two tiles by clicking on them.  If the pictures on the tiles are identical then they will " \
  "disappear.  If they are not identical then they will be flipped back to picture-side-down.\n\n" \
  "Continue flipping pairs until all matches have been found and there are no more tiles.\n\n" \
  "You are scored two ways.  First, by the number of seconds it takes for you to find all of the matches.  " \
  "Second, by the total number of pairs you need to flip in order to find all of the matches.\n\n" \
  "The top scores are displayed on the high score list.\n\n" \
  "Good luck!"

#define TWO_PLAYER_TEXT \
  "Welcome to Memory Blocks for two players!\n\n" \
  "Tiles are randomly dealt with the picture side down.\n\n" \
  "Players take turns flipping over any two tiles by clicking on them.\n\n" \
  "If the pictures on the tiles are different then it is the other player's turn and the tiles will be " \
  "flipped back to picture-side-down.\n\n" \
  "If the pictures on the tiles are identical then they will disappear and the player who flipped them is " \
  "credited with one match.  The same player takes another turn and continues taking turns until an unmatched " \
  "pair is flipped.\n\n" \
  "The game is over when all matches have been found and there are no more tiles.  The winner is the player " \
  "with the most matches."

#define QUIZ_TITLE "WIN $10,000!\nEnter The Symantec Game Pack Sweepstakes Today!"
#define QUIZ_TEXT \
  "To qualify, correctly answer the following question on your Official Entry Form.\n\n" \
  "What picture appears on one of the Memory Blocks tiles?\n" \
  "     A) Rocket   B) Football   C) Car    D) Butterfly\n\n" \
  "Find complete details and Official Entry Form inside of your Symantec Game Pack box.\n\n" \
  "Good luck!"

#define ABOUT_TEXT \
  "SYMANTEC GAME PACK\n\nMemory Blocks\nVersion 1.00\n\nCopyright © 1991 Charles Timmerman"

/* ---- Message boxes ---- */

static GtkWidget *
text_label (const char *text, gboolean centered)
{
  return g_object_new (GTK_TYPE_LABEL,
                       "label", text,
                       "wrap", TRUE,
                       "xalign", centered ? 0.5 : 0.0,
                       "justify", centered ? GTK_JUSTIFY_CENTER : GTK_JUSTIFY_LEFT,
                       "width-chars", centered ? -1 : 56,
                       "max-width-chars", 56,
                       NULL);
}

static void
message_box (MbWindow *self, const char *centered, const char *text)
{
  AdwDialog *dialog = adw_alert_dialog_new ("Memory Blocks", NULL);
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);

  if (centered)
    gtk_box_append (GTK_BOX (box), text_label (centered, TRUE));
  if (text)
    gtk_box_append (GTK_BOX (box), text_label (text, FALSE));
  adw_alert_dialog_set_extra_child (ADW_ALERT_DIALOG (dialog), box);
  adw_alert_dialog_set_prefer_wide_layout (ADW_ALERT_DIALOG (dialog), TRUE);
  adw_alert_dialog_add_response (ADW_ALERT_DIALOG (dialog), "ok", "_OK");
  adw_alert_dialog_set_default_response (ADW_ALERT_DIALOG (dialog), "ok");
  adw_alert_dialog_set_close_response (ADW_ALERT_DIALOG (dialog), "ok");
  adw_dialog_present (dialog, GTK_WIDGET (self));
}

static void
show_one_player_help (GtkWidget *widget, const char *action, GVariant *param)
{
  message_box (MB_WINDOW (widget), NULL, ONE_PLAYER_TEXT);
}

static void
show_two_player_help (GtkWidget *widget, const char *action, GVariant *param)
{
  message_box (MB_WINDOW (widget), NULL, TWO_PLAYER_TEXT);
}

/* F1 explains the game that is being played */
static void
show_help (GtkWidget *widget, const char *action, GVariant *param)
{
  MbWindow *self = MB_WINDOW (widget);

  message_box (self, NULL, self->settings->players == 1 ? ONE_PLAYER_TEXT : TWO_PLAYER_TEXT);
}

static void
show_quiz (GtkWidget *widget, const char *action, GVariant *param)
{
  message_box (MB_WINDOW (widget), QUIZ_TITLE, QUIZ_TEXT);
}

static void
show_about (GtkWidget *widget, const char *action, GVariant *param)
{
  message_box (MB_WINDOW (widget), ABOUT_TEXT, NULL);
}

/* ---- High scores ---- */

typedef struct
{
  MbWindow   *window;
  AdwDialog  *dialog;
  gboolean    big;
  gboolean    reset;
  GtkWidget  *lists[2];
} ScoresDialog;

static GtkWidget *
score_cell (const char *text, float xalign, int chars)
{
  return g_object_new (GTK_TYPE_LABEL, "label", text, "xalign", xalign, "width-chars", chars,
                       "max-width-chars", chars, "ellipsize", chars > 5 ? PANGO_ELLIPSIZE_END : PANGO_ELLIPSIZE_NONE,
                       "hexpand", chars > 5, NULL);
}

static void
fill_scores (ScoresDialog *data, int list, MbScore *scores, int highlight)
{
  GtkWidget *child;

  while ((child = gtk_widget_get_first_child (data->lists[list])))
    gtk_box_remove (GTK_BOX (data->lists[list]), child);

  for (int i = 0; i < MB_SCORES; i++)
    {
      GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
      gboolean used = scores && scores[i].name;
      g_autofree char *number = g_strdup_printf ("%d.", i + 1);
      g_autofree char *seconds = used ? g_strdup_printf ("%d", scores[i].seconds) : g_strdup ("");
      g_autofree char *pairs = used ? g_strdup_printf ("%d", scores[i].pairs) : g_strdup ("");

      gtk_widget_add_css_class (row, "score");
      if (i == highlight)
        gtk_widget_add_css_class (row, "new-score");
      gtk_box_append (GTK_BOX (row), score_cell (number, 0, 2));
      gtk_box_append (GTK_BOX (row), score_cell (used ? scores[i].name : "", 0, 18));
      gtk_box_append (GTK_BOX (row), score_cell (seconds, 1, 4));
      gtk_box_append (GTK_BOX (row), gtk_label_new ("Seconds"));
      gtk_box_append (GTK_BOX (row), score_cell (pairs, 1, 5));
      gtk_box_append (GTK_BOX (row), gtk_label_new ("Total Pairs Flipped"));
      gtk_box_append (GTK_BOX (data->lists[list]), row);
    }
}

static void
on_reset_clicked (ScoresDialog *data)
{
  /* The scores are only thrown away once the player presses OK */
  data->reset = TRUE;
  fill_scores (data, 0, NULL, -1);
  fill_scores (data, 1, NULL, -1);
}

static void
on_scores_ok (ScoresDialog *data)
{
  if (data->reset)
    {
      mb_scores_clear (&data->window->settings->tables[data->big]);
      mb_settings_save (data->window->settings);
    }
  adw_dialog_close (data->dialog);
}

static GtkWidget *
score_group (ScoresDialog *data, int list, const char *title)
{
  GtkWidget *frame = gtk_frame_new (title);

  gtk_frame_set_label_align (GTK_FRAME (frame), 0.5);
  gtk_widget_add_css_class (frame, "scores");
  data->lists[list] = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_frame_set_child (GTK_FRAME (frame), data->lists[list]);
  return frame;
}

static void
show_scores (MbWindow *self, gboolean big, int fastest, int fewest)
{
  ScoresDialog *data = g_new0 (ScoresDialog, 1);
  MbScoreTable *table = &self->settings->tables[big];
  GtkWidget *view = adw_toolbar_view_new ();
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 18);
  GtkWidget *buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 48);
  GtkWidget *ok = gtk_button_new_with_mnemonic ("_OK");
  GtkWidget *reset = gtk_button_new_with_mnemonic ("_Reset Scores");

  data->window = self;
  data->big = big;
  data->dialog = adw_dialog_new ();
  adw_dialog_set_title (data->dialog, big ? "Big Board High Scores" : "Little Board High Scores");
  g_object_set_data_full (G_OBJECT (data->dialog), "scores", data, g_free);

  gtk_box_append (GTK_BOX (box), score_group (data, 0, "The Fastest Times"));
  gtk_box_append (GTK_BOX (box), score_group (data, 1, "The Fewest Total Pairs Flipped"));
  fill_scores (data, 0, table->fastest, fastest);
  fill_scores (data, 1, table->fewest, fewest);

  gtk_widget_add_css_class (ok, "pill");
  gtk_widget_add_css_class (ok, "suggested-action");
  gtk_widget_add_css_class (reset, "pill");
  gtk_widget_set_halign (buttons, GTK_ALIGN_CENTER);
  gtk_box_append (GTK_BOX (buttons), ok);
  gtk_box_append (GTK_BOX (buttons), reset);
  gtk_box_append (GTK_BOX (box), buttons);
  g_signal_connect_swapped (ok, "clicked", G_CALLBACK (on_scores_ok), data);
  g_signal_connect_swapped (reset, "clicked", G_CALLBACK (on_reset_clicked), data);

  g_object_set (box, "margin-top", 6, "margin-bottom", 24, "margin-start", 24, "margin-end", 24, NULL);
  adw_toolbar_view_add_top_bar (ADW_TOOLBAR_VIEW (view), adw_header_bar_new ());
  adw_toolbar_view_set_content (ADW_TOOLBAR_VIEW (view), box);
  adw_dialog_set_child (data->dialog, view);
  adw_dialog_set_default_widget (data->dialog, ok);
  adw_dialog_set_focus (data->dialog, ok);
  adw_dialog_present (data->dialog, GTK_WIDGET (self));
}

static void
show_high_scores (GtkWidget *widget, const char *action, GVariant *param)
{
  show_scores (MB_WINDOW (widget), g_variant_get_int32 (param), -1, -1);
}

typedef struct { gboolean big; int seconds, pairs; GtkWidget *entry; } Win;

static void
on_name_entered (AdwAlertDialog *dialog, const char *response, MbWindow *self)
{
  Win *win = g_object_get_data (G_OBJECT (dialog), "win");
  MbScoreTable *table = &self->settings->tables[win->big];
  int fastest, fewest;

  mb_scores_rank (table, win->seconds, win->pairs, &fastest, &fewest);
  mb_scores_insert (table, win->seconds, win->pairs, gtk_editable_get_text (GTK_EDITABLE (win->entry)));
  mb_settings_save (self->settings);
  show_scores (self, win->big, fastest, fewest);
}

static void
on_game_won (MbBoard *board, gboolean big, int seconds, int pairs, MbWindow *self)
{
  AdwAlertDialog *dialog;
  Win *win;
  int fastest, fewest;

  if (!mb_scores_rank (&self->settings->tables[big], seconds, pairs, &fastest, &fewest))
    return;

  win = g_new0 (Win, 1);
  *win = (Win) { big, seconds, pairs, gtk_entry_new () };
  gtk_editable_set_text (GTK_EDITABLE (win->entry), "Anonymous");
  gtk_entry_set_max_length (GTK_ENTRY (win->entry), MB_NAME_MAX);
  gtk_entry_set_activates_default (GTK_ENTRY (win->entry), TRUE);

  dialog = ADW_ALERT_DIALOG (adw_alert_dialog_new ("Congratulations!",
                                                   "You have one of the top scores.\nPlease enter your name..."));
  g_object_set_data_full (G_OBJECT (dialog), "win", win, g_free);
  adw_alert_dialog_set_extra_child (dialog, win->entry);
  /* As in the original there is no way out: closing also keeps the score */
  adw_alert_dialog_add_response (dialog, "ok", "_OK");
  adw_alert_dialog_set_default_response (dialog, "ok");
  adw_alert_dialog_set_close_response (dialog, "ok");
  g_signal_connect_object (dialog, "response", G_CALLBACK (on_name_entered), self, G_CONNECT_DEFAULT);
  adw_dialog_set_focus (ADW_DIALOG (dialog), win->entry);
  adw_dialog_present (ADW_DIALOG (dialog), GTK_WIDGET (self));
}

/* ---- Menu ---- */

static void
new_game (GtkWidget *widget, const char *action, GVariant *param)
{
  mb_board_new_game (MB_WINDOW (widget)->board);
}

static void
minimize (GtkWidget *widget, const char *action, GVariant *param)
{
  gtk_window_minimize (GTK_WINDOW (widget));
}

static void
players_changed (GSimpleAction *action, GVariant *value, gpointer data)
{
  MbWindow *self = data;

  g_simple_action_set_state (action, value);
  self->settings->players = g_variant_get_int32 (value);
  mb_settings_save (self->settings);
  mb_board_set_players (self->board, self->settings->players);
}

static void
board_changed (GSimpleAction *action, GVariant *value, gpointer data)
{
  MbWindow *self = data;

  g_simple_action_set_state (action, value);
  self->settings->big = g_variant_get_int32 (value);
  mb_settings_save (self->settings);
  mb_board_set_big (self->board, self->settings->big);
}

static void
color_changed (GSimpleAction *action, GVariant *value, gpointer data)
{
  g_simple_action_set_state (action, value);
  mb_board_set_color (MB_WINDOW (data)->board, g_variant_get_boolean (value));
}

static void
add_state (MbWindow *self, const char *name, const GVariantType *type, GVariant *state, GCallback changed)
{
  g_autoptr (GSimpleAction) action = g_simple_action_new_stateful (name, type, state);

  g_signal_connect (action, "change-state", changed, self);
  g_action_map_add_action (G_ACTION_MAP (self), G_ACTION (action));
}

static void
mb_window_finalize (GObject *object)
{
  mb_settings_free (MB_WINDOW (object)->settings);
  G_OBJECT_CLASS (mb_window_parent_class)->finalize (object);
}

static void
mb_window_class_init (MbWindowClass *klass)
{
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  G_OBJECT_CLASS (klass)->finalize = mb_window_finalize;

  gtk_widget_class_install_action (widget_class, "game.new", NULL, new_game);
  gtk_widget_class_install_action (widget_class, "game.high-scores", "i", show_high_scores);
  gtk_widget_class_install_action (widget_class, "help.current", NULL, show_help);
  gtk_widget_class_install_action (widget_class, "help.one-player", NULL, show_one_player_help);
  gtk_widget_class_install_action (widget_class, "help.two-player", NULL, show_two_player_help);
  gtk_widget_class_install_action (widget_class, "help.quiz", NULL, show_quiz);
  gtk_widget_class_install_action (widget_class, "help.about", NULL, show_about);
  gtk_widget_class_install_action (widget_class, "game.minimize", NULL, minimize);

  gtk_widget_class_add_binding_action (widget_class, GDK_KEY_F1, 0, "help.current", NULL);
  gtk_widget_class_add_binding_action (widget_class, GDK_KEY_F2, 0, "game.new", NULL);
  gtk_widget_class_add_binding_action (widget_class, GDK_KEY_Escape, 0, "game.minimize", NULL);
}

static void
mb_window_init (MbWindow *self)
{
  g_autofree char *path = g_build_filename (g_get_user_data_dir (), "SYMGAMES.INI", NULL);
  g_autoptr (GtkBuilder) builder = gtk_builder_new_from_resource ("/lv/martinsz/MemoryBlocks/menu.ui");
  GtkWidget *view = adw_toolbar_view_new ();
  GtkWidget *menu;

  self->settings = mb_settings_load (path);
  self->board = MB_BOARD (mb_board_new (self->settings->big, self->settings->players));
  g_signal_connect (self->board, "game-won", G_CALLBACK (on_game_won), self);

  add_state (self, "players", G_VARIANT_TYPE_INT32, g_variant_new_int32 (self->settings->players),
             G_CALLBACK (players_changed));
  add_state (self, "board", G_VARIANT_TYPE_INT32, g_variant_new_int32 (self->settings->big),
             G_CALLBACK (board_changed));
  add_state (self, "color", NULL, g_variant_new_boolean (TRUE), G_CALLBACK (color_changed));

  menu = gtk_popover_menu_bar_new_from_model (G_MENU_MODEL (gtk_builder_get_object (builder, "menubar")));
  adw_toolbar_view_add_top_bar (ADW_TOOLBAR_VIEW (view), adw_header_bar_new ());
  adw_toolbar_view_add_top_bar (ADW_TOOLBAR_VIEW (view), menu);
  adw_toolbar_view_set_content (ADW_TOOLBAR_VIEW (view), GTK_WIDGET (self->board));

  gtk_window_set_title (GTK_WINDOW (self), "Memory Blocks");
  gtk_window_set_resizable (GTK_WINDOW (self), FALSE);
  adw_application_window_set_content (ADW_APPLICATION_WINDOW (self), view);
}

GtkWindow *
mb_window_new (AdwApplication *app)
{
  return g_object_new (MB_TYPE_WINDOW, "application", app, NULL);
}
