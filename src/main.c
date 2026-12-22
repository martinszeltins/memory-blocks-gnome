#include "mb-window.h"

static void
activate (GtkApplication *app)
{
  GtkWindow *window = gtk_application_get_active_window (app);

  if (!window)
    window = mb_window_new (ADW_APPLICATION (app));
  gtk_window_present (window);
}

static void
quit (GSimpleAction *action, GVariant *param, gpointer app)
{
  g_application_quit (app);
}

int
main (int argc, char **argv)
{
  g_autoptr (AdwApplication) app = adw_application_new ("lv.martinsz.MemoryBlocks", G_APPLICATION_DEFAULT_FLAGS);
  const GActionEntry entries[] = { { "quit", quit, NULL, NULL, NULL, { 0 } } };

  g_action_map_add_action_entries (G_ACTION_MAP (app), entries, G_N_ELEMENTS (entries), app);
  gtk_application_set_accels_for_action (GTK_APPLICATION (app), "app.quit", (const char *[]) { "<Control>q", NULL });
  g_signal_connect (app, "activate", G_CALLBACK (activate), NULL);
  return g_application_run (G_APPLICATION (app), argc, argv);
}
