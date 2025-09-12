/* shell/src/prompt.c */
/* Replacement that avoids PATH_MAX by using dynamic getcwd(). */
#include "prompt.h"

#include <unistd.h>     /* gethostname, getcwd, geteuid */
#include <pwd.h>        /* getpwuid */
#include <string.h>     /* strlen, strncmp, memcpy, snprintf */
#include <stdio.h>      /* snprintf */
#include <stdlib.h>     /* malloc, free */
#include <errno.h>      /* errno, ERANGE */

/* Safe string length */
static size_t s_len(const char *s) {
    return s ? strlen(s) : 0u;
}

/* Check if 'prefix' is a directory prefix of 'path'.
   True if path starts with prefix and is equal OR next char is '/' */
static int is_dir_prefix(const char *path, const char *prefix) {
    size_t lp = s_len(prefix);
    size_t ls = s_len(path);
    if (lp == 0 || lp > ls) return 0;
    if (strncmp(path, prefix, lp) != 0) return 0;
    if (ls == lp) return 1;
    return path[lp] == '/';
}

/* Dynamically obtain CWD, growing the buffer until it fits.
   Returns heap-allocated string (caller must free), or "?" (heap copy) on failure. */
static char *get_cwd_dynamic(void) {
    size_t cap = 128;
    while (cap <= (1u << 20)) { /* cap up to ~1MB just in case */
        char *buf = (char *)malloc(cap);
        if (!buf) break;
        if (getcwd(buf, cap)) {
            return buf; /* success */
        }
        if (errno == ERANGE) {
            free(buf);
            cap <<= 1;  /* grow and retry */
            continue;
        }
        /* Other error */
        free(buf);
        break;
    }
    /* Fallback: return "?" */
    char *q = (char *)malloc(2);
    if (q) { q[0] = '?'; q[1] = '\0'; }
    return q;
}

int build_prompt(const char *home_dir, char *out, size_t out_size) {
    if (!out || out_size == 0) return -1;

    /* Username */
    const char *username = "unknown";
    {
        struct passwd *pw = getpwuid(geteuid());
        if (pw && pw->pw_name && pw->pw_name[0] != '\0') {
            username = pw->pw_name;
        }
    }

    /* Hostname */
    char host[256];
    if (gethostname(host, sizeof(host)) != 0 || host[0] == '\0') {
        memcpy(host, "unknown", 8); /* includes '\0' */
    }

    /* Current directory (dynamic) */
    char *cwd = get_cwd_dynamic();
    if (!cwd) return -1; /* allocation failure */

    /* '~' substitution */
    const char *path_display = cwd;
    char *tilde_buf = NULL;

    if (home_dir && home_dir[0] != '\0' && is_dir_prefix(cwd, home_dir)) {
        size_t home_len = strlen(home_dir);
        if (cwd[home_len] == '\0') {
            /* cwd == home_dir */
            tilde_buf = (char *)malloc(2);
            if (!tilde_buf) { free(cwd); return -1; }
            tilde_buf[0] = '~'; tilde_buf[1] = '\0';
        } else {
            /* cwd is inside home_dir */
            size_t rem_len = strlen(cwd + home_len); /* includes leading '/' */
            tilde_buf = (char *)malloc(1 + rem_len + 1); /* '~' + remainder + '\0' */
            if (!tilde_buf) { free(cwd); return -1; }
            tilde_buf[0] = '~';
            memcpy(tilde_buf + 1, cwd + home_len, rem_len + 1);
        }
        path_display = tilde_buf;
    }

    /* Format: <Username@SystemName:current_path> */
    int n = snprintf(out, out_size, "<%s@%s:%s> ", username, host, path_display);

    free(tilde_buf);
    free(cwd);

    if (n < 0 || (size_t)n >= out_size) return -1;
    return 0;
}
