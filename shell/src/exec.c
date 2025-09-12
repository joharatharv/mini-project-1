/* shell/src/exec.c */
#include "exec.h"

#include <unistd.h>   /* fork, execvp, _exit */
#include <sys/wait.h> /* waitpid, WIFEXITED, WEXITSTATUS */
#include <errno.h>    /* errno */

/* Run an external command in the foreground. */
int run_external(int argc, char **argv) {
    if (argc <= 0 || !argv || !argv[0]) {
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        /* fork failed */
        return -1;
    }

    if (pid == 0) {
        /* Child: replace image with the program. No extra prints on failure. */
        execvp(argv[0], argv);
        /* If execvp returns, it failed. Exit with a conventional code (127). */
        _exit(127);
    }

    /* Parent: wait for the child to finish. */
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        return -1;
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    /* Abnormal termination: map to -1 for now. */
    return -1;
}
