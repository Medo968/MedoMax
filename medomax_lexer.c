#include "medomax_lexer.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    const char *src;
    size_t pos;
    size_t len;
    int line;
} lexer_state_t;

static char peek(lexer_state_t *ls, int off) {
    size_t p = ls->pos + off;
    return p < ls->len ? ls->src[p] : '\0';
}

static char advance(lexer_state_t *ls) {
    char c = ls->src[ls->pos++];
    if (c == '\n') ls->line++;
    return c;
}

static bool is_ident_start(char c) { return isalpha((unsigned char)c) || c == '_'; }
static bool is_ident_char(char c)  { return isalnum((unsigned char)c) || c == '_'; }
static bool is_digit(char c)       { return isdigit((unsigned char)c); }

typedef struct { const char *kw; medomax_tok_type_t type; } kw_entry_t;
static const kw_entry_t KEYWORDS[] = {
    {"def",       TOK_DEF},
    {"if",        TOK_IF},
    {"elif",      TOK_ELIF},
    {"else",      TOK_ELSE},
    {"for",       TOK_FOR},
    {"while",     TOK_WHILE},
    {"return",    TOK_RETURN},
    {"break",     TOK_BREAK},
    {"continue",  TOK_CONTINUE},
    {"import",    TOK_IMPORT},
    {"from",      TOK_FROM},
    {"in",        TOK_IN},
    {"range",     TOK_RANGE},
    {"True",      TOK_TRUE},
    {"False",     TOK_FALSE},
    {"None",      TOK_NONE},
    {"and",       TOK_AND},
    {"or",        TOK_OR},
    {"not",       TOK_NOT},
    {"is",        TOK_IS},
    {"print",     TOK_PRINT},
    {"len",       TOK_LEN},
    {"type",      TOK_TYPE},
    {"pass",      TOK_PASS},
    {NULL, TOK_EOF}
};

static medomax_tok_type_t keyword_lookup(const char *text, int len) {
    for (int i = 0; KEYWORDS[i].kw; i++) {
        if ((int)strlen(KEYWORDS[i].kw) == len && strncmp(KEYWORDS[i].kw, text, len) == 0) {
            return KEYWORDS[i].type;
        }
    }
    return TOK_IDENT;
}

#define MAX_TOKENS 320

