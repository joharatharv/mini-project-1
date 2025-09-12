/* shell/include/exec.h */
#ifndef SHELL_EXEC_H
#define SHELL_EXEC_H

/* Run an external command in the foreground.
   - argv[0] is the program name; argv must be NULL-terminated (argv[argc] == NULL).
   - Returns:
       >=0 : child's exit status (as returned by waitpid, WEXITSTATUS on normal exit)
       -1  : failed to fork/exec or wait.
   - Prints no messages on failure (keeps shell output predictable).
*/
int run_external(int argc, char **argv);

#endif /* SHELL_EXEC_H */
