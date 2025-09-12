/* shell/src/logcmd.c */
#include "logcmd.h"
#include "lexer.h"
#include "parser.h"
#include "builtins.h"
#include "exec.h"
#include "history.h"
#include "shell.h"

#include <stdio.h>    /* puts */
#include <stdlib.h>   /* strtol, malloc, free */
#include <string.h>   /* strcmp, strdup */

/* Build argv for the FIRST atomic (ignore pipes/;/& and redirs). */
static int build_argv_first_atomic(const TokenArray *toks, char ***argv_out) {
    if (!toks || !argv_out) return 0;

    /* Find start of first atomic (a TOK_NAME). */
    size_t i = 0;
    while (i < toks->count &&
           toks->items[i].type != TOK_NAME &&
           toks->items[i].type != TOK_END) {
        i++;
    }
    if (i >= toks->count || toks->items[i].type != TOK_NAME) return 0;

    size_t cap = 8, argc = 0;
    char **argv = (char **)malloc(cap * sizeof(char *));
    if (!argv) return 0;

    for (; i < toks->count; ++i) {
        TokenType tt = toks->items[i].type;
        if (tt == TOK_END || tt == TOK_PIPE || tt == TOK_SEMI || tt == TOK_AMP) {
            break; /* end of first atomic / cmd_group */
        }
        if (tt == TOK_LT || tt == TOK_GT || tt == TOK_GTGT) {
            /* Skip operator + following NAME if present */
            if (i + 1 < toks->count && toks->items[i + 1].type == TOK_NAME) {
                i += 1;
            }
            continue;
        }
        if (tt == TOK_NAME) {
            if (argc == cap) {
                cap *= 2;
                char **tmp = (char **)realloc(argv, cap * sizeof(char *));
                if (!tmp) {
                    for (size_t k = 0; k < argc; ++k) free(argv[k]);
                    free(argv);
                    return 0;
                }
                argv = tmp;
            }
            argv[argc] = strdup(toks->items[i].text ? toks->items[i].text : "");
            if (!argv[argc]) {
                for (size_t k = 0; k < argc; ++k) free(argv[k]);
                free(argv);
                return 0;
            }
            argc++;
        }
    }

    char **finalv = (char **)realloc(argv, (argc + 1) * sizeof(char *));
    if (!finalv) {
        for (size_t k = 0; k < argc; ++k) free(argv[k]);
        free(argv);
        return 0;
    }
    finalv[argc] = NULL;
    *argv_out = finalv;
    return (int)argc;
}

static void free_argv(int argc, char **argv) {
    if (!argv) return;
    for (int i = 0; i < argc; ++i) free(argv[i]);
    free(argv);
}

/* Execute a command line without storing it in history. */
static void execute_line_no_history(const char *line, ShellState *S) {
    if (!line || !S) return;

    TokenArray toks;
    if (lex_line(line, &toks) != 0) return;

    int ok = parse_shell_cmd(&toks);
    if (!ok) {
        puts(MSG_INVALID_SYNTAX);
        free_tokens(&toks);
        return;
    }

    char **argv = NULL;
    int argc = build_argv_first_atomic(&toks, &argv);
    if (argc > 0 && argv) {
        if (!try_run_builtin(argc, argv, S)) {
            run_external(argc, argv);
        }
    }
    free_argv(argc, argv);
    free_tokens(&toks);
}

int cmd_log(int argc, char **argv, ShellState *S) {
    if (!S) return -1;

    /* No args → print oldest → newest */
    if (argc == 1) {
        history_print(&S->history);
        return 0;
    }

    /* purge */
    if (argc == 2 && strcmp(argv[1], "purge") == 0) {
        history_clear(&S->history);
        if (S->history_path) {
            history_save(&S->history, S->history_path);
        }
        return 0;
    }

    /* execute <index> ; index is 1=newest */
    if (argc == 3 && strcmp(argv[1], "execute") == 0) {
        char *endp = NULL;
        long idx = strtol(argv[2], &endp, 10);
        if (!endp || *endp != '\0' || idx <= 0 || idx > S->history.count) {
            /* Bad index → do nothing (spec doesn't require error text) */
            return -1;
        }
        const char *line = history_get_newest(&S->history, (int)idx);
        if (line && line[0]) {
            execute_line_no_history(line, S);
        }
        return 0;
    }

    /* Unrecognized pattern → behave like plain "log" */
    history_print(&S->history);
    return 0;
}
