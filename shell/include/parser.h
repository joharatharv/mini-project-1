/* shell/include/parser.h */
#ifndef SHELL_PARSER_H
#define SHELL_PARSER_H

#include "lexer.h"

/* Validate tokens against the assignment CFG.
   Returns 1  -> syntax is valid (all tokens consumed up to TOK_END)
           0  -> syntax is invalid */
int parse_shell_cmd(const TokenArray *tokens);

#endif /* SHELL_PARSER_H */
