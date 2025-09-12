#include "signals.h"
#include "jobs.h"

#include <signal.h>
#include <unistd.h>

static volatile sig_atomic_t fg_pgid = 0;  /* current foreground pgid */
static volatile sig_atomic_t sh_pgid = 0;  /* shell's pgid */

/* getters/setters */
void signals_set_foreground_pgid(pid_t pgid) { fg_pgid = pgid; }
pid_t signals_get_foreground_pgid(void)      { return fg_pgid; }

void signals_set_shell_pgid(pid_t pgid)      { sh_pgid = pgid; }
pid_t signals_get_shell_pgid(void)           { return sh_pgid; }

/* forward Ctrl-C/Z to current foreground pgid */
static void handle_sigint(int sig)  { (void)sig; if (fg_pgid > 0) kill(-fg_pgid, SIGINT); }
static void handle_sigtstp(int sig) { (void)sig; if (fg_pgid > 0) kill(-fg_pgid, SIGTSTP); }

void install_shell_signal_handlers(void) {
    struct sigaction sa;

    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = handle_sigtstp;
    sigaction(SIGTSTP, &sa, NULL);

    /* Shell must not be stopped by terminal job control */
    signal(SIGQUIT, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
}

void kill_all_children_and_fg(ShellState *S) {
    if (!S) return;
    for (int i = 0; i < S->jobs.cap; ++i) {
        if (S->jobs.items[i].active) {
            kill(S->jobs.items[i].pid, SIGKILL);
        }
    }
    if (fg_pgid > 0) {
        kill(-fg_pgid, SIGKILL);
    }
}
