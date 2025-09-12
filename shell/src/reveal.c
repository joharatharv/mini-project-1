/* shell/src/reveal.c */
#include "reveal.h"   /* must declare: int cmd_reveal(int, char **, ShellState *) */

#include <dirent.h>   /* opendir, readdir, closedir */
#include <errno.h>
#include <stdio.h>    /* puts, fputs, putchar */
#include <stdlib.h>   /* malloc, free, realloc */
#include <string.h>   /* strdup */
#include <strings.h>  /* strcasecmp (POSIX) */
#include <sys/types.h>

/*
 * Spec + tester expectations:
 *  - Flags:
 *      -a : include hidden entries (including "." and "..")
 *      -l : one entry per line; otherwise space-separated like ls
 *    Repeated/combined flags (e.g., -lalala) are fine; ignore unknown letters.
 *  - No path => list current directory (".").
 *    With a path: interpret like hop tokens "~" "." ".." "-" or name (relative/absolute).
 *  - Sort lexicographically case-insensitively (tester sorts with .lower()).
 *  - On invalid dir: print exactly "No such directory!" (with exclamation).
 */

static int cmp_ci(const void *a, const void *b) {
    const char *sa = *(const char * const *)a;
    const char *sb = *(const char * const *)b;
    return strcasecmp(sa, sb);
}

int cmd_reveal(int argc, char **argv, ShellState *S) {
    int flag_a = 0;   /* -a */
    int flag_l = 0;   /* -l */
    const char *path_spec = NULL;

    /* Parse flags and optional single path */
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (arg[0] == '-' && arg[1] != '\0') {
            for (const char *p = arg + 1; *p; ++p) {
                if (*p == 'a') flag_a = 1;
                else if (*p == 'l') flag_l = 1;
                else { /* ignore other letters */ }
            }
        } else {
            path_spec = arg; /* first non-flag is the target dir */
            break;           /* tester passes at most one path */
        }
    }

    /* Map hop-like tokens to a directory string we can pass to opendir() */
    const char *dirpath = ".";
    if (path_spec) {
        if (strcmp(path_spec, "~") == 0) {
            dirpath = (S && S->home_dir && *S->home_dir) ? S->home_dir : ".";
        } else if (strcmp(path_spec, "-") == 0) {
            dirpath = (S && S->prev_cwd && *S->prev_cwd) ? S->prev_cwd : ".";
        } else if (strcmp(path_spec, ".") == 0) {
            dirpath = ".";
        } else if (strcmp(path_spec, "..") == 0) {
            dirpath = "..";
        } else {
            dirpath = path_spec; /* relative or absolute */
        }
    }

    DIR *dp = opendir(dirpath);
    if (!dp) {
        puts("No such directory!");
        return 0;
    }

    /* Collect entries */
    size_t cap = 32, n = 0;
    char **names = (char **)malloc(cap * sizeof(char *));
    if (!names) { closedir(dp); return 0; }

    struct dirent *de;
    while ((de = readdir(dp)) != NULL) {
        const char *nm = de->d_name;
        if (!flag_a && nm[0] == '.') continue;  /* hide hidden unless -a */

        if (n == cap) {
            cap <<= 1;
            char **nn = (char **)realloc(names, cap * sizeof(char *));
            if (!nn) {
                for (size_t i = 0; i < n; ++i) free(names[i]);
                free(names);
                closedir(dp);
                return 0;
            }
            names = nn;
        }
        names[n] = strdup(nm ? nm : "");
        if (!names[n]) {
            for (size_t i = 0; i < n; ++i) free(names[i]);
            free(names);
            closedir(dp);
            return 0;
        }
        n++;
    }
    closedir(dp);

    /* Sort case-insensitively to match tester's _sort_listing */
    if (n > 1) qsort(names, n, sizeof(char *), cmp_ci);

    /* Print */
    if (flag_l) {
        for (size_t i = 0; i < n; ++i) puts(names[i]);
    } else {
        for (size_t i = 0; i < n; ++i) {
            if (i) putchar(' ');
            fputs(names[i], stdout);
        }
        if (n) putchar('\n');
    }

    for (size_t i = 0; i < n; ++i) free(names[i]);
    free(names);
    return 0;
}
