/* Settings and high scores, in the same format as the original SYMGAMES.INI,
 * so an old file can simply be copied into place:
 *
 *   HIGH<board A=big B=little><list A=fastest B=fewest><row A-E>=SSSS PPPP Name
 */

#include "mb-scores.h"

#include <stdio.h>

#define GROUP "Memory Blocks"

static void
score_clear (MbScore *score)
{
  g_clear_pointer (&score->name, g_free);
  score->seconds = score->pairs = 0;
}

static MbScore *
get_list (MbScoreTable *table, int list)
{
  return list == 0 ? table->fastest : table->fewest;
}

static char *
key_for (int big, int list, int row)
{
  return g_strdup_printf ("HIGH%c%c%c", big ? 'A' : 'B', 'A' + list, 'A' + row);
}

MbSettings *
mb_settings_load (const char *path)
{
  MbSettings *self = g_new0 (MbSettings, 1);
  g_autoptr (GKeyFile) file = g_key_file_new ();

  self->path = g_strdup (path);
  g_key_file_load_from_file (file, path, G_KEY_FILE_NONE, NULL);
  self->big = g_key_file_get_integer (file, GROUP, "BOARD", NULL) != 0;
  self->players = g_key_file_get_integer (file, GROUP, "PLAYERS", NULL) == 2 ? 2 : 1;

  for (int big = 0; big < 2; big++)
    for (int list = 0; list < 2; list++)
      for (int row = 0; row < MB_SCORES; row++)
        {
          g_autofree char *key = key_for (big, list, row);
          g_autofree char *value = g_key_file_get_value (file, GROUP, key, NULL);
          MbScore *score = &get_list (&self->tables[big], list)[row];
          int used = 0;

          if (!value || sscanf (value, "%4d %4d%n", &score->seconds, &score->pairs, &used) != 2)
            break;
          score->name = g_utf8_make_valid (value + used + (value[used] == ' '), -1);
        }
  return self;
}

void
mb_settings_save (MbSettings *self)
{
  g_autoptr (GKeyFile) file = g_key_file_new ();
  g_autoptr (GError) error = NULL;
  g_autofree char *dir = g_path_get_dirname (self->path);

  g_key_file_set_integer (file, GROUP, "BOARD", self->big);
  g_key_file_set_integer (file, GROUP, "PLAYERS", self->players);
  for (int big = 0; big < 2; big++)
    for (int list = 0; list < 2; list++)
      for (int row = 0; row < MB_SCORES; row++)
        {
          MbScore *score = &get_list (&self->tables[big], list)[row];
          g_autofree char *key = key_for (big, list, row);
          g_autofree char *value = NULL;

          if (!score->name)
            break;
          value = g_strdup_printf ("%04d %04d %s", MIN (score->seconds, 9999), MIN (score->pairs, 9999), score->name);
          g_key_file_set_value (file, GROUP, key, value);
        }

  g_mkdir_with_parents (dir, 0700);
  if (!g_key_file_save_to_file (file, self->path, &error))
    g_warning ("Could not save the high scores: %s", error->message);
}

void
mb_settings_free (MbSettings *self)
{
  mb_scores_clear (&self->tables[0]);
  mb_scores_clear (&self->tables[1]);
  g_free (self->path);
  g_free (self);
}

/* An equal result ranks below the one that was there first */
gboolean
mb_scores_rank (MbScoreTable *table, int seconds, int pairs, int *fastest, int *fewest)
{
  *fastest = *fewest = -1;
  for (int i = MB_SCORES - 1; i >= 0; i--)
    {
      MbScore *a = &table->fastest[i], *b = &table->fewest[i];

      if (!a->name || a->seconds > seconds || (a->seconds == seconds && a->pairs > pairs))
        *fastest = i;
      if (!b->name || b->pairs > pairs || (b->pairs == pairs && b->seconds > seconds))
        *fewest = i;
    }
  return *fastest >= 0 || *fewest >= 0;
}

static void
insert_at (MbScore *list, int row, int seconds, int pairs, const char *name)
{
  if (row < 0)
    return;
  score_clear (&list[MB_SCORES - 1]);
  for (int i = MB_SCORES - 1; i > row; i--)
    list[i] = list[i - 1];
  list[row] = (MbScore) { seconds, pairs, g_strdup (name) };
}

void
mb_scores_insert (MbScoreTable *table, int seconds, int pairs, const char *name)
{
  int fastest, fewest;

  mb_scores_rank (table, seconds, pairs, &fastest, &fewest);
  insert_at (table->fastest, fastest, seconds, pairs, name);
  insert_at (table->fewest, fewest, seconds, pairs, name);
}

void
mb_scores_clear (MbScoreTable *table)
{
  for (int i = 0; i < MB_SCORES; i++)
    {
      score_clear (&table->fastest[i]);
      score_clear (&table->fewest[i]);
    }
}
