#pragma once
#include "medomax_lexer.h"

typedef enum {
    MEDOMAX_NODE_PROGRAM,
    MEDOMAX_NODE_BLOCK,
    MEDOMAX_NODE_EXPR_STMT,
    MEDOMAX_NODE_FUNC_DEF,
    MEDOMAX_NODE_IF,
    MEDOMAX_NODE_FOR,
    MEDOMAX_NODE_WHILE,
    MEDOMAX_NODE_RETURN,
    MEDOMAX_NODE_BREAK,
    MEDOMAX_NODE_CONTINUE,
    MEDOMAX_NODE_IMPORT,
    MEDOMAX_NODE_PRINT,
    MEDOMAX_NODE_PASS,
    // expressions
    MEDOMAX_NODE_LITERAL_INT,
    MEDOMAX_NODE_LITERAL_FLOAT,
    MEDOMAX_NODE_LITERAL_STRING,
    MEDOMAX_NODE_LITERAL_BOOL,
    MEDOMAX_NODE_LITERAL_NULL,
    MEDOMAX_NODE_IDENT,
    MEDOMAX_NODE_MEMBER,
    MEDOMAX_NODE_SUBSCRIPT,
    MEDOMAX_NODE_CALL,
    MEDOMAX_NODE_BINARY,
    MEDOMAX_NODE_UNARY,
} medomax_node_kind_t;

typedef enum {
    MEDOMAX_OP_ADD, MEDOMAX_OP_SUB, MEDOMAX_OP_MUL, MEDOMAX_OP_DIV, MEDOMAX_OP_MOD, MEDOMAX_OP_POW,
    MEDOMAX_OP_EQ, MEDOMAX_OP_NE, MEDOMAX_OP_IS,
    MEDOMAX_OP_LT, MEDOMAX_OP_GT, MEDOMAX_OP_LE, MEDOMAX_OP_GE,
    MEDOMAX_OP_AND, MEDOMAX_OP_OR,
    MEDOMAX_OP_NEG, MEDOMAX_OP_NOT,
    MEDOMAX_OP_LSHIFT, MEDOMAX_OP_RSHIFT,
    MEDOMAX_OP_BITAND, MEDOMAX_OP_BITOR,
} medomax_op_t;

typedef struct medomax_node_list {
    struct medomax_node *node;
    struct medomax_node_list *next;
} medomax_node_list_t;

typedef struct medomax_node {
    medomax_node_kind_t kind;
    int line;
    int32_t int_val;
    float float_val;
    bool bool_val;
    char *str_val;
    char *name;
    struct medomax_node *a, *b, *c;
    medomax_node_list_t *list;
    medomax_op_t op;
    int param_count;
} medomax_node_t;

typedef struct {
    medomax_token_stream_t *stream;
    int pos;
    medomax_arena_t *arena;
    char err[128];
    bool has_error;
} medomax_parser_t;

medomax_node_t *medomax_parse(medomax_arena_t *arena, medomax_token_stream_t *stream,
                               char *err_buf, size_t err_buf_len);