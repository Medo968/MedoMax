/**
 * Medo Max — Guarded On-Device Xtensa LX6 Mini-JIT Framework
 * =========================================================
 * Allocates executable IRAM buffers via MALLOC_CAP_EXEC | MALLOC_CAP_32BIT
 * and safely falls back to the computed-goto bytecode VM when disabled or
 * on non-Xtensa targets.
 */

#include "medomax_jit.h"
#include "esp_heap_caps.h"

bool medomax_jit_available(void) {
#if MEDOS_ENABLE_ONDEVICE_JIT && defined(__XTENSA__)
    return true;
#else
    return false;
#endif
}

void *medomax_jit_alloc_exec(size_t bytes) {
    if (bytes == 0 || bytes > MMX_JIT_BUF_MAX) return NULL;
    size_t aligned = (bytes + 3u) & ~3u;
    return heap_caps_malloc(aligned, MALLOC_CAP_EXEC | MALLOC_CAP_32BIT);
}

void medomax_jit_free_exec(void *ptr) {
    if (ptr) heap_caps_free(ptr);
}

bool medomax_jit_try_exec_add_const(int32_t x, int32_t k, int32_t *out_res) {
#if MEDOS_ENABLE_ONDEVICE_JIT && defined(__XTENSA__)
    /* Placeholder for verified Xtensa LX6 windowed-ABI (ENTRY/ADD.N/RETW.N) emission.
     * Keep returning false until validated on hardware via idf.py monitor. */
    (void)x; (void)k; (void)out_res;
    return false;
#else
    (void)x; (void)k; (void)out_res;
    return false;
#endif
}
