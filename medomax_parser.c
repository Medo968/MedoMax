#include "medomax_parser.h"
#include <string.h>
#include <stdio.h>

static medomax_token_t *cur(medomax_parser_t *p) {
    return &p->stream->tokens[p->pos];
}

static bool check(medomax_parser_t *p, medomax_tok_type_t t) {
    return cur(p)->type == t;
}

static medomax_token_t *advance_tok(medomax_parser_t *p) {
    medomax_token_t *t = cur(p);
    if (p->stream->tokens[p->pos].type != TOK_EOF) p->pos++;
    return t;
}

static void err(medomax_parser_t *p, const char *msg) {
    if (p->has_error) return;
    snprintf(p->err, sizeof(p->err), "line %d: %s", cur(p)->line, msg);
    p->has_error = true;
}

static bool expect(medomax_parser_t *p, medomax_tok_type_t t, const char *what) {
    if (check(p, t)) { advance_tok(p); return true; }
    err(p, what);
    return false;
}

static medomax_node_t *new_node(medomax_parser_t *p, medomax_node_kind_t kind) {
    medomax_node_t *n = (medomax_node_t *)medomax_arena_alloc(p->arena, sizeof(medomax_node_t));
    if (!n) { err(p, "OOM"); return NULL; }
    memset(n, 0, sizeof(*n)); /* arena memory isn't guaranteed zeroed — see medo_parser.c */
    n->kind = kind;
    n->line = cur(p)->line;
    return n;
}

static char *dup_tok_text(medomax_parser_t *p, medomax_token_t *t) {
    return medomax_arena_strdup(p->arena, t->text, t->len);
}

/* Forward decls */
static medomax_node_t *parse_expr(medomax_parser_t *p);
static medomax_node_t *parse_block(medomax_parser_t *p);
static medomax_node_t *parse_statement(medomax_parser_t *p);

static medomax_node_t *parse_primary(medomax_parser_t *p) {
    medomax_token_t *t = cur(p);
    switch (t->type) {
        case TOK_INT:
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_LITERAL_INT); n->int_val = t->int_val; advance_tok(p); return n; }
        case TOK_FLOAT:
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_LITERAL_FLOAT); n->float_val = t->float_val; advance_tok(p); return n; }
        case TOK_STRING:
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_LITERAL_STRING); n->str_val = dup_tok_text(p, t); advance_tok(p); return n; }
        case TOK_TRUE:
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_LITERAL_BOOL); n->bool_val = true; advance_tok(p); return n; }
        case TOK_FALSE:
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_LITERAL_BOOL); n->bool_val = false; advance_tok(p); return n; }
        case TOK_NONE:
            { advance_tok(p); return new_node(p, MEDOMAX_NODE_LITERAL_NULL); }
        case TOK_IDENT:
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_IDENT); n->name = dup_tok_text(p, t); advance_tok(p); return n; }
        case TOK_LPAREN:
            { advance_tok(p); medomax_node_t *inner = parse_expr(p); expect(p, TOK_RPAREN, "expected ')'"); return inner; }
        default:
            err(p, "expected expression");
            advance_tok(p);
            return new_node(p, MEDOMAX_NODE_LITERAL_NULL);
    }
}

static medomax_node_t *parse_postfix(medomax_parser_t *p) {
    medomax_node_t *n = parse_primary(p);
    for (;;) {
        if (check(p, TOK_LPAREN)) {
            medomax_node_t *call = new_node(p, MEDOMAX_NODE_CALL);
            call->a = n;
            advance_tok(p);
            medomax_node_list_t *tail = NULL;
            if (!check(p, TOK_RPAREN)) {
                for (;;) {
                    medomax_node_t *arg = parse_expr(p);
                    medomax_node_list_t *item = (medomax_node_list_t *)medomax_arena_alloc(p->arena, sizeof(medomax_node_list_t));
                    item->node = arg; item->next = NULL;
                    if (!call->list) call->list = item; else tail->next = item;
                    tail = item;
                    if (check(p, TOK_COMMA)) { advance_tok(p); continue; }
                    break;
                }
            }
            expect(p, TOK_RPAREN, "expected ')'");
            n = call;
        } else if (check(p, TOK_DOT)) {
            advance_tok(p);
            if (!check(p, TOK_IDENT)) { err(p, "expected field name"); break; }
            medomax_node_t *m = new_node(p, MEDOMAX_NODE_MEMBER);
            m->a = n; m->name = dup_tok_text(p, cur(p));
            advance_tok(p);
            n = m;
        } else if (check(p, TOK_LBRACKET)) {
            advance_tok(p);
            medomax_node_t *sub = new_node(p, MEDOMAX_NODE_SUBSCRIPT);
            sub->a = n; sub->b = parse_expr(p);
            expect(p, TOK_RBRACKET, "expected ']'");
            n = sub;
        } else break;
    }
    return n;
}

