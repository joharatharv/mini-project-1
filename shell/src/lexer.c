/* shell/src/lexer.c — quote-aware lexer, Werror-clean */
#include "lexer.h"

#include <stdlib.h>   /* malloc, realloc, free */
#include <string.h>   /* memcpy, strlen */
#include <ctype.h>    /* isspace */

/* --- dynamic token array helpers --- */
static int toks_push(TokenArray *ta, Token t) {
    size_t newc = ta->count + 1;
    Token *ni = (Token *)realloc(ta->items, newc * sizeof(Token));
    if (!ni) return -1;
    ta->items = ni;
    ta->items[ta->count++] = t;
    return 0;
}

/* Collect a NAME token with simple quoting rules.
   - Unquoted NAME ends at whitespace or one of: | & ; < >
   - Inside '...' or "..." everything is literal untigcc -std=c99 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 \
  -Wall -Wextra -Werror -Wno-unused-parameter -fno-asm \
  -Ishell/include shell/src.c -o shell/shell.out

printf '%s\n' 'printf "aa\naa\nbb\n" | sort | uniq -c' | ./shell/shell.out
# expect:
#      2 aa
#      1 bb

printf '%s\n' 'printf "one\ntwo\nthree\n" | grep -E "o|ee" | wc -l' | ./shell/shell.out
# expect: 3
l the matching quote
     (quotes are NOT included in the token text).
   - Backslashes are not special here; external commands interpret them. */
static char *collect_name(const char *s, size_t *adv) {
    const char *p = s;
    int in_quote = 0;
    char qch = '\0';

    size_t cap = 32, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;

    while (*p) {
        unsigned char c = (unsigned char)*p;

        if (!in_quote) {
            if (isspace(c) || c=='|' || c=='&' || c==';' || c=='<' || c=='>') {
                break; /* token ends before this delimiter (do not consume it) */
            }
            if (c=='\'' || c=='"') {
                in_quote = 1;
                qch = (char)c;
                p++; /* skip opening quote */
                continue;
            }
            /* copy normal char */
            if (len + 1 >= cap) {
                cap *= 2;
                char *nb = (char *)realloc(buf, cap);
                if (!nb) { free(buf); return NULL; }
                buf = nb;
            }
            buf[len++] = (char)c;
            p++;
        } else {
            if (c == (unsigned char)qch) {
                in_quote = 0;
                qch = '\0';
                p++; /* skip closing quote */
                continue;
            }
            if (len + 1 >= cap) {
                cap *= 2;
                char *nb = (char *)realloc(buf, cap);
                if (!nb) { free(buf); return NULL; }
                buf = nb;
            }
            buf[len++] = (char)c;
            p++;
        }
    }

    char *out = (char *)realloc(buf, len + 1);
    if (!out) { free(buf); return NULL; }
    out[len] = '\0';
    *adv = (size_t)(p - s);
    return out;
}

int lex_line(const char *line, TokenArray *out) {
    if (!line || !out) return -1;
    out->items = NULL;
    out->count = 0;

    const char *p = line;

    while (*p) {
        /* skip whitespace */
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;

        char c = *p;

        /* Two-char operator: >> */
        if (c == '>') {
            if (*(p + 1) == '>') {
                Token t = (Token){ .type = TOK_GTGT, .text = NULL };
                if (toks_push(out, t) != 0) return -1;
                p += 2;
                continue;
            }
            Token t = (Token){ .type = TOK_GT, .text = NULL };
            if (toks_push(out, t) != 0) return -1;
            p++;
            continue;
        }

        /* One-char operators */
        if (c == '<') {
            Token t = (Token){ .type = TOK_LT, .text = NULL };
            if (toks_push(out, t) != 0) return -1;
            p++;
            continue;
        }
        if (c == '|') {
            Token t = (Token){ .type = TOK_PIPE, .text = NULL };
            if (toks_push(out, t) != 0) return -1;
            p++;
            continue;
        }
        if (c == '&') {
            Token t = (Token){ .type = TOK_AMP, .text = NULL };
            if (toks_push(out, t) != 0) return -1;
            p++;
            continue;
        }
        if (c == ';') {
            Token t = (Token){ .type = TOK_SEMI, .text = NULL };
            if (toks_push(out, t) != 0) return -1;
            p++;
            continue;
        }

        /* Otherwise: NAME (may include quoted segments) */
        size_t adv = 0;
        char *name = collect_name(p, &adv);
        if (!name) return -1;
        if (adv == 0) { free(name); return -1; }
        Token t = (Token){ .type = TOK_NAME, .text = name };
        if (toks_push(out, t) != 0) { free(name); return -1; }
        p += adv;
    }

    /* Append END token */
    Token endt = (Token){ .type = TOK_END, .text = NULL };
    if (toks_push(out, endt) != 0) return -1;

    return 0;
}

void free_tokens(TokenArray *ta) {
    if (!ta || !ta->items) return;
    for (size_t i = 0; i < ta->count; ++i) {
        if (ta->items[i].type == TOK_NAME) {
            free(ta->items[i].text);
            ta->items[i].text = NULL;
        }
    }
    free(ta->items);
    ta->items = NULL;
    ta->count = 0;
}
