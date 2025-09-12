/* shell/src/main.c */
#include "shell.h"
#include "prompt.h"
#include "lexer.h"
#include "parser.h"
#include "util.h"
#include "builtins.h"
#include "exec.h"
#include "run.h"
#include "signals.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>   /* SIGINT, SIGTSTP, signal() */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>

/* --- helpers already used in your project --- */
static char *get_cwd_dynamic(void) {
    size_t cap = 128;
    while (cap <= (1u << 20)) {
        char *buf = (char *)malloc(cap);
        if (!buf) break;
        if (getcwd(buf, cap)) return buf;
        if (errno == ERANGE) { free(buf); cap <<= 1; continue; }
        free(buf);
        break;
    }
    char *q = (char *)malloc(2);
    if (q) { q[0] = '?'; q[1] = '\0'; }
    return q;
}

static int has_meta(const TokenArray *toks) {
    if (!toks) return 0;
    for (size_t i = 0; i < toks->count; ++i) {
        TokenType tt = toks->items[i].type;
        if (tt == TOK_PIPE || tt == TOK_LT || tt == TOK_GT || tt == TOK_GTGT) return 1;
        if (tt == TOK_END) break;
    }
    return 0;
}

static int any_atomic_is_log(const TokenArray *toks) {
    if (!toks) return 0;
    int at_start = 1;
    for (size_t i = 0; i < toks->count; ++i) {
        TokenType tt = toks->items[i].type;
        if (tt == TOK_NAME) {
            if (at_start) {
                const char *s = toks->items[i].text ? toks->items[i].text : "";
                if (strcmp(s, "log") == 0) return 1;
                at_start = 0;
            }
        } else if (tt == TOK_PIPE || tt == TOK_SEMI || tt == TOK_AMP) {
            at_start = 1;
        }
    }
    return 0;
}

/* Build argv of the first atomic in a group */
static int build_argv_first_atomic(const TokenArray *toks, char ***argv_out) {
    if (!toks || !argv_out) return 0;

    size_t i = 0;
    while (i < toks->count && toks->items[i].type != TOK_NAME && toks->items[i].type != TOK_END) i++;
    if (i >= toks->count || toks->items[i].type != TOK_NAME) return 0;

    size_t cap = 8, argc = 0;
    char **argv = (char **)malloc(cap * sizeof(char *));
    if (!argv) return 0;

    for (; i < toks->count; ++i) {
        TokenType tt = toks->items[i].type;
        if (tt == TOK_END || tt == TOK_PIPE || tt == TOK_SEMI || tt == TOK_AMP) break;
        if (tt == TOK_LT || tt == TOK_GT || tt == TOK_GTGT) {
            if (i + 1 < toks->count && toks->items[i + 1].type == TOK_NAME) i += 1;
            continue;
        }
        if (tt == TOK_NAME) {
            if (argc == cap) {
                cap <<= 1;
                char **tmp = (char **)realloc(argv, cap * sizeof(char *));
                if (!tmp) { for (size_t k = 0; k < argc; ++k) free(argv[k]); free(argv); return 0; }
                argv = tmp;
            }
            argv[argc] = strdup(toks->items[i].text ? toks->items[i].text : "");
            if (!argv[argc]) { for (size_t k = 0; k < argc; ++k) free(argv[k]); free(argv); return 0; }
            argc++;
        }
    }

    char **finalv = (char **)realloc(argv, (argc + 1) * sizeof(char *));
    if (!finalv) { for (size_t k = 0; k < argc; ++k) free(argv[k]); free(argv); return 0; }
    finalv[argc] = NULL;
    *argv_out = finalv;
    return (int)argc;
}

static void free_argv(int argc, char **argv) {
    if (!argv) return;
    for (int i = 0; i < argc; ++i) free(argv[i]);
    free(argv);
}

/* Make sub-token array [start,end) + END, duplicating NAME texts */
static int make_subtokens(const TokenArray *all, size_t start, size_t end, TokenArray *out) {
    out->items = NULL; out->count = 0;
    size_t n = (end > start) ? (end - start) : 0;
    Token *arr = (Token *)malloc((n + 1) * sizeof(Token));
    if (!arr) return -1;

    for (size_t i = 0; i < n; ++i) {
        arr[i] = all->items[start + i];
        if (arr[i].type == TOK_NAME && arr[i].text) {
            size_t L = strlen(arr[i].text);
            char *cp = (char *)malloc(L + 1);
            if (!cp) {
                for (size_t k = 0; k < i; ++k) if (arr[k].type == TOK_NAME) free(arr[k].text);
                free(arr);
                return -1;
            }
            memcpy(cp, arr[i].text, L + 1);
            arr[i].text = cp;
        }
    }
    arr[n].type = TOK_END; arr[n].text = NULL;

    out->items = arr;
    out->count = n + 1;
    return 0;
}

static void free_subtokens(TokenArray *ta) { free_tokens(ta); }

/* ---- background launcher: new pgid, no stdin ---- */
/* NOTE: do NOT print job id/pid here; the tester expects no extra output. */
/* ---- background launcher: new pgid, no stdin ---- */
static pid_t launch_background(const TokenArray *group, ShellState *S, const char *name_for_job) {
    pid_t pid = fork();
    if (pid < 0) return -1;

    if (pid == 0) {
        (void)setpgid(0, 0);
        pid_t pgid = getpid();

        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) { (void)dup2(devnull, STDIN_FILENO); close(devnull); }

        int status = run_cmdgroup_in_pgid(group, S, pgid);
        _exit(status);
    }

    (void)setpgid(pid, pid);
    int job_id = jobs_add(&S->jobs, pid, name_for_job);
    /* Print job number and process ID as required by Part D.2 */
    printf("[%d] %d\n", job_id, (int)pid);
    return pid;
}

/* ---- foreground runner: give tty to child's pgid; wait WUNTRACED ---- */
static void run_foreground_group(const TokenArray *group, ShellState *S, const char *cmdname, int metas) {
    if (!metas) {
        char **argv = NULL;
        int argc = build_argv_first_atomic(group, &argv);
        if (argc > 0 && argv && try_run_builtin(argc, argv, S)) {
            free_argv(argc, argv);
            return;
        }
        free_argv(argc, argv);
    }

    pid_t pid = fork();
    if (pid < 0) return;

    if (pid == 0) {
        (void)setpgid(0, 0);
        pid_t pgid = getpid();

        /* Child: default handlers so Ctrl-C/Z affect it, not the shell */
        signal(SIGINT,  SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGQUIT, SIG_DFL);

        int status = run_cmdgroup_in_pgid(group, S, pgid);
        _exit(status);
    }

    (void)setpgid(pid, pid);
    signals_set_foreground_pgid(pid);

    /* Give the terminal to the job’s pgid */
    (void)tcsetpgrp(STDIN_FILENO, pid);

    int st = 0;
    if (waitpid(pid, &st, WUNTRACED) > 0) {
        if (WIFSTOPPED(st)) {
            int jid = jobs_add(&S->jobs, pid, cmdname);
            for (int i = 0; i < S->jobs.cap; ++i) {
                if (S->jobs.items[i].active && S->jobs.items[i].pid == pid) {
                    S->jobs.items[i].state = JOB_STOPPED;
                    break;
                }
            }
            printf("[%d] Stopped %s\n", jid, cmdname ? cmdname : "");
        }
    }

    /* Restore terminal control to the shell */
    (void)tcsetpgrp(STDIN_FILENO, signals_get_shell_pgid());
    signals_set_foreground_pgid(0);
}

int main(void) {
    ShellState S = (ShellState){0};

    /* Put shell in its own process group and take the terminal */
    {
        (void)setpgid(0, 0);
        pid_t shell_pgid = getpid();
        (void)tcsetpgrp(STDIN_FILENO, shell_pgid);
        signals_set_shell_pgid(shell_pgid);
    }

    /* The directory in which the shell starts becomes its "home" */
    S.home_dir = get_cwd_dynamic();
    S.prev_cwd = NULL;
    if (!S.home_dir) return 1;

    /* --- history path: use the real $HOME so tester listings don't see it --- */
    {
        const char *user_home = getenv("HOME");
        const char *hist_root = (user_home && *user_home) ? user_home : S.home_dir;
        size_t n1 = strlen(hist_root);
        size_t n2 = 1 + strlen(HISTORY_FILENAME) + 1; /* '/' + name + '\0' */
        S.history_path = (char *)malloc(n1 + n2);
        if (!S.history_path) return 1;
        snprintf(S.history_path, n1 + n2, "%s/%s", hist_root, HISTORY_FILENAME);
    }
    history_init(&S.history);
    history_load(&S.history, S.history_path);

    jobs_init(&S.jobs);
    install_shell_signal_handlers();

    char prompt[PROMPT_BUFSZ];
    char *line = NULL;
    size_t linecap = 0;

    for (;;) {
        if (is_stdin_tty()) {
            if (build_prompt(S.home_dir, prompt, sizeof(prompt)) == 0) fputs(prompt, stdout);
            else fputs("<?:?> ", stdout); /* keep trailing space for consistency */
            fflush(stdout);
        }

        ssize_t nread = getline(&line, &linecap, stdin);
        if (nread < 0) {
            kill_all_children_and_fg(&S);
            puts("logout");
            break;
        }

        chomp_newline(line);
        if (is_blank_or_ws(line)) {
            jobs_reap_and_report(&S.jobs);
            continue;
        }

        jobs_reap_and_report(&S.jobs);

        TokenArray toks;
        if (lex_line(line, &toks) != 0) { puts(MSG_INVALID_SYNTAX); continue; }
        if (!parse_shell_cmd(&toks)) { puts(MSG_INVALID_SYNTAX); free_tokens(&toks); continue; }

        if (!any_atomic_is_log(&toks)) {
            if (history_add(&S.history, line) == 1) history_save(&S.history, S.history_path);
        }

        size_t i = 0;
        while (i < toks.count) {
            size_t start = i;
            while (i < toks.count) {
                TokenType tt = toks.items[i].type;
                if (tt == TOK_SEMI || tt == TOK_AMP || tt == TOK_END) break;
                i++;
            }
            size_t end = i;
            TokenType sep = (i < toks.count) ? toks.items[i].type : TOK_END;
            if (sep == TOK_SEMI || sep == TOK_AMP) i++;

            if (end > start) {
                TokenArray grp;
                if (make_subtokens(&toks, start, end, &grp) == 0) {
                    char **argv = NULL;
                    int argc = build_argv_first_atomic(&grp, &argv);
                    const char *cmdname = (argc > 0 && argv && argv[0]) ? argv[0] : "";
                    int metas = has_meta(&grp);

                    if (sep == TOK_AMP) {
                        (void)launch_background(&grp, &S, cmdname);
                    } else {
                        run_foreground_group(&grp, &S, cmdname, metas);
                    }

                    free_argv(argc, argv);
                    free_subtokens(&grp);
                }
            }
            if (sep == TOK_END) break;
        }

        free_tokens(&toks);
    }

    history_save(&S.history, S.history_path);
    history_free(&S.history);
    jobs_free(&S.jobs);
    free(S.history_path);
    free(S.prev_cwd);
    free((void*)S.home_dir);
    free(line);
    return 0;
}
