/* shell/src/group.c */
#include "group.h"

int groupiter_next(const TokenArray *toks, size_t *cursor, CmdGroupSpan *out) {
    if (!toks || !cursor || !out) return 0;
    size_t i = *cursor;

    /* No more tokens or reached END? */
    if (i >= toks->count || toks->items[i].type == TOK_END) return 0;

    /* Start of this group */
    out->start = i;

    /* Scan until ';' or '&' or END (pipes/redirs are inside a group) */
    while (i < toks->count) {
        TokenType tt = toks->items[i].type;
        if (tt == TOK_SEMI || tt == TOK_AMP || tt == TOK_END) break;
        i++;
    }

    out->end = i;
    out->sep = (i < toks->count) ? toks->items[i].type : TOK_END;

    /* Advance cursor past the separator if present */
    if (out->sep == TOK_SEMI || out->sep == TOK_AMP) {
        *cursor = i + 1;
    } else {
        *cursor = i; /* already at END */
    }

    /* Guard against empty spans (shouldn't happen after valid parse) */
    if (out->start >= out->end) {
        /* Skip any stray separators and report no group */
        return 0;
    }
    return 1;
}
