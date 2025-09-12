/* shell/src/activities.c */
#include "activities.h"
#include "jobs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Comparison for qsort: by command name (ASCII lexicographic) */
static int cmp_jobs(const void *a, const void *b) {
    const Job *ja = *(const Job * const *)a;
    const Job *jb = *(const Job * const *)b;
    const char *na = ja->name ? ja->name : "";
    const char *nb = jb->name ? jb->name : "";
    return strcmp(na, nb);
}

int cmd_activities(int argc, char **argv, ShellState *S) {
    (void)argc; (void)argv;
    if (!S) return 1;

    /* Count active jobs */
    int n = 0;
    for (int i = 0; i < S->jobs.cap; ++i) {
        if (S->jobs.items[i].active) n++;
    }
    if (n == 0) return 0;

    /* Collect pointers */
    Job **list = (Job **)malloc(n * sizeof(Job *));
    if (!list) return 1;
    int k = 0;
    for (int i = 0; i < S->jobs.cap; ++i) {
        if (S->jobs.items[i].active) {
            list[k++] = &S->jobs.items[i];
        }
    }

    /* Sort */
    qsort(list, n, sizeof(Job *), cmp_jobs);

    /* Print */
    for (int i = 0; i < n; ++i) {
        const Job *j = list[i];
        const char *state_str = (j->state == JOB_RUNNING) ? "Running" : "Stopped";
        printf("[%d] : %s - %s\n", (int)j->pid,
               j->name ? j->name : "",
               state_str);
    }

    free(list);
    return 0;
}
