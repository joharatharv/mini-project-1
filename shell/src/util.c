/* shell/src/util.c */
#include "util.h"

#include <unistd.h>   /* isatty */
#include <ctype.h>    /* isspace */

int is_stdin_tty(void) {
    return isatty(0) ? 1 : 0;
}

void chomp_newline(char *s) {
    if (!s) return;
    char *p = s;
    while (*p) p++;
    if (p == s) return;
    /* p points to '\0'; check previous chars for \n or \r\n */
    if (p > s && p[-1] == '\n') {
        p[-1] = '\0';
        if (p - s >= 2 && p[-2] == '\r') {
            p[-2] = '\0';
        }
    }
}

int is_blank_or_ws(const char *s) {
    if (!s) return 1;
    for (const char *p = s; *p; ++p) {
        if (!isspace((unsigned char)*p)) return 0;
    }
    return 1;
}
