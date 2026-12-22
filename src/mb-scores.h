#pragma once

#include <glib.h>

#define MB_SCORES 5
#define MB_NAME_MAX 29

typedef struct { int seconds, pairs; char *name; } MbScore;   /* name is NULL in an empty row */
typedef struct { MbScore fastest[MB_SCORES], fewest[MB_SCORES]; } MbScoreTable;

typedef struct
{
  char         *path;
  gboolean      big;
  int           players;
  MbScoreTable  tables[2];      /* little board, big board */
} MbSettings;

MbSettings *mb_settings_load    (const char *path);
void        mb_settings_save    (MbSettings *self);
void        mb_settings_free    (MbSettings *self);

/* Rows a result would take in each list, or -1; TRUE if it earns either */
gboolean    mb_scores_rank      (MbScoreTable *table, int seconds, int pairs, int *fastest, int *fewest);
void        mb_scores_insert    (MbScoreTable *table, int seconds, int pairs, const char *name);
void        mb_scores_clear     (MbScoreTable *table);
