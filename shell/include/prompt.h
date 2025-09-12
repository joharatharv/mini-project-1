/* shell/include/prompt.h */
#ifndef SHELL_PROMPT_H
#define SHELL_PROMPT_H

#include <stdlib.h>  /* size_t */

/* Build the prompt string: "<Username@SystemName:current_path>"
   - 'home_dir' is the absolute path captured at shell startup.
   - Writes a NUL-terminated string into 'out' (capacity = out_size).
   - Returns 0 on success, -1 on failure. */
int build_prompt(const char *home_dir, char *out, size_t out_size);

#endif /* SHELL_PROMPT_H */
