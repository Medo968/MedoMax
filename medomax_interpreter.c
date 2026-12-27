#include "medomax_interpreter.h"
#include "medomax_vm.h"
#include "kernel.h"
#include "medomax_lexer.h"
#include "medomax_parser.h"
#include "medomax_eval.h"
#include "medomax_types.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "MedOS/MedoMax";

#define MEDOMAX_ARENA_SIZE (16 * 1024)

static void write_out(char *out_buf, size_t out_len, const char *s) {
    if (!out_buf || out_len == 0 || !s) return;
    size_t cur = strlen(out_buf);
    if (cur >= out_len - 1) return;
    size_t rem = out_len - cur - 1;
    size_t len = strlen(s);
    if (len > rem) len = rem;
    memcpy(out_buf + cur, s, len);
    out_buf[cur + len] = '\0';
}

esp_err_t medomax_interpreter_init(void) {
    ESP_LOGI(TAG, "Medo Max ready (16KB arena + bytecode VM)");
    return ESP_OK;
}

esp_err_t medomax_interpreter_exec(const char *code, char *out_buf, size_t out_len) {
    if (out_buf && out_len > 0) out_buf[0] = '\0';

    uint8_t *arena_mem = (uint8_t *)medos_malloc(MEDOMAX_ARENA_SIZE, "medomax_arena");
    if (!arena_mem) {
        write_out(out_buf, out_len, "OOM allocating Medo Max arena\n");
        return ESP_ERR_NO_MEM;
    }

    medomax_arena_t arena;
    medomax_arena_init(&arena, arena_mem, MEDOMAX_ARENA_SIZE);

    medomax_token_stream_t tokens;
    char err[96];
    if (!medomax_lex(&arena, code, &tokens, err, sizeof(err))) {
        write_out(out_buf, out_len, "Lex error: ");
        write_out(out_buf, out_len, err);
        write_out(out_buf, out_len, "\n");
        medos_free(arena_mem);
        return ESP_FAIL;
    }

    medomax_node_t *ast = medomax_parse(&arena, &tokens, err, sizeof(err));
    if (!ast) {
        write_out(out_buf, out_len, "Parse error: ");
        write_out(out_buf, out_len, err);
        write_out(out_buf, out_len, "\n");
        medos_free(arena_mem);
        return ESP_FAIL;
    }

    medos_ring2_clear_stop();

    /* Fast path: single-pass bytecode compiler + stack VM */
    medomax_value_t result = medomax_val_null();
    if (!medomax_vm_exec(ast, &arena, &result)) {
        /* Fallback: tree-walking evaluator for user defs / objects */
        medomax_env_t *env = NULL;
        result = medomax_eval(ast, &env, &arena);
    }

    if (result.type != MEDOMAX_NULL) {
        char res_str[96];
        medomax_val_to_string(result, res_str, sizeof(res_str));
        write_out(out_buf, out_len, res_str);
        write_out(out_buf, out_len, "\n");
    }

    medos_free(arena_mem);
    return ESP_OK;
}

void medomax_interpreter_deinit(void) {
    ESP_LOGI(TAG, "Medo Max runtime deinitialized");
}
