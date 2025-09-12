/* shell/src/builtins.c — register fg/bg */
#include "builtins.h"
#include "hop.h"
#include "reveal.h"
#include "logcmd.h"
#include "activities.h"
#include "ping.h"
#include "fgbg.h"

#include <string.h>  /* strcmp */

int try_run_builtin(int argc, char **argv, ShellState *S) {
    if (argc <= 0 || !argv || !argv[0]) return 0;

    if (strcmp(argv[0], "hop") == 0) {
        cmd_hop(argc, argv, S);
        return 1;
    }
    if (strcmp(argv[0], "reveal") == 0) {
        cmd_reveal(argc, argv, S);
        return 1;
    }
    if (strcmp(argv[0], "log") == 0) {
        cmd_log(argc, argv, S);
        return 1;
    }
    if (strcmp(argv[0], "activities") == 0) {
        cmd_activities(argc, argv, S);
        return 1;
    }
    if (strcmp(argv[0], "ping") == 0) {
        cmd_ping(argc, argv, S);
        return 1;
    }
    if (strcmp(argv[0], "fg") == 0) {
        cmd_fg(argc, argv, S);
        return 1;
    }
    if (strcmp(argv[0], "bg") == 0) {
        cmd_bg(argc, argv, S);
        return 1;
    }

    return 0; /* not a builtin */
}
