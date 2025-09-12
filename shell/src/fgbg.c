/* shell/src/fgbg.c */
#include "fgbg.h"
#include "jobs.h"
#include "signals.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

/* Helper: find job by id; if jobnum==0, return most recent */
static Job *find_job(Jobs *J, int jobnum) {
    if (!J || J->count == 0) return NULL;
    if (jobnum <= 0) {
        /* find highest id among active */
        int maxid = -1;
        Job *found = NULL;
        for (int i = 0; i < J->cap; ++i) {
            if (J->items[i].active && J->items[i].id > maxid) {
                maxid = J->items[i].id;
                found = &J->items[i];
            }
        }
        return found;
    }
    for (int i = 0; i < J->cap; ++i) {
        if (J->items[i].active && J->items[i].id == jobnum) {
            return &J->items[i];
        }
    }
    return NULL;
}

int cmd_fg(int argc, char **argv, ShellState *S) {
    int jobnum = 0;
    if (argc >= 2) {
        jobnum = atoi(argv[1]);
    }
    Job *j = find_job(&S->jobs, jobnum);
    if (!j) {
        puts("No such job");
        return 1;
    }

    printf("%s\n", j->name ? j->name : "");
    fflush(stdout);

    pid_t pid = j->pid;
    signals_set_foreground_pgid(pid);

    if (j->state == JOB_STOPPED) {
        kill(pid, SIGCONT);
    }

    int status = 0;
    if (waitpid(pid, &status, WUNTRACED) > 0) {
        if (WIFSTOPPED(status)) {
            j->state = JOB_STOPPED;
            printf("[%d] Stopped %s\n", j->id, j->name ? j->name : "");
        } else {
            j->active = 0;
            free(j->name); j->name = NULL;
        }
    }
    signals_set_foreground_pgid(0);
    return 0;
}

int cmd_bg(int argc, char **argv, ShellState *S) {
    int jobnum = 0;
    if (argc >= 2) {
        jobnum = atoi(argv[1]);
    }
    Job *j = find_job(&S->jobs, jobnum);
    if (!j) {
        puts("No such job");
        return 1;
    }

    if (j->state == JOB_RUNNING) {
        puts("Job already running");
        return 1;
    }

    kill(j->pid, SIGCONT);
    j->state = JOB_RUNNING;
    printf("[%d] %s &\n", j->id, j->name ? j->name : "");
    return 0;
}
