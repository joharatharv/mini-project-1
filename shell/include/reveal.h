/* shell/include/reveal.h */
#ifndef SHELL_REVEAL_H
#define SHELL_REVEAL_H

#include "shell.h"

/* B.2: reveal
   Syntax: reveal (-(a|l)*)* (~ | . | .. | - | name)?
   Behavior:
   - Lists directory entries ASCII-sorted.
   - Flags:
       -a : include hidden entries (names starting with '.')
       -l : one entry per line (otherwise space-separated on one line)
   - Path semantics match `hop` but do NOT change CWD:
       no arg -> current dir
       "~"    -> S->home_dir
       "."    -> current dir
       ".."   -> parent of current dir
       "-"    -> S->prev_cwd if set, else current dir
       name   -> relative or absolute path
   - If the directory does not exist or can't be opened, print "No such directory!".
   Returns 0 on success, non-zero on error.
*/
int cmd_reveal(int argc, char **argv, ShellState *S);

#endif /* SHELL_REVEAL_H */
