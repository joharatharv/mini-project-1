/* shell/include/group.h */
#ifndef SHELL_GROUP_H
#define SHELL_GROUP_H

#include "lexer.h"  /* TokenArray, TokenType */

/* One command group span inside a full token stream.
   The group covers tokens in [start, end) (end is exclusive),
   and is immediately followed by separator `sep` which is one of:
     - TOK_SEMI  (a ';' after this group)
     - TOK_AMP   (an '&' after this group)
     - TOK_END   (no more groups)
*/
typedef struct {
    size_t start;   /* first token index of the group (inclusive) */
    size_t end;     /* first token index after the group (exclusive) */
    TokenType sep;  /* separator token right after the group, or TOK_END */
} CmdGroupSpan;

/* Iterate command-groups left→right.
   Usage:
       size_t cur = 0;
       CmdGroupSpan span;
       while (groupiter_next(tokens, &cur, &span)) {
           // process tokens[span.start .. span.end-1]
           // look at span.sep to know what followed (';' / '&' / END)
       }
   Returns 1 if a group was found and `cur` advanced, 0 if no more. */
int groupiter_next(const TokenArray *toks, size_t *cursor, CmdGroupSpan *out);

#endif /* SHELL_GROUP_H */
