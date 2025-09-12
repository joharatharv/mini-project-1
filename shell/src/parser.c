/* shell/src/parser.c */
#include "parser.h"

#include <stddef.h>  /* size_t */

/* --- Token stream cursor --- */
static const TokenArray *G = NULL;
static size_t IDX = 0;

static const Token* cur(void) {
    return (IDX < G->count) ? &G->items[IDX] : NULL;
}

static TokenType cur_type(void) {
    const Token *t = cur();
    return t ? t->type : TOK_END;
}

static TokenType lookahead_type(size_t k) {
    size_t j = IDX + k;
    if (j < G->count) return G->items[j].type;
    return TOK_END;
}

static int accept(TokenType t) {
    if (cur_type() == t) { IDX++; return 1; }
    return 0;
}

static int expect(TokenType t) {
    if (!accept(t)) return 0;
    return 1;
}

/* Forward declarations */
static int parse_shell_cmd_impl(void);
static int parse_cmd_group(void);
static int parse_atomic(void);
static int parse_input(void);
static int parse_output(void);

/* atomic -> NAME ( NAME | input | output )* */
static int parse_atomic(void) {
    if (!expect(TOK_NAME)) return 0;

    for (;;) {
        TokenType tt = cur_type();
        if (tt == TOK_NAME) {
            IDX++; /* another arg */
            continue;
        } else if (tt == TOK_LT) {
            if (!parse_input()) return 0;
            continue;
        } else if (tt == TOK_GT || tt == TOK_GTGT) {
            if (!parse_output()) return 0;
            continue;
        }
        break;
    }
    return 1;
}

/* input -> < NAME */
static int parse_input(void) {
    if (!expect(TOK_LT)) return 0;
    if (!expect(TOK_NAME)) return 0;
    return 1;
}

/* output -> > NAME | >> NAME */
static int parse_output(void) {
    if (accept(TOK_GT)) {
        if (!expect(TOK_NAME)) return 0;
        return 1;
    }
    if (accept(TOK_GTGT)) {
        if (!expect(TOK_NAME)) return 0;
        return 1;
    }
    return 0;
}

/* cmd_group -> atomic ( | atomic )* */
static int parse_cmd_group(void) {
    if (!parse_atomic()) return 0;
    while (accept(TOK_PIPE)) {
        if (!parse_atomic()) return 0;
    }
    return 1;
}

/* shell_cmd -> cmd_group ((& | ;) cmd_group)* &? */
static int parse_shell_cmd_impl(void) {
    if (!parse_cmd_group()) return 0;

    /* Zero or more (& | ;) cmd_group
       BUT: if we see a trailing '&' (followed by END), do not consume it here.
       We'll accept it in the optional trailing-& step below. */
    for (;;) {
        TokenType tt = cur_type();
        if (tt == TOK_AMP || tt == TOK_SEMI) {
            /* Handle trailing '&' specially: & followed by END is allowed */
            if (tt == TOK_AMP && lookahead_type(1) == TOK_END) {
                break; /* leave it for the trailing & to consume */
            }
            /* Otherwise, must be followed by another cmd_group */
            IDX++; /* consume & or ; */
            if (!parse_cmd_group()) return 0;
            continue;
        }
        break;
    }

    /* Optional trailing & */
    if (accept(TOK_AMP)) {
        /* After a trailing &, only END is allowed */
        return (cur_type() == TOK_END);
    }

    return 1;
}

int parse_shell_cmd(const TokenArray *tokens) {
    if (!tokens || !tokens->items || tokens->count == 0) return 0;

    G = tokens;
    IDX = 0;

    if (cur_type() == TOK_END) return 0;

    if (!parse_shell_cmd_impl()) return 0;

    /* Must consume everything up to TOK_END */
    return cur_type() == TOK_END;
}
