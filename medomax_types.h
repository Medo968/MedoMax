#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    uint8_t *base;
    size_t size;
    size_t offset;
} medomax_arena_t;

void medomax_arena_init(medomax_arena_t *a, void *mem, size_t size);
void *medomax_arena_alloc(medomax_arena_t *a, size_t size);
char *medomax_arena_strdup(medomax_arena_t *a, const char *s, size_t len);

/* 1-byte enum + 4-byte payload = 8 bytes total (down from 16 bytes) */
typedef enum : uint8_t {
    MEDOMAX_NULL = 0,
    MEDOMAX_INT,
    MEDOMAX_FLOAT,
    MEDOMAX_BOOL,
    MEDOMAX_STRING,
    MEDOMAX_OBJECT,
    MEDOMAX_FUNCTION,
} medomax_type_t;

typedef struct medomax_object_field {
    char *name;
    struct medomax_value *value;
    struct medomax_object_field *next;
} medomax_object_field_t;

typedef struct medomax_object {
    char *kind;
    medomax_object_field_t *fields;
} medomax_object_t;

typedef struct medomax_func {
    char *name;
    struct medomax_node_list *params;
    struct medomax_node *body;
} medomax_func_t;

typedef struct medomax_value {
    medomax_type_t type;
    union {
        int32_t i;
        float f;
        bool b;
        char *s;
        medomax_object_t *obj;
        medomax_func_t *fn;
    } as;
} medomax_value_t;

medomax_value_t medomax_val_null(void);
medomax_value_t medomax_val_int(int32_t i);
medomax_value_t medomax_val_float(float f);
medomax_value_t medomax_val_bool(bool b);
medomax_value_t medomax_val_string(medomax_arena_t *a, const char *s, size_t len);
medomax_value_t medomax_val_object(medomax_arena_t *a, const char *kind);
medomax_value_t medomax_val_function(medomax_func_t *fn);

bool medomax_val_truthy(medomax_value_t v);
float medomax_val_as_number(medomax_value_t v);
int32_t medomax_val_as_int(medomax_value_t v);
bool medomax_val_equal(medomax_value_t a, medomax_value_t b);
void medomax_val_to_string(medomax_value_t v, char *buf, size_t buf_len);