static medomax_node_t *parse_unary(medomax_parser_t *p) {
    if (check(p, TOK_MINUS)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_UNARY);
        n->op = MEDOMAX_OP_NEG;
        n->a = parse_unary(p);
        return n;
    }
    if (check(p, TOK_NOT)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_UNARY);
        n->op = MEDOMAX_OP_NOT;
        n->a = parse_unary(p);
        return n;
    }
    return parse_postfix(p);
}

static medomax_node_t *parse_pow(medomax_parser_t *p) {
    medomax_node_t *base = parse_unary(p);
    if (check(p, TOK_POW)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = MEDOMAX_OP_POW;
        n->a = base;
        n->b = parse_pow(p);
        return n;
    }
    return base;
}

static medomax_node_t *parse_mul(medomax_parser_t *p) {
    medomax_node_t *left = parse_pow(p);
    while (check(p, TOK_STAR) || check(p, TOK_SLASH) || check(p, TOK_MOD)) {
        medomax_op_t op;
        if (check(p, TOK_STAR)) { op = MEDOMAX_OP_MUL; advance_tok(p); }
        else if (check(p, TOK_SLASH)) { op = MEDOMAX_OP_DIV; advance_tok(p); }
        else { op = MEDOMAX_OP_MOD; advance_tok(p); }
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = op; n->a = left; n->b = parse_pow(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_add(medomax_parser_t *p) {
    medomax_node_t *left = parse_mul(p);
    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) {
        medomax_op_t op = check(p, TOK_PLUS) ? MEDOMAX_OP_ADD : MEDOMAX_OP_SUB;
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = op; n->a = left; n->b = parse_mul(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_shift(medomax_parser_t *p) {
    medomax_node_t *left = parse_add(p);
    while (check(p, TOK_LSHIFT) || check(p, TOK_RSHIFT)) {
        medomax_op_t op = check(p, TOK_LSHIFT) ? MEDOMAX_OP_LSHIFT : MEDOMAX_OP_RSHIFT;
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = op; n->a = left; n->b = parse_add(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_bitand(medomax_parser_t *p) {
    medomax_node_t *left = parse_shift(p);
    while (check(p, TOK_AMPER)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = MEDOMAX_OP_BITAND; n->a = left; n->b = parse_shift(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_bitor(medomax_parser_t *p) {
    medomax_node_t *left = parse_bitand(p);
    while (check(p, TOK_PIPE)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = MEDOMAX_OP_BITOR; n->a = left; n->b = parse_bitand(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_cmp(medomax_parser_t *p) {
    medomax_node_t *left = parse_bitor(p);
    while (check(p, TOK_LT) || check(p, TOK_GT) || check(p, TOK_LE) || check(p, TOK_GE)) {
        medomax_op_t op;
        if (check(p, TOK_LT)) { op = MEDOMAX_OP_LT; advance_tok(p); }
        else if (check(p, TOK_GT)) { op = MEDOMAX_OP_GT; advance_tok(p); }
        else if (check(p, TOK_LE)) { op = MEDOMAX_OP_LE; advance_tok(p); }
        else { op = MEDOMAX_OP_GE; advance_tok(p); }
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = op; n->a = left; n->b = parse_bitor(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_eq(medomax_parser_t *p) {
    medomax_node_t *left = parse_cmp(p);
    while (check(p, TOK_EQEQ) || check(p, TOK_NEQ) || check(p, TOK_IS)) {
        medomax_op_t op;
        if (check(p, TOK_EQEQ)) { op = MEDOMAX_OP_EQ; advance_tok(p); }
        else if (check(p, TOK_NEQ)) { op = MEDOMAX_OP_NE; advance_tok(p); }
        else { op = MEDOMAX_OP_IS; advance_tok(p); }
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = op; n->a = left; n->b = parse_cmp(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_and(medomax_parser_t *p) {
    medomax_node_t *left = parse_eq(p);
    while (check(p, TOK_AND) || check(p, TOK_ANDAND)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = MEDOMAX_OP_AND;
        n->a = left;
        n->b = parse_eq(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_or(medomax_parser_t *p) {
    medomax_node_t *left = parse_and(p);
    while (check(p, TOK_OR) || check(p, TOK_OROR)) {
        advance_tok(p);
        medomax_node_t *n = new_node(p, MEDOMAX_NODE_BINARY);
        n->op = MEDOMAX_OP_OR;
        n->a = left;
        n->b = parse_and(p);
        left = n;
    }
    return left;
}

static medomax_node_t *parse_expr(medomax_parser_t *p) {
    return parse_or(p);
}

static medomax_node_t *parse_block(medomax_parser_t *p) {
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_BLOCK);
    if (!expect(p, TOK_LBRACE, "expected '{'")) return n;
    medomax_node_list_t *tail = NULL;
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF) && !p->has_error) {
        medomax_node_t *stmt = parse_statement(p);
        medomax_node_list_t *item = (medomax_node_list_t *)medomax_arena_alloc(p->arena, sizeof(medomax_node_list_t));
        item->node = stmt; item->next = NULL;
        if (!n->list) n->list = item; else tail->next = item;
        tail = item;
    }
    expect(p, TOK_RBRACE, "expected '}'");
    return n;
}

static medomax_node_t *parse_func_def(medomax_parser_t *p) {
    advance_tok(p); // def
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_FUNC_DEF);
    if (!check(p, TOK_IDENT)) { err(p, "expected function name"); return n; }
    n->name = dup_tok_text(p, cur(p));
    advance_tok(p);
    expect(p, TOK_LPAREN, "expected '('");
    medomax_node_list_t *tail = NULL;
    if (!check(p, TOK_RPAREN)) {
        for (;;) {
            if (!check(p, TOK_IDENT)) { err(p, "expected parameter name"); break; }
            medomax_node_t *param = new_node(p, MEDOMAX_NODE_IDENT);
            param->name = dup_tok_text(p, cur(p));
            advance_tok(p);
            medomax_node_list_t *item = (medomax_node_list_t *)medomax_arena_alloc(p->arena, sizeof(medomax_node_list_t));
            item->node = param; item->next = NULL;
            if (!n->list) n->list = item; else tail->next = item;
            tail = item;
            if (check(p, TOK_COMMA)) { advance_tok(p); continue; }
            break;
        }
    }
    expect(p, TOK_RPAREN, "expected ')'");
    expect(p, TOK_COLON, "expected ':'");
    n->a = parse_block(p);
    return n;
}

/* Parses "<cond> : <block>" plus whatever elif/else tail follows, and
 * returns an IF node. Used for both the top-level 'if' and each 'elif'
 * in a chain (an 'elif' is just an 'if' that replaces the enclosing
 * else-branch, so we recurse into this same function for it). This is
 * what makes eval_node's "if (cond) b; else if (node->c) eval(node->c);"
 * work for arbitrarily long elif chains: node->c is either a nested
 * MEDOMAX_NODE_IF (elif) or a plain MEDOMAX_NODE_BLOCK (else) — never
 * both, and never a bare condition expression like before.
 */
static medomax_node_t *parse_if_tail(medomax_parser_t *p) {
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_IF);
    n->a = parse_expr(p);
    expect(p, TOK_COLON, "expected ':'");
    n->b = parse_block(p);
    if (check(p, TOK_ELIF)) {
        advance_tok(p);
        n->c = parse_if_tail(p); /* nested if — recurses for chained elifs */
    } else if (check(p, TOK_ELSE)) {
        advance_tok(p);
        expect(p, TOK_COLON, "expected ':'");
        n->c = parse_block(p);
    }
    return n;
}

static medomax_node_t *parse_if(medomax_parser_t *p) {
    advance_tok(p); // if
    return parse_if_tail(p);
}

static medomax_node_t *parse_for(medomax_parser_t *p) {
    advance_tok(p); // for
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_FOR);
    if (!check(p, TOK_IDENT)) { err(p, "expected loop variable"); return n; }
    n->name = dup_tok_text(p, cur(p));
    advance_tok(p);
    expect(p, TOK_IN, "expected 'in'");
    n->a = parse_expr(p); // iterable
    expect(p, TOK_COLON, "expected ':'");
    n->b = parse_block(p);
    return n;
}

static medomax_node_t *parse_while(medomax_parser_t *p) {
    advance_tok(p); // while
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_WHILE);
    n->a = parse_expr(p);
    expect(p, TOK_COLON, "expected ':'");
    n->b = parse_block(p);
    return n;
}

static medomax_node_t *parse_import(medomax_parser_t *p) {
    advance_tok(p); // import
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_IMPORT);
    if (!check(p, TOK_IDENT)) { err(p, "expected module name"); return n; }
    n->name = dup_tok_text(p, cur(p));
    advance_tok(p);
    return n;
}

static medomax_node_t *parse_return(medomax_parser_t *p) {
    advance_tok(p); // return
    medomax_node_t *n = new_node(p, MEDOMAX_NODE_RETURN);
    if (!check(p, TOK_EOF) && !check(p, TOK_RBRACE) && !check(p, TOK_SEMI)) {
        n->a = parse_expr(p);
    }
    return n;
}

static medomax_node_t *parse_statement(medomax_parser_t *p) {
    if (p->has_error) return new_node(p, MEDOMAX_NODE_PASS);

    switch (cur(p)->type) {
        case TOK_DEF: return parse_func_def(p);
        case TOK_IF: return parse_if(p);
        case TOK_FOR: return parse_for(p);
        case TOK_WHILE: return parse_while(p);
        case TOK_IMPORT: return parse_import(p);
        case TOK_RETURN: return parse_return(p);
        case TOK_BREAK:
            advance_tok(p);
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_BREAK); return n; }
        case TOK_CONTINUE:
            advance_tok(p);
            { medomax_node_t *n = new_node(p, MEDOMAX_NODE_CONTINUE); return n; }
        case TOK_PRINT: {
            advance_tok(p);
            medomax_node_t *n = new_node(p, MEDOMAX_NODE_PRINT);
            if (check(p, TOK_LPAREN)) {
                advance_tok(p);
                if (!check(p, TOK_RPAREN)) { n->a = parse_expr(p); }
                expect(p, TOK_RPAREN, "expected ')'");
            }
            return n;
        }
        case TOK_LBRACE: return parse_block(p);
        default: {
            medomax_node_t *expr = parse_expr(p);
            medomax_node_t *n = new_node(p, MEDOMAX_NODE_EXPR_STMT);
            n->a = expr;
            return n;
        }
    }
}

medomax_node_t *medomax_parse(medomax_arena_t *arena, medomax_token_stream_t *stream,
                               char *err_buf, size_t err_buf_len) {
    medomax_parser_t p = {0};
    p.stream = stream;
    p.pos = 0;
    p.arena = arena;

    medomax_node_t *prog = new_node(&p, MEDOMAX_NODE_PROGRAM);
    medomax_node_list_t *tail = NULL;
    while (!check(&p, TOK_EOF) && !p.has_error) {
        medomax_node_t *stmt = parse_statement(&p);
        medomax_node_list_t *item = (medomax_node_list_t *)medomax_arena_alloc(arena, sizeof(medomax_node_list_t));
        item->node = stmt; item->next = NULL;
        if (!prog->list) prog->list = item; else tail->next = item;
        tail = item;
    }

    if (p.has_error) {
        snprintf(err_buf, err_buf_len, "%s", p.err);
        return NULL;
    }
    return prog;
}