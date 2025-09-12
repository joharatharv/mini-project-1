/* shell/include/fgbg.h */
#ifndef SHELL_FGBG_H
#define SHELL_FGBG_H

#include "shell.h"

/* E.4: fg [job_number]
   - Bring background/stopped job to foreground
   - If stopped, send SIGCONT and wait
   - If no job_number: use most recent job
   - If job_number invalid: print "No such job"
*/
int cmd_fg(int argc, char **argv, ShellState *S);

/* E.4: bg [job_number]
   - Resume a stopped background job with SIGCONT
   - If already running: "Job already running"
   - If no such job: "No such job"
   - Print "[job_number] command_name &" when resuming
*/
int cmd_bg(int argc, char **argv, ShellState *S);

#endif /* SHELL_FGBG_H */
