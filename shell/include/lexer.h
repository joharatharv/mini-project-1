/* shell/include/lexer.h */
#ifndef SHELL_LEXER_H
#define SHELL_LEXER_H

#include <stdlib.h>   /* size_t */

/* Token types for our grammar */
typedef enum {
    TOK_NAME = 0,   /* any string not containing | & > < ; */
    TOK_PIPE,       /* | */
    TOK_AMP,        /* & */
    TOK_SEMI,       /* ; */
    TOK_LT,         /* < */
    TOK_GT,         /* > */
    TOK_GTGT,       /* >> */
    TOK_END,        /* end-of-input marker */
    TOK_INVALID     /* unrecognized token */
} TokenType;

/* One token. For TOK_NAME, 'text' holds a heap copy; for others, text == NULL */
typedef struct {
    TokenType type;
    char *text;     /* NULL unless type == TOK_NAME */
} Token;

/* A simple dynamic array of tokens */
typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenArray;

/* Lex a single input line into tokens.
   Returns 0 on success, -1 on allocation failure.
   On success, 'out->items' ends with a TOK_END marker. */
int lex_line(const char *line, TokenArray *out);

/* Free all memory held by the token array (including each TOK_NAME->text). */
void free_tokens(TokenArray *arr);

#endif /* SHELL_LEXER_H */
