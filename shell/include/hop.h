/* shell/include/hop.h */
#ifndef SHELL_HOP_H
#define SHELL_HOP_H

#include "shell.h"

/* B.1: hop
   Syntax: hop ((~ | . | .. | - | name)*)?
   Behavior:
   - With no args or "~": chdir to S->home_dir.
   - ".": no-op.
   - "..": chdir to parent (stay if no parent).
   - "-": chdir to S->prev_cwd if set; otherwise no-op.
   - "name": chdir to the given relative or absolute path.
   On failure to change to a directory, print "No such directory!".
   Returns 0 on success (even if some args are no-ops), nonzero if any chdir fails.
*/
int cmd_hop(int argc, char **argv, ShellState *S);

#endif /* SHELL_HOP_H */
