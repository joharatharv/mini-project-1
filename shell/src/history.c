/* shell/src/history.c */
#include "history.h"

#include <sys/types.h> /* ssize_t for getline */
#include <stdio.h>     /* FILE, fopen, getline, fprintf, fclose */
#include <stdlib.h>    /* free, malloc */
#include <string.h>    /* strlen, strcmp, strdup */

/* --- helpers for ring buffer indexing --- */
static int idx_newest(const History *H) {
    if (!H || H->count <= 0) return -1;
    return (H->start + H->count - 1) % HISTORY_MAX;
}

static int idx_at(const History *H, int k) { /* k in [0..count-1], oldest..newest */
    return (H->start + k) % HISTORY_MAX;
}

/* --- API impl --- */
void history_init(History *H) {
    if (!H) return;
    for (int i = 0; i < HISTORY_MAX; ++i) H->items[i] = NULL;
    H->count = 0;
    H->start = 0;
}

void history_free(History *H) {
    if (!H) return;
    for (int i = 0; i < HISTORY_MAX; ++i) {
        free(H->items[i]);
        H->items[i] = NULL;
    }
    H->count = 0;
    H->start = 0;
}

static void rstrip_newline(char *s) {
    if (!s) return;
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[--n] = '\0';
    }
}

int history_load(History *H, const char *filepath) {
    if (!H || !filepath) return -1;
    FILE *f = fopen(filepath, "r");
    if (!f) return -1; /* file may not exist on first run */

    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    while ((n = getline(&line, &cap, f)) >= 0) {
        (void)n;
        rstrip_newline(line);
        history_add(H, line);
    }
    free(line);
    fclose(f);
    return 0;
}

int history_save(const History *H, const char *filepath) {
    if (!H || !filepath) return -1;
    FILE *f = fopen(filepath, "w");
    if (!f) return -1;

    for (int k = 0; k < H->count; ++k) {
        int i = idx_at(H, k);
        if (H->items[i]) {
            fprintf(f, "%s\n", H->items[i]);
        }
    }
    fclose(f);
    return 0;
}

int history_add(History *H, const char *line) {
    if (!H || !line) return -1;

    /* Skip if identical to newest */
    if (H->count > 0) {
        int ni = idx_newest(H);
        const char *last = H->items[ni] ? H->items[ni] : "";
        if (strcmp(last, line) == 0) {
            return 0; /* not added */
        }
    }

    char *copy = strdup(line);
    if (!copy) return -1;

    if (H->count < HISTORY_MAX) {
        int pos = idx_at(H, H->count);
        H->items[pos] = copy;
        H->count += 1;
    } else {
        /* Overwrite oldest and advance start */
        free(H->items[H->start]);
        H->items[H->start] = copy;
        H->start = (H->start + 1) % HISTORY_MAX;
    }
    return 1; /* added */
}

void history_clear(History *H) {
    if (!H) return;
    for (int i = 0; i < HISTORY_MAX; ++i) {
        free(H->items[i]);
        H->items[i] = NULL;
    }
    H->count = 0;
    H->start = 0;
}

void history_print(const History *H) {
    if (!H) return;
    for (int k = 0; k < H->count; ++k) {
        int i = idx_at(H, k);
        if (H->items[i]) {
            puts(H->items[i]);
        }
    }
}

const char *history_get_newest(const History *H, int index_one_based) {
    if (!H || index_one_based <= 0 || index_one_based > H->count) return NULL;
    int newest = idx_newest(H);
    int offset = index_one_based - 1; /* 0 = newest */
    int idx = newest - offset;
    while (idx < 0) idx += HISTORY_MAX;
    return H->items[idx];
}
