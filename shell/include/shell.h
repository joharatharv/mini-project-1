/* shell/include/shell.h — update: add Jobs for background tasks */
#ifndef SHELL_SHELL_H
#define SHELL_SHELL_H

/* Prompt buffer size, independent of PATH_MAX */
#define PROMPT_BUFSZ 4096

/* Spec-mandated messages (exact text) */
#define MSG_INVALID_SYNTAX         "Invalid Syntax!"
#define MSG_NO_SUCH_DIR            "No such directory!"
#define MSG_NO_SUCH_FILE_OR_DIR    "No such file or directory"

/* History config */
#define HISTORY_MAX 15
#define HISTORY_FILENAME ".mysh_history"

#include "history.h"
#include "jobs.h"

/* --- Shell runtime state (for builtins, history, jobs) --- */
typedef struct ShellState {
    /* Absolute path captured at shell startup (the shell's "home"). */
    const char *home_dir;

    /* Previous directory for `hop -` (heap string; managed by the shell). */
    char *prev_cwd;

    /* Persistent command history */
    History history;
    char *history_path; /* absolute path to history file (home_dir + "/" + HISTORY_FILENAME) */

    /* Background jobs (Part D.2) */
    Jobs jobs;
} ShellState;

#endif /* SHELL_SHELL_H */
