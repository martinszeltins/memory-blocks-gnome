#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define MB_TYPE_BOARD (mb_board_get_type ())
G_DECLARE_FINAL_TYPE (MbBoard, mb_board, MB, BOARD, GtkWidget)

GtkWidget  *mb_board_new           (gboolean big, int players);

/* Everything the player does goes through a queue.  The original never reads
 * its message queue while tiles are turning, so input waits for them. */
void        mb_board_click         (MbBoard *self, int x, int y);
void        mb_board_new_game      (MbBoard *self);
void        mb_board_set_big       (MbBoard *self, gboolean big);
void        mb_board_set_players   (MbBoard *self, int players);
void        mb_board_set_color     (MbBoard *self, gboolean color);

/* The client area as the original would show it, 0xAARRGGBB */
const guint32 *mb_board_get_pixels (MbBoard *self, int *width, int *height);
/* Picture on a tile; -1 once the tile is gone */
int         mb_board_get_picture   (MbBoard *self, int tile);
gboolean    mb_board_is_busy       (MbBoard *self);

G_END_DECLS
