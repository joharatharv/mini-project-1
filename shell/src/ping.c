/* shell/src/ping.c */
#include "ping.h"

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>

int cmd_ping(int argc, char **argv, ShellState *S) {
    (void)S;
    if (argc != 3) return 1;

    int pid = atoi(argv[1]);
    int sig_raw = atoi(argv[2]);
    if (pid <= 0) {
        puts("No such process found");
        return 1;
    }
    int actual = sig_raw % 32;

    /* First try: send to the whole process group led by pid */
    if (kill(-pid, actual) == -1) {
        if (errno == ESRCH) {
            /* Fallback: try just the single process */
            if (kill(pid, actual) == -1) {
                puts("No such process found");
                return 1;
            }
        } else {
            puts("No such process found");
            return 1;
        }
    }

    printf("Sent signal %d to process with pid %d\n", sig_raw, pid);
    return 0;
}
