#include "medomax_types.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

void medomax_arena_init(medomax_arena_t *a, void *mem, size_t size) {
    a->base = (uint8_t *)mem;
    a->size = size;
    a->offset = 0;
}

void *medomax_arena_alloc(medomax_arena_t *a, size_t size) {
    size_t aligned = (a->offset + 3u) & ~3u;
    if (aligned + size > a->size) return NULL;
    void *p = a->base + aligned;
    a->offset = aligned + size;
    return p;
}

char *medomax_arena_strdup(medomax_arena_t *a, const char *s, size_t len) {
    if (!s) return NULL;
    if (len == 0) len = strlen(s);
    char *p = (char *)medomax_arena_alloc(a, len + 1);
    if (!p) return NULL;
    memcpy(p, s, len);
    p[len] = '\0';
    return p;
}

medomax_value_t medomax_val_null(void) {
    medomax_value_t v = { .type = MEDOMAX_NULL };
    return v;
}

medomax_value_t medomax_val_int(int32_t i) {
    medomax_value_t v = { .type = MEDOMAX_INT };
    v.as.i = i;
    return v;
}

medomax_value_t medomax_val_float(float f) {
    medomax_value_t v = { .type = MEDOMAX_FLOAT };
    v.as.f = f;
    return v;
}

medomax_value_t medomax_val_bool(bool b) {
    medomax_value_t v = { .type = MEDOMAX_BOOL };
    v.as.b = b;
    return v;
}

medomax_value_t medomax_val_string(medomax_arena_t *a, const char *s, size_t len) {
    medomax_value_t v = { .type = MEDOMAX_STRING };
    v.as.s = medomax_arena_strdup(a, s, len);
    return v;
}

medomax_value_t medomax_val_object(medomax_arena_t *a, const char *kind) {
    medomax_object_t *obj = (medomax_object_t *)medomax_arena_alloc(a, sizeof(medomax_object_t));
    if (!obj) return medomax_val_null();
    obj->kind = kind ? medomax_arena_strdup(a, kind, 0) : NULL;
    obj->fields = NULL;
    medomax_value_t v = { .type = MEDOMAX_OBJECT };
    v.as.obj = obj;
    return v;
}

medomax_value_t medomax_val_function(medomax_func_t *fn) {
    medomax_value_t v = { .type = MEDOMAX_FUNCTION };
    v.as.fn = fn;
    return v;
}

bool medomax_val_truthy(medomax_value_t v) {
    switch (v.type) {
        case MEDOMAX_NULL: return false;
        case MEDOMAX_BOOL: return v.as.b;
        case MEDOMAX_INT: return v.as.i != 0;
        case MEDOMAX_FLOAT: return v.as.f != 0.0f;
        case MEDOMAX_STRING: return v.as.s && v.as.s[0] != '\0';
        default: return true;
    }
}

float medomax_val_as_number(medomax_value_t v) {
    if (v.type == MEDOMAX_INT) return (float)v.as.i;
    if (v.type == MEDOMAX_FLOAT) return v.as.f;
    return 0.0f;
}

int32_t medomax_val_as_int(medomax_value_t v) {
    if (v.type == MEDOMAX_INT) return v.as.i;
    if (v.type == MEDOMAX_FLOAT) return (int32_t)v.as.f;
    return 0;
}

bool medomax_val_equal(medomax_value_t a, medomax_value_t b) {
    if (a.type != b.type) return false;
    switch (a.type) {
        case MEDOMAX_NULL: return true;
        case MEDOMAX_BOOL: return a.as.b == b.as.b;
        case MEDOMAX_INT: return a.as.i == b.as.i;
        case MEDOMAX_FLOAT: return a.as.f == b.as.f;
        case MEDOMAX_STRING: return a.as.s && b.as.s && strcmp(a.as.s, b.as.s) == 0;
        default: return false;
    }
}

void medomax_val_to_string(medomax_value_t v, char *buf, size_t buf_len) {
    if (!buf || buf_len == 0) return;
    switch (v.type) {
        case MEDOMAX_NULL: snprintf(buf, buf_len, "None"); break;
        case MEDOMAX_BOOL: snprintf(buf, buf_len, "%s", v.as.b ? "True" : "False"); break;
        case MEDOMAX_INT: snprintf(buf, buf_len, "%ld", (long)v.as.i); break;
        case MEDOMAX_FLOAT: snprintf(buf, buf_len, "%g", (double)v.as.f); break;
        case MEDOMAX_STRING: snprintf(buf, buf_len, "%s", v.as.s ? v.as.s : ""); break;
        case MEDOMAX_OBJECT: snprintf(buf, buf_len, "<%s>", (v.as.obj && v.as.obj->kind) ? v.as.obj->kind : "object"); break;
        case MEDOMAX_FUNCTION: snprintf(buf, buf_len, "<function %s>", (v.as.fn && v.as.fn->name) ? v.as.fn->name : "?"); break;
        default: snprintf(buf, buf_len, "<?>"); break;
    }
}
