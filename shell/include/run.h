#ifndef SHELL_RUN_H
#define SHELL_RUN_H

#include "lexer.h"
#include "shell.h"
#include <sys/types.h> /* pid_t */

/* Execute the FIRST cmd_group in toks. Returns last-stage exit status. */
int run_cmdgroup(const TokenArray *toks, ShellState *S);

/* Same, but force all forked children into process group `pgid`. */
int run_cmdgroup_in_pgid(const TokenArray *toks, ShellState *S, pid_t pgid);

#endif /* SHELL_RUN_H */
