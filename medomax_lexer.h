#pragma once
#include "medomax_types.h"

typedef enum {
    TOK_EOF = 0,
    TOK_IDENT, TOK_INT, TOK_FLOAT, TOK_STRING,
    TOK_TRUE, TOK_FALSE, TOK_NONE,
    TOK_DEF, TOK_IF, TOK_ELIF, TOK_ELSE,
    TOK_FOR, TOK_WHILE, TOK_RETURN,
    TOK_BREAK, TOK_CONTINUE,
    TOK_IMPORT, TOK_FROM, TOK_IN, TOK_RANGE,
    TOK_PRINT, TOK_LEN, TOK_TYPE, TOK_PASS,
    TOK_AND, TOK_OR, TOK_NOT,
    TOK_IS,
    TOK_LBRACE, TOK_RBRACE, TOK_LPAREN, TOK_RPAREN,
    TOK_LBRACKET, TOK_RBRACKET,
    TOK_COMMA, TOK_SEMI, TOK_COLON, TOK_DOT,
    TOK_ARROW, TOK_EQ, TOK_EQEQ, TOK_NEQ,
    TOK_LT, TOK_GT, TOK_LE, TOK_GE,
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_MOD, TOK_POW,
    TOK_LSHIFT, TOK_RSHIFT, TOK_AMPER, TOK_PIPE, TOK_ANDAND, TOK_OROR,
    TOK_ERROR,
} medomax_tok_type_t;

typedef struct {
    medomax_tok_type_t type;
    const char *text;
    int len;
    int32_t int_val;
    float float_val;
    int line;
} medomax_token_t;

typedef struct {
    medomax_token_t *tokens;
    int count;
} medomax_token_stream_t;

bool medomax_lex(medomax_arena_t *arena, const char *src, medomax_token_stream_t *out,
                  char *err_buf, size_t err_buf_len);