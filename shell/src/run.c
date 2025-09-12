#include "run.h"
#include "lexer.h"

#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <signal.h>

/* -------- stage + parsing -------- */
typedef struct Stage {
    char **argv;
    int    argc;
    char  *in_path;
    char  *out_path;
    int    out_append;
} Stage;

static void stage_free(Stage *st) {
    if (!st) return;
    if (st->argv) {
        for (int i = 0; i < st->argc; ++i) free(st->argv[i]);
        free(st->argv);
        st->argv = NULL;
    }
    st->argc = 0;
    free(st->in_path); st->in_path = NULL;
    free(st->out_path); st->out_path = NULL;
    st->out_append = 0;
}

static int argv_push(Stage *st, const char *s) {
    int newc = st->argc + 1;
    char **nv = (char **)realloc(st->argv, (newc + 1) * sizeof(char *));
    if (!nv) return -1;
    st->argv = nv;
    st->argv[st->argc] = strdup(s ? s : "");
    if (!st->argv[st->argc]) return -1;
    st->argc = newc;
    st->argv[st->argc] = NULL;
    return 0;
}

typedef struct { Stage *items; int count, cap; } StageVec;

static void stages_init(StageVec *v){ v->items=NULL; v->count=v->cap=0; }
static void stages_free(StageVec *v){
    if (!v) return;
    for (int i=0;i<v->count;i++) stage_free(&v->items[i]);
    free(v->items); v->items=NULL; v->count=v->cap=0;
}
static int stages_push(StageVec *v, Stage *st){
    if (v->count == v->cap) {
        int n = v->cap ? v->cap * 2 : 4;
        Stage *ni = (Stage*)realloc(v->items, n * sizeof(Stage));
        if (!ni) {
            return -1;
        }
        v->items = ni;
        v->cap = n;
    }
    v->items[v->count++] = *st;
    return 0;
}

static int parse_first_cmd_group(const TokenArray *toks, StageVec *out){
    stages_init(out);
    Stage cur = (Stage){0}; int have = 0;

    for (size_t i=0; i<toks->count; i++){
        TokenType tt = toks->items[i].type;
        if (tt==TOK_END || tt==TOK_SEMI || tt==TOK_AMP) break;

        if (tt==TOK_PIPE){
            if (!have || cur.argc==0) { stage_free(&cur); stages_free(out); return -1; }
            if (stages_push(out, &cur)!=0) { stage_free(&cur); stages_free(out); return -1; }
            cur = (Stage){0}; have = 0; continue;
        }
        if (tt==TOK_NAME){
            have = 1;
            if (argv_push(&cur, toks->items[i].text?toks->items[i].text:"")!=0){
                stage_free(&cur); stages_free(out); return -1;
            }
            continue;
        }
        if (tt==TOK_LT){
            if (i+1<toks->count && toks->items[i+1].type==TOK_NAME){
                free(cur.in_path);
                cur.in_path = strdup(toks->items[i+1].text?toks->items[i+1].text:"");
                i += 1;
            }
            continue;
        }
        if (tt==TOK_GT || tt==TOK_GTGT){
            if (i+1<toks->count && toks->items[i+1].type==TOK_NAME){
                free(cur.out_path);
                cur.out_path = strdup(toks->items[i+1].text?toks->items[i+1].text:"");
                cur.out_append = (tt==TOK_GTGT)?1:0;
                i += 1;
            }
            continue;
        }
    }

    if (have && cur.argc>0){
        if (stages_push(out, &cur)!=0) { stage_free(&cur); stages_free(out); return -1; }
    } else {
        stage_free(&cur);
    }
    return 0;
}

/* -------- exec helpers -------- */
static int open_input_or_print(const char *path){
    int fd = open(path, O_RDONLY);
    if (fd < 0) puts(MSG_NO_SUCH_FILE_OR_DIR);
    return fd;
}
static int open_output(const char *path,int append){
    int flags = O_WRONLY | O_CREAT | (append?O_APPEND:O_TRUNC);
    return open(path, flags, 0644);
}
static void child_apply_redirs(const Stage *st){
    if (st->in_path){
        int fd = open_input_or_print(st->in_path);
        if (fd < 0) _exit(1);
        if (dup2(fd, STDIN_FILENO) < 0) { close(fd); _exit(1); }
        close(fd);
    }
    if (st->out_path){
        int fd = open_output(st->out_path, st->out_append);
        if (fd < 0) _exit(1);
        if (dup2(fd, STDOUT_FILENO) < 0) { close(fd); _exit(1); }
        close(fd);
    }
}

/* -------- run, forcing children into pgid if pgid>0 -------- */
static int run_single_stage_pgid(const Stage *st, pid_t pgid){
    pid_t pid = fork();
    if (pid < 0) return 1;

    if (pid == 0){
        if (pgid > 0) (void)setpgid(0, pgid);

        /* reset signals so job control works (Ctrl-C/Z) */
        signal(SIGINT,  SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGQUIT, SIG_DFL);

        child_apply_redirs(st);
        execvp(st->argv[0], st->argv);
        _exit(127);
    }
    if (pgid > 0) (void)setpgid(pid, pgid);

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return 1;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 1;
}

static int run_pipeline_pgid(StageVec *sv, pid_t pgid){
    int n = sv->count;
    if (n <= 0) return 0;
    if (n == 1) return run_single_stage_pgid(&sv->items[0], pgid);

    int prev_read = -1;
    pid_t *pids = (pid_t*)malloc(n * sizeof(pid_t));
    if (!pids) return 1;

    for (int i=0; i<n; i++){
        int pipefd[2] = {-1,-1};
        if (i < n-1) {
            if (pipe(pipefd) < 0) { free(pids); return 1; }
        }

        pid_t pid = fork();
        if (pid < 0){
            if (pipefd[0]!=-1) close(pipefd[0]);
            if (pipefd[1]!=-1) close(pipefd[1]);
            pids[i] = -1; continue;
        }
        if (pid == 0){
            if (pgid > 0) (void)setpgid(0, pgid);

            /* reset signals so job control works (Ctrl-C/Z) */
            signal(SIGINT,  SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);

            if (prev_read != -1) {
                if (dup2(prev_read, STDIN_FILENO) < 0) _exit(1);
            }
            if (i < n-1) {
                if (dup2(pipefd[1], STDOUT_FILENO) < 0) _exit(1);
            }
            if (prev_read!=-1) close(prev_read);
            if (pipefd[0]!=-1) close(pipefd[0]);
            if (pipefd[1]!=-1) close(pipefd[1]);

            child_apply_redirs(&sv->items[i]);
            execvp(sv->items[i].argv[0], sv->items[i].argv);
            _exit(127);
        }

        if (pgid > 0) (void)setpgid(pid, pgid);
        pids[i] = pid;

        if (prev_read!=-1) close(prev_read);
        if (pipefd[1]!=-1) close(pipefd[1]);
        prev_read = (i < n-1) ? pipefd[0] : -1;
    }
    if (prev_read!=-1) close(prev_read);

    int last_status = 1;
    for (int i=0; i<n; i++){
        if (pids[i] <= 0) continue;
        int st = 0;
        if (waitpid(pids[i], &st, 0) > 0){
            if (i == n-1){
                if (WIFEXITED(st)) last_status = WEXITSTATUS(st);
                else last_status = 1;
            }
        }
    }
    free(pids);
    return last_status;
}

/* -------- public API -------- */
int run_cmdgroup_in_pgid(const TokenArray *toks, ShellState *S, pid_t pgid){
    (void)S;
    StageVec sv; if (parse_first_cmd_group(toks, &sv) != 0) return 1;
    int rc = (sv.count > 0) ? run_pipeline_pgid(&sv, pgid) : 0;
    stages_free(&sv);
    return rc;
}

int run_cmdgroup(const TokenArray *toks, ShellState *S){
    return run_cmdgroup_in_pgid(toks, S, 0); /* no forced pgid */
}
