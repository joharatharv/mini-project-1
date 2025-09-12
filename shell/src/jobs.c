/* shell/src/jobs.c */
#include "jobs.h"

#include <sys/wait.h> /* waitpid, WNOHANG, WIFEXITED */
#include <stdlib.h>   /* malloc, realloc, free */
#include <string.h>   /* strdup */
#include <stdio.h>    /* printf */
#include <errno.h>    /* errno */

static int ensure_cap(Jobs *J, int need) {
    if (J->cap >= need) return 0;
    int ncap = J->cap ? J->cap * 2 : 8;
    if (ncap < need) ncap = need;
    Job *ni = (Job *)realloc(J->items, ncap * sizeof(Job));
    if (!ni) return -1;
    J->items = ni;
    for (int i = J->cap; i < ncap; ++i) {
        J->items[i].active = 0;
        J->items[i].id = 0;
        J->items[i].pid = -1;
        J->items[i].name = NULL;
        J->items[i].state = JOB_RUNNING;
    }
    J->cap = ncap;
    return 0;
}

void jobs_init(Jobs *J) {
    if (!J) return;
    J->items = NULL;
    J->count = 0;
    J->cap = 0;
    J->next_id = 1;
}

void jobs_free(Jobs *J) {
    if (!J) return;
    for (int i = 0; i < J->cap; ++i) {
        if (J->items[i].active) {
            free(J->items[i].name);
            J->items[i].name = NULL;
            J->items[i].active = 0;
        }
    }
    free(J->items);
    J->items = NULL;
    J->cap = 0;
    J->count = 0;
    J->next_id = 1;
}

int jobs_add(Jobs *J, pid_t pid, const char *name) {
    if (!J || pid <= 0) return -1;
    if (ensure_cap(J, J->count + 1) != 0) return -1;

    /* find a free slot */
    int idx = -1;
    for (int i = 0; i < J->cap; ++i) {
        if (!J->items[i].active) { idx = i; break; }
    }
    if (idx < 0) return -1;

    J->items[idx].active = 1;
    J->items[idx].pid = pid;
    J->items[idx].id = J->next_id++;
    J->items[idx].state = JOB_RUNNING;
    J->items[idx].name = name ? strdup(name) : strdup("");
    if (!J->items[idx].name) {
        J->items[idx].active = 0;
        return -1;
    }
    J->count += 1;
    return J->items[idx].id;
}

void jobs_reap_and_report(Jobs *J) {
    if (!J) return;

    for (int i = 0; i < J->cap; ++i) {
        if (!J->items[i].active) continue;

        int status = 0;
        pid_t r = waitpid(J->items[i].pid, &status, WNOHANG);
        if (r == 0) continue;  /* still running */

        const char *name = J->items[i].name ? J->items[i].name : "";
        int pid = (int)J->items[i].pid;

        int normal = 0;
        if (r > 0) {
            if (WIFEXITED(status)) {
                normal = (WEXITSTATUS(status) == 0);  /* ONLY status 0 is normal */
            } else if (WIFSIGNALED(status)) {
                normal = 0;
            } else {
                normal = 0;
            }
        }

        if (normal) {
            printf("%s with pid %d exited normally\n", name, pid);
        } else {
            printf("%s with pid %d exited abnormally\n", name, pid);
        }

        /* free the slot */
        free(J->items[i].name);
        J->items[i].name = NULL;
        J->items[i].active = 0;
        J->items[i].pid = -1;
        J->items[i].state = JOB_RUNNING;
        if (J->count > 0) J->count -= 1;
    }
}


