/* Replays a session recorded from the original and writes every distinct frame,
 * to compare the two pixel by pixel.
 *
 *   replay BIG PLAYERS COLOR OUTDIR SECONDS PICTURES CLICK...
 *   PICTURES: comma separated picture per tile    CLICK: ms:c:x:y */
#include "mb-board.c"
#include <stdio.h>

int
main (int argc, char **argv)
{
  MbBoard *b;
  g_auto (GStrv) pics = NULL;
  int slot_of[PICTURES], n = 0, frame = 0, next = 7;
  gint64 start, end;
  guint32 *last = NULL;

  g_assert (argc > 6);
  gtk_init ();
  b = MB_BOARD (g_object_ref_sink (mb_board_new (atoi (argv[1]), atoi (argv[2]))));
  mb_board_set_color (b, atoi (argv[3]));
  pics = g_strsplit (argv[6], ",", -1);
  memset (slot_of, -1, sizeof slot_of);
  for (int i = 0; i < b->n_tiles; i++)
    {
      int p = atoi (pics[i]);

      if (slot_of[p] < 0)
        {
          b->pictures[n] = p;
          slot_of[p] = n++;
        }
      b->tiles[i].slot = slot_of[p];
    }

  start = g_get_monotonic_time ();
  end = start + (gint64) (atof (argv[5]) * G_USEC_PER_SEC);
  for (gint64 now = start; now < end; now = g_get_monotonic_time ())
    {
      int at, x, y;
      gsize size = b->width * b->height * sizeof (guint32);

      if (next < argc && sscanf (argv[next], "%d:c:%d:%d", &at, &x, &y) == 3 && now - start >= at * 1000)
        {
          mb_board_click (b, x, y);
          next++;
        }
      while (g_main_context_iteration (NULL, FALSE))
        ;
      if (!last || memcmp (last, b->pixels, size))
        {
          g_autofree char *path = g_strdup_printf ("%s/f%04d.ppm", argv[4], frame++);
          FILE *f = fopen (path, "wb");

          g_free (last);
          last = g_memdup2 (b->pixels, size);
          fprintf (f, "P6 %d %d 255\n", b->width, b->height);
          for (int i = 0; i < b->width * b->height; i++)
            {
              fputc (last[i] >> 16 & 255, f);
              fputc (last[i] >> 8 & 255, f);
              fputc (last[i] & 255, f);
            }
          fclose (f);
          g_print ("%8.1f frame %d\n", (now - start) / 1000.0, frame - 1);
        }
      g_usleep (500);
    }
  return 0;
}
