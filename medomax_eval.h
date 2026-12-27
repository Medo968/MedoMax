#pragma once
#include "medomax_types.h"
#include "medomax_parser.h"

/* ─── Environment structure ─── */
typedef struct medomax_env {
    struct medomax_env *parent;
    char *name;
    medomax_value_t value;
    struct medomax_env *next;
} medomax_env_t;

medomax_value_t medomax_eval(medomax_node_t *node, medomax_env_t **env, medomax_arena_t *arena);