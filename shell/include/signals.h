#ifndef SHELL_SIGNALS_H
#define SHELL_SIGNALS_H

#include "shell.h"
#include <sys/types.h> /* pid_t */

void install_shell_signal_handlers(void);

/* Foreground process group (active FG job/pipeline) */
void signals_set_foreground_pgid(pid_t pgid);
pid_t signals_get_foreground_pgid(void);

/* Shell's own process group (to restore tty control after FG job) */
void signals_set_shell_pgid(pid_t pgid);
pid_t signals_get_shell_pgid(void);

/* Kill all tracked children and any current foreground job (for Ctrl-D) */
void kill_all_children_and_fg(ShellState *S);

#endif /* SHELL_SIGNALS_H */
