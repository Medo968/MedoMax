#include "medomax_eval.h"
#include "kernel.h"
#include <string.h>
#include <stdio.h>

static medomax_value_t eval_node(medomax_node_t *node, medomax_env_t **env, medomax_arena_t *arena);
static medomax_value_t eval_block(medomax_node_t *node, medomax_env_t **env, medomax_arena_t *arena);

typedef enum { MEDOMAX_SIG_NONE, MEDOMAX_SIG_RETURN, MEDOMAX_SIG_BREAK, MEDOMAX_SIG_CONTINUE } medomax_signal_t;
static medomax_signal_t s_signal = MEDOMAX_SIG_NONE;

/* 4-entry inline variable lookup cache for O(1) hot-loop access */
#define MMX_ENV_CACHE_SZ 4
typedef struct {
    medomax_env_t *scope;
    const char    *name;
    medomax_env_t *entry;
} mmx_env_cache_t;

static mmx_env_cache_t s_cache[MMX_ENV_CACHE_SZ];
static uint8_t s_cache_next = 0;

static void env_cache_clear(void) {
    memset(s_cache, 0, sizeof(s_cache));
    s_cache_next = 0;
}

static inline medomax_env_t *env_find(medomax_env_t *env, const char *name) {
    if (!env || !name) return NULL;
    char c0 = name[0];
    for (int i = 0; i < MMX_ENV_CACHE_SZ; i++) {
        if (s_cache[i].scope == env && s_cache[i].name &&
            s_cache[i].name[0] == c0 && strcmp(s_cache[i].name, name) == 0) {
            return s_cache[i].entry;
        }
    }
    medomax_env_t *orig = env;
    while (env) {
        for (medomax_env_t *cur = env; cur; cur = cur->next) {
            if (cur->name && cur->name[0] == c0 && strcmp(cur->name, name) == 0) {
                s_cache[s_cache_next].scope = orig;
                s_cache[s_cache_next].name  = cur->name;
                s_cache[s_cache_next].entry = cur;
                s_cache_next = (uint8_t)((s_cache_next + 1) & (MMX_ENV_CACHE_SZ - 1));
                return cur;
            }
        }
        env = env->parent;
    }
    return NULL;
}

static void env_set(medomax_env_t **env, const char *name, medomax_value_t val, medomax_arena_t *arena) {
    if (!name) return;
    medomax_env_t *existing = env_find(*env, name);
    if (existing) { existing->value = val; return; }
    medomax_env_t *new_e = (medomax_env_t *)medomax_arena_alloc(arena, sizeof(medomax_env_t));
    if (!new_e) return;
    new_e->name = medomax_arena_strdup(arena, name, strlen(name));
    new_e->value = val;
    new_e->next = *env;
    new_e->parent = (*env) ? (*env)->parent : NULL;
    *env = new_e;
}

static inline medomax_value_t *env_get(medomax_env_t *env, const char *name) {
    medomax_env_t *found = env_find(env, name);
    return found ? &found->value : NULL;
}

static medomax_value_t eval_node(medomax_node_t *node, medomax_env_t **env, medomax_arena_t *arena) {
    if (!node || medos_ring2_should_stop()) return medomax_val_null();

    switch (node->kind) {
        case MEDOMAX_NODE_PROGRAM:
        case MEDOMAX_NODE_BLOCK:
            return eval_block(node, env, arena);

        case MEDOMAX_NODE_PASS:
        case MEDOMAX_NODE_IMPORT:
            return medomax_val_null();

        case MEDOMAX_NODE_EXPR_STMT:
            return eval_node(node->a, env, arena);

        case MEDOMAX_NODE_LITERAL_INT:    return medomax_val_int(node->int_val);
        case MEDOMAX_NODE_LITERAL_FLOAT:  return medomax_val_float(node->float_val);
        case MEDOMAX_NODE_LITERAL_STRING: return medomax_val_string(arena, node->str_val, node->str_val ? strlen(node->str_val) : 0);
        case MEDOMAX_NODE_LITERAL_BOOL:   return medomax_val_bool(node->bool_val);
        case MEDOMAX_NODE_LITERAL_NULL:   return medomax_val_null();

        case MEDOMAX_NODE_IDENT: {
            medomax_value_t *v = env_get(*env, node->name);
            return v ? *v : medomax_val_null();
        }

        case MEDOMAX_NODE_MEMBER: {
            medomax_value_t obj = eval_node(node->a, env, arena);
            if (obj.type == MEDOMAX_OBJECT && obj.as.obj) {
                medomax_object_field_t *f = obj.as.obj->fields;
                while (f) {
                    if (f->name && strcmp(f->name, node->name) == 0) return *f->value;
                    f = f->next;
                }
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_SUBSCRIPT: {
            medomax_value_t obj = eval_node(node->a, env, arena);
            medomax_value_t idx = eval_node(node->b, env, arena);
            if (obj.type == MEDOMAX_OBJECT && obj.as.obj) {
                char key[24];
                snprintf(key, sizeof(key), "%ld", (long)medomax_val_as_int(idx));
                medomax_object_field_t *f = obj.as.obj->fields;
                while (f) {
                    if (f->name && strcmp(f->name, key) == 0) return *f->value;
                    f = f->next;
                }
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_CALL: {
            medomax_value_t callee = eval_node(node->a, env, arena);
            if (callee.type == MEDOMAX_FUNCTION && callee.as.fn) {
                medomax_env_t *call_env = NULL;
                medomax_node_list_t *arg_list = node->list;
                medomax_node_list_t *param_list = callee.as.fn->params;
                int i = 0;
                while (arg_list) {
                    medomax_value_t arg = eval_node(arg_list->node, env, arena);
                    /* Bind to real parameter name when available */
                    if (param_list && param_list->node && param_list->node->name) {
                        env_set(&call_env, param_list->node->name, arg, arena);
                    } else {
                        char param[16];
                        snprintf(param, sizeof(param), "arg%d", i);
                        env_set(&call_env, param, arg, arena);
                    }
                    arg_list = arg_list->next;
                    if (param_list) param_list = param_list->next;
                    i++;
                }
                if (!call_env) {
                    call_env = (medomax_env_t *)medomax_arena_alloc(arena, sizeof(medomax_env_t));
                    if (!call_env) return medomax_val_null();
                    call_env->name = NULL;
                    call_env->next = NULL;
                }
                call_env->parent = *env;
                medomax_value_t ret = eval_node(callee.as.fn->body, &call_env, arena);
                s_signal = MEDOMAX_SIG_NONE;
                return ret;
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_BINARY: {
            medomax_value_t left = eval_node(node->a, env, arena);
            if (node->op == MEDOMAX_OP_AND) {
                return medomax_val_truthy(left) ? medomax_val_bool(medomax_val_truthy(eval_node(node->b, env, arena))) : medomax_val_bool(false);
            }
            if (node->op == MEDOMAX_OP_OR) {
                return medomax_val_truthy(left) ? medomax_val_bool(true) : medomax_val_bool(medomax_val_truthy(eval_node(node->b, env, arena)));
            }
            medomax_value_t right = eval_node(node->b, env, arena);
            if (left.type == MEDOMAX_INT && right.type == MEDOMAX_INT) {
                int32_t a = left.as.i, b = right.as.i;
                switch (node->op) {
                    case MEDOMAX_OP_ADD:    return medomax_val_int(a + b);
                    case MEDOMAX_OP_SUB:    return medomax_val_int(a - b);
                    case MEDOMAX_OP_MUL:    return medomax_val_int(a * b);
                    case MEDOMAX_OP_DIV:    return medomax_val_int(b == 0 ? 0 : a / b);
                    case MEDOMAX_OP_MOD:    return medomax_val_int(b == 0 ? 0 : a % b);
                    case MEDOMAX_OP_POW:    { int32_t r = 1; while (b-- > 0) r *= a; return medomax_val_int(r); }
                    case MEDOMAX_OP_BITAND: return medomax_val_int(a & b);
                    case MEDOMAX_OP_BITOR:  return medomax_val_int(a | b);
                    case MEDOMAX_OP_LSHIFT: return medomax_val_int(a << b);
                    case MEDOMAX_OP_RSHIFT: return medomax_val_int(a >> b);
                    case MEDOMAX_OP_EQ:
                    case MEDOMAX_OP_IS:     return medomax_val_bool(a == b);
                    case MEDOMAX_OP_NE:     return medomax_val_bool(a != b);
                    case MEDOMAX_OP_LT:     return medomax_val_bool(a < b);
                    case MEDOMAX_OP_GT:     return medomax_val_bool(a > b);
                    case MEDOMAX_OP_LE:     return medomax_val_bool(a <= b);
                    case MEDOMAX_OP_GE:     return medomax_val_bool(a >= b);
                    default: break;
                }
            }
            float fa = medomax_val_as_number(left), fb = medomax_val_as_number(right);
            switch (node->op) {
                case MEDOMAX_OP_ADD: return medomax_val_float(fa + fb);
                case MEDOMAX_OP_SUB: return medomax_val_float(fa - fb);
                case MEDOMAX_OP_MUL: return medomax_val_float(fa * fb);
                case MEDOMAX_OP_DIV: return medomax_val_float(fb == 0.0f ? 0.0f : fa / fb);
                case MEDOMAX_OP_EQ:
                case MEDOMAX_OP_IS:  return medomax_val_bool(medomax_val_equal(left, right));
                case MEDOMAX_OP_NE:  return medomax_val_bool(!medomax_val_equal(left, right));
                case MEDOMAX_OP_LT:  return medomax_val_bool(fa < fb);
                case MEDOMAX_OP_GT:  return medomax_val_bool(fa > fb);
                case MEDOMAX_OP_LE:  return medomax_val_bool(fa <= fb);
                case MEDOMAX_OP_GE:  return medomax_val_bool(fa >= fb);
                default: return medomax_val_null();
            }
        }

        case MEDOMAX_NODE_UNARY: {
            medomax_value_t v = eval_node(node->a, env, arena);
            if (node->op == MEDOMAX_OP_NEG) {
                if (v.type == MEDOMAX_INT) return medomax_val_int(-v.as.i);
                if (v.type == MEDOMAX_FLOAT) return medomax_val_float(-v.as.f);
            }
            if (node->op == MEDOMAX_OP_NOT) {
                return medomax_val_bool(!medomax_val_truthy(v));
            }
            return v;
        }

        case MEDOMAX_NODE_PRINT: {
            if (node->a) {
                medomax_value_t v = eval_node(node->a, env, arena);
                char buf[160];
                medomax_val_to_string(v, buf, sizeof(buf));
                syscall_args_t sc = { .id = SYSCALL_LOG, .data_in = buf };
                medos_syscall(&sc);
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_FUNC_DEF: {
            medomax_func_t *fn = (medomax_func_t *)medomax_arena_alloc(arena, sizeof(medomax_func_t));
            if (!fn) return medomax_val_null();
            fn->name = node->name;
            fn->params = node->list;
            fn->body = node->a;
            medomax_value_t v = medomax_val_function(fn);
            env_set(env, node->name, v, arena);
            return v;
        }

        case MEDOMAX_NODE_IF: {
            if (medomax_val_truthy(eval_node(node->a, env, arena))) {
                return eval_node(node->b, env, arena);
            } else if (node->c) {
                return eval_node(node->c, env, arena);
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_FOR: {
            medomax_value_t iterable = eval_node(node->a, env, arena);
            if (iterable.type == MEDOMAX_OBJECT && iterable.as.obj) {
                medomax_object_field_t *f = iterable.as.obj->fields;
                while (f && !medos_ring2_should_stop()) {
                    env_set(env, node->name, *f->value, arena);
                    eval_node(node->b, env, arena);
                    if (s_signal == MEDOMAX_SIG_CONTINUE) { s_signal = MEDOMAX_SIG_NONE; f = f->next; continue; }
                    if (s_signal == MEDOMAX_SIG_BREAK) { s_signal = MEDOMAX_SIG_NONE; break; }
                    if (s_signal == MEDOMAX_SIG_RETURN) break;
                    f = f->next;
                }
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_WHILE: {
            while (!medos_ring2_should_stop()) {
                if (!medomax_val_truthy(eval_node(node->a, env, arena))) break;
                eval_node(node->b, env, arena);
                if (s_signal == MEDOMAX_SIG_CONTINUE) { s_signal = MEDOMAX_SIG_NONE; continue; }
                if (s_signal == MEDOMAX_SIG_BREAK) { s_signal = MEDOMAX_SIG_NONE; break; }
                if (s_signal == MEDOMAX_SIG_RETURN) break;
            }
            return medomax_val_null();
        }

        case MEDOMAX_NODE_RETURN: {
            medomax_value_t v = node->a ? eval_node(node->a, env, arena) : medomax_val_null();
            s_signal = MEDOMAX_SIG_RETURN;
            return v;
        }
        case MEDOMAX_NODE_BREAK:
            s_signal = MEDOMAX_SIG_BREAK;
            return medomax_val_null();
        case MEDOMAX_NODE_CONTINUE:
            s_signal = MEDOMAX_SIG_CONTINUE;
            return medomax_val_null();

        default:
            return medomax_val_null();
    }
}

static medomax_value_t eval_block(medomax_node_t *node, medomax_env_t **env, medomax_arena_t *arena) {
    medomax_node_list_t *list = node->list;
    medomax_value_t last = medomax_val_null();
    while (list && !medos_ring2_should_stop()) {
        last = eval_node(list->node, env, arena);
        if (s_signal != MEDOMAX_SIG_NONE) return last;
        list = list->next;
    }
    return last;
}

medomax_value_t medomax_eval(medomax_node_t *node, medomax_env_t **env, medomax_arena_t *arena) {
    s_signal = MEDOMAX_SIG_NONE;
    env_cache_clear();
    return eval_node(node, env, arena);
}