bool medomax_lex(medomax_arena_t *arena, const char *src, medomax_token_stream_t *out,
                  char *err_buf, size_t err_buf_len) {
    lexer_state_t ls = { .src = src, .pos = 0, .len = strlen(src), .line = 1 };

    medomax_token_t *tokens = (medomax_token_t *)medomax_arena_alloc(arena, sizeof(medomax_token_t) * MAX_TOKENS);
    if (!tokens) {
        snprintf(err_buf, err_buf_len, "out of memory tokenizing script");
        return false;
    }
    int count = 0;

    #define EMIT(t) do { \
        if (count >= MAX_TOKENS) { snprintf(err_buf, err_buf_len, "script too large (token limit)"); return false; } \
        tokens[count].type = (t); tokens[count].line = ls.line; count++; \
    } while (0)

    while (ls.pos < ls.len) {
        char c = peek(&ls, 0);

        // Skip whitespace
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { advance(&ls); continue; }

        // Comments
        if (c == '#') {
            advance(&ls);
            while (ls.pos < ls.len && peek(&ls, 0) != '\n') advance(&ls);
            continue;
        }

        // Numbers
        if (is_digit(c)) {
            size_t start = ls.pos;
            bool is_float = false;
            while (is_digit(peek(&ls, 0))) advance(&ls);
            if (peek(&ls, 0) == '.' && is_digit(peek(&ls, 1))) {
                is_float = true;
                advance(&ls);
                while (is_digit(peek(&ls, 0))) advance(&ls);
            }
            int len = (int)(ls.pos - start);
            char *numtext = medomax_arena_strdup(arena, src + start, len);
            if (count >= MAX_TOKENS) { snprintf(err_buf, err_buf_len, "script too large"); return false; }
            tokens[count].line = ls.line;
            if (is_float) {
                tokens[count].type = TOK_FLOAT;
                tokens[count].float_val = atof(numtext);
            } else {
                tokens[count].type = TOK_INT;
                tokens[count].int_val = atoll(numtext);
            }
            tokens[count].text = numtext;
            tokens[count].len = len;
            count++;
            continue;
        }

        // Strings
        if (c == '"' || c == '\'') {
            char quote = c;
            advance(&ls);
            char buf[512];
            int bi = 0;
            while (ls.pos < ls.len && peek(&ls, 0) != quote) {
                char ch = advance(&ls);
                if (ch == '\\' && ls.pos < ls.len) {
                    char esc = advance(&ls);
                    switch (esc) {
                        case 'n': ch = '\n'; break;
                        case 't': ch = '\t'; break;
                        case '"': ch = '"'; break;
                        case '\'': ch = '\''; break;
                        case '\\': ch = '\\'; break;
                        default: ch = esc; break;
                    }
                }
                if (bi < (int)sizeof(buf) - 1) buf[bi++] = ch;
            }
            if (ls.pos >= ls.len) {
                snprintf(err_buf, err_buf_len, "line %d: unterminated string", ls.line);
                return false;
            }
            advance(&ls); // closing quote
            buf[bi] = '\0';
            if (count >= MAX_TOKENS) { snprintf(err_buf, err_buf_len, "script too large"); return false; }
            tokens[count].type = TOK_STRING;
            tokens[count].text = medomax_arena_strdup(arena, buf, bi);
            tokens[count].len  = bi;
            tokens[count].line = ls.line;
            count++;
            continue;
        }

        // Identifiers
        if (is_ident_start(c)) {
            size_t start = ls.pos;
            while (is_ident_char(peek(&ls, 0))) advance(&ls);
            int len = (int)(ls.pos - start);
            const char *text = src + start;
            medomax_tok_type_t kwtype = keyword_lookup(text, len);
            if (count >= MAX_TOKENS) { snprintf(err_buf, err_buf_len, "script too large"); return false; }
            tokens[count].type = kwtype;
            tokens[count].text = medomax_arena_strdup(arena, text, len);
            tokens[count].len  = len;
            tokens[count].line = ls.line;
            count++;
            continue;
        }

        // Operators
        switch (c) {
            case '{': advance(&ls); EMIT(TOK_LBRACE); continue;
            case '}': advance(&ls); EMIT(TOK_RBRACE); continue;
            case '(': advance(&ls); EMIT(TOK_LPAREN); continue;
            case ')': advance(&ls); EMIT(TOK_RPAREN); continue;
            case '[': advance(&ls); EMIT(TOK_LBRACKET); continue;
            case ']': advance(&ls); EMIT(TOK_RBRACKET); continue;
            case ',': advance(&ls); EMIT(TOK_COMMA); continue;
            case ';': advance(&ls); EMIT(TOK_SEMI); continue;
            case ':': advance(&ls); EMIT(TOK_COLON); continue;
            case '.': advance(&ls); EMIT(TOK_DOT); continue;
            case '+': advance(&ls); EMIT(TOK_PLUS); continue;
            case '-': advance(&ls); EMIT(TOK_MINUS); continue;
            case '*':
                advance(&ls);
                if (peek(&ls, 0) == '*') { advance(&ls); EMIT(TOK_POW); }
                else { EMIT(TOK_STAR); }
                continue;
            case '/':
                advance(&ls);
                if (peek(&ls, 0) == '/') { advance(&ls); }
                EMIT(TOK_SLASH);
                continue;
            case '%': advance(&ls); EMIT(TOK_MOD); continue;
            case '^': advance(&ls); EMIT(TOK_POW); continue;
            case '=':
                advance(&ls);
                if (peek(&ls, 0) == '=') { advance(&ls); EMIT(TOK_EQEQ); }
                else if (peek(&ls, 0) == '>') { advance(&ls); EMIT(TOK_ARROW); }
                else { EMIT(TOK_EQ); }
                continue;
            case '!':
                if (peek(&ls, 1) == '=') { advance(&ls); advance(&ls); EMIT(TOK_NEQ); continue; }
                break;
            case '<':
                advance(&ls);
                if (peek(&ls, 0) == '=') { advance(&ls); EMIT(TOK_LE); }
                else if (peek(&ls, 0) == '<') { advance(&ls); EMIT(TOK_LSHIFT); }
                else { EMIT(TOK_LT); }
                continue;
            case '>':
                advance(&ls);
                if (peek(&ls, 0) == '=') { advance(&ls); EMIT(TOK_GE); }
                else if (peek(&ls, 0) == '>') { advance(&ls); EMIT(TOK_RSHIFT); }
                else { EMIT(TOK_GT); }
                continue;
            case '&':
                advance(&ls);
                if (peek(&ls, 0) == '&') { advance(&ls); EMIT(TOK_ANDAND); }
                else { EMIT(TOK_AMPER); }
                continue;
            case '|':
                advance(&ls);
                if (peek(&ls, 0) == '|') { advance(&ls); EMIT(TOK_OROR); }
                else { EMIT(TOK_PIPE); }
                continue;
            default: break;
        }

        snprintf(err_buf, err_buf_len, "line %d: unexpected character '%c'", ls.line, c);
        return false;
    }

    if (count >= MAX_TOKENS) { snprintf(err_buf, err_buf_len, "script too large"); return false; }
    tokens[count].type = TOK_EOF;
    tokens[count].line = ls.line;
    count++;

    out->tokens = tokens;
    out->count  = count;
    return true;
    #undef EMIT
}