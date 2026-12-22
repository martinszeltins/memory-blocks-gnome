#include <glib/gstdio.h>
#include "mb-scores.h"

static void
test_rank (void)
{
  MbScoreTable t = { 0 };
  int a, b;

  g_assert_true (mb_scores_rank (&t, 50, 30, &a, &b));
  g_assert_cmpint (a, ==, 0);
  g_assert_cmpint (b, ==, 0);
  for (int i = 0; i < 5; i++)
    mb_scores_insert (&t, 50 + i, 30 - i, "x");

  /* A tie goes below the older score; slower and more pairs earns nothing */
  g_assert_true (mb_scores_rank (&t, 50, 30, &a, &b));
  g_assert_cmpint (a, ==, 1);
  g_assert_cmpint (b, ==, -1);
  g_assert_false (mb_scores_rank (&t, 54, 30, &a, &b));
  /* Same time, fewer pairs ranks above */
  g_assert_true (mb_scores_rank (&t, 50, 29, &a, &b));
  g_assert_cmpint (a, ==, 0);
  mb_scores_insert (&t, 1, 99, "fast");
  g_assert_cmpstr (t.fastest[0].name, ==, "fast");
  g_assert_cmpint (t.fastest[4].seconds, ==, 53);
  g_assert_cmpint (t.fewest[4].pairs, ==, 30);
  mb_scores_clear (&t);
}

static void
test_original_file (void)
{
  g_autofree char *dir = g_dir_make_tmp ("mb-XXXXXX", NULL);
  g_autofree char *path = g_build_filename (dir, "SYMGAMES.INI", NULL);
  MbSettings *s;

  g_file_set_contents (path, "[Memory Blocks]\r\nBOARD=   1\r\nPLAYERS=   2\r\n"
                             "HIGHBAA=0048 0031 Dad\r\nHIGHBAB=0051 0026 A  b\r\nHIGHBBA=0051 0026 \r\n", -1, NULL);
  for (int pass = 0; pass < 2; pass++)          /* as the original wrote it, then as we do */
    {
      s = mb_settings_load (path);
      g_assert_true (s->big);
      g_assert_cmpint (s->players, ==, 2);
      g_assert_cmpint (s->tables[0].fastest[0].seconds, ==, 48);
      g_assert_cmpint (s->tables[0].fastest[0].pairs, ==, 31);
      g_assert_cmpstr (s->tables[0].fastest[0].name, ==, "Dad");
      g_assert_cmpstr (s->tables[0].fastest[1].name, ==, "A  b");
      g_assert_null (s->tables[0].fastest[2].name);
      g_assert_cmpstr (s->tables[0].fewest[0].name, ==, "");
      g_assert_null (s->tables[1].fastest[0].name);
      mb_settings_save (s);
      mb_settings_free (s);
    }
  g_remove (path);
  s = mb_settings_load (path);                  /* first run */
  g_assert_false (s->big);
  g_assert_cmpint (s->players, ==, 1);
  mb_settings_free (s);
  g_rmdir (dir);
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/scores/rank", test_rank);
  g_test_add_func ("/scores/original-file", test_original_file);
  return g_test_run ();
}
