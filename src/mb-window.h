#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

#define MB_TYPE_WINDOW (mb_window_get_type ())
G_DECLARE_FINAL_TYPE (MbWindow, mb_window, MB, WINDOW, AdwApplicationWindow)

GtkWindow *mb_window_new (AdwApplication *app);

G_END_DECLS
