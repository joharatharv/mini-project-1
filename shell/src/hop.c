/* shell/src/hop.c */
#include "hop.h"

#include <unistd.h>   /* chdir, getcwd */
#include <stdio.h>    /* puts */
#include <string.h>   /* strcmp */
#include <stdlib.h>   /* malloc, free */
#include <errno.h>    /* errno */
#include "shell.h"    /* MSG_NO_SUCH_DIR */

/* Get current working directory as a heap string (portable, dynamic). */
static char *get_cwd_dynamic(void) {
    size_t cap = 128;
    while (cap <= (1u << 20)) { /* up to ~1MB */
        char *buf = (char *)malloc(cap);
        if (!buf) break;
        if (getcwd(buf, cap)) return buf;
        free(buf);
        if (errno == ERANGE) { cap <<= 1; continue; }
        break;
    }
    return NULL;
}

/* Swap pointers to strings (used for "-" semantics). */
static void swap_ptrs(char **a, char **b) {
    char *t = *a; *a = *b; *b = t;
}

/* Attempt to chdir to 'target', updating S->prev_cwd on success.
   Returns 0 on success, non-zero on failure (and prints MSG_NO_SUCH_DIR). */
static int hop_to_target(const char *target, ShellState *S) {
    char *before = get_cwd_dynamic(); /* save current directory */
    if (!before) before = NULL;       /* best-effort */

    if (chdir(target) != 0) {
        if (before) free(before);
        puts(MSG_NO_SUCH_DIR);
        return -1;
    }

    /* Success: update prev_cwd to directory we came from. */
    if (S) {
        if (S->prev_cwd) free(S->prev_cwd);
        S->prev_cwd = before; /* may be NULL if allocation failed; ok */
    } else if (before) {
        free(before);
    }
    return 0;
}

int cmd_hop(int argc, char **argv, ShellState *S) {
    int rc = 0;

    /* No args -> behave like "~" */
    if (argc <= 1) {
        if (S && S->home_dir) {
            if (hop_to_target(S->home_dir, S) != 0) rc = -1;
        }
        return rc;
    }

    /* Process each argument sequentially */
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];

        if (strcmp(arg, ".") == 0) {
            /* no-op */
            continue;
        } else if (strcmp(arg, "~") == 0) {
            if (S && S->home_dir) {
                if (hop_to_target(S->home_dir, S) != 0) rc = -1;
            }
        } else if (strcmp(arg, "..") == 0) {
            if (hop_to_target("..", S) != 0) rc = -1;
        } else if (strcmp(arg, "-") == 0) {
            /* Go to previous directory if known; else do nothing. */
            if (S && S->prev_cwd) {
                /* Swap: after successful chdir, prev should become the old cwd (toggle) */
                char *current = get_cwd_dynamic();
                if (current) {
                    if (chdir(S->prev_cwd) != 0) {
                        /* Failed to go to prev; keep state, report error */
                        free(current);
                        puts(MSG_NO_SUCH_DIR);
                        rc = -1;
                    } else {
                        /* Success: toggle prev <-> current */
                        swap_ptrs(&S->prev_cwd, &current);
                        if (current) free(current);
                    }
                } else {
                    /* If we can't get current cwd, attempt anyway, and if success keep prev as-is */
                    if (chdir(S->prev_cwd) != 0) {
                        puts(MSG_NO_SUCH_DIR);
                        rc = -1;
                    }
                    /* Without knowing 'current', we can't safely toggle; leave prev_cwd unchanged. */
                }
            } /* else: no previous dir set yet → no-op */
        } else {
            /* relative or absolute path */
            if (hop_to_target(arg, S) != 0) rc = -1;
        }
    }

    return rc;
}
