/* shell/include/jobs.h */
#ifndef SHELL_JOBS_H
#define SHELL_JOBS_H

#include <sys/types.h> /* pid_t */

/* Simple job states for Part D.2 */
typedef enum {
    JOB_RUNNING = 0,
    JOB_STOPPED = 1  /* reserved for later parts (Ctrl-Z, bg/fg) */
} JobState;

typedef struct {
    int      id;          /* 1-based job number assigned at add-time */
    pid_t    pid;         /* wrapper process pid (the background group) */
    char    *name;        /* command name to report (argv[0]) */
    JobState state;       /* running/stopped */
    int      active;      /* 1 if slot in use */
} Job;

typedef struct {
    Job  *items;
    int   count;      /* number of active jobs */
    int   cap;        /* capacity of items */
    int   next_id;    /* next job number to assign (monotonic) */
} Jobs;

/* Initialize and destroy */
void jobs_init(Jobs *J);
void jobs_free(Jobs *J);

/* Add a new running job.
   - Copies `name` (use argv[0] or a short label).
   - Returns the assigned job number on success, or -1 on error. */
int jobs_add(Jobs *J, pid_t pid, const char *name);

/* Reap any finished background jobs and print required messages:
     "<name> with pid <pid> exited normally"
     "<name> with pid <pid> exited abnormally"
   Should be called before reading each new input line. */
void jobs_reap_and_report(Jobs *J);

#endif /* SHELL_JOBS_H */
