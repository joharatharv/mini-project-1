/* shell/include/util.h */
#ifndef SHELL_UTIL_H
#define SHELL_UTIL_H

/* Return 1 if stdin is a TTY (interactive), else 0 */
int is_stdin_tty(void);

/* Remove a single trailing '\n' or '\r\n' from s if present */
void chomp_newline(char *s);

/* Return 1 if s is NULL or contains only whitespace (spaces/tabs/newlines) */
int is_blank_or_ws(const char *s);

#endif /* SHELL_UTIL_H */
