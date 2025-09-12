/* shell/include/history.h */
#ifndef SHELL_HISTORY_H
#define SHELL_HISTORY_H

#include <stdlib.h>  /* size_t */

/* Ensure HISTORY_MAX exists even if shell.h hasn't been included yet */
#ifndef HISTORY_MAX
#define HISTORY_MAX 15
#endif

/* Ring buffer of up to HISTORY_MAX items (oldest → newest). */
typedef struct {
    char *items[HISTORY_MAX];  /* heap strings */
    int   count;               /* 0..HISTORY_MAX */
    int   start;               /* index of oldest item */
} History;

/* Initialize an empty history (call once at startup). */
void history_init(History *H);

/* Free all heap strings inside (call at exit). */
void history_free(History *H);

/* Load history from a file (one command per line). Returns 0 on success. */
int history_load(History *H, const char *filepath);

/* Save history to a file (overwrites). Returns 0 on success. */
int history_save(const History *H, const char *filepath);

/* Add a new line to history (skips if identical to the most recent).
   Returns 1 if added, 0 if skipped, -1 on allocation error. */
int history_add(History *H, const char *line);

/* Clear all entries (in-memory). */
void history_clear(History *H);

/* Print history oldest→newest to stdout, one per line. */
void history_print(const History *H);

/* Get entry by “newest-first” index (1 = newest, 2 = next, ...).
   Returns a borrowed pointer (do NOT free), or NULL if out of range. */
const char *history_get_newest(const History *H, int index_one_based);

#endif /* SHELL_HISTORY_H */
