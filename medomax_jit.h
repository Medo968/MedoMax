#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Medo Max — Optional On-Device Xtensa LX6 Mini-JIT Hook
 * ------------------------------------------------------
 * Disabled by default (MEDOS_ENABLE_ONDEVICE_JIT = 0) so the VM runs safely
 * on classic ESP32 without consuming extra IRAM or risking unverified opcode
 * panics. Flip to 1 in build flags once testing Xtensa encodings on hardware.
 */
#ifndef MEDOS_ENABLE_ONDEVICE_JIT
#define MEDOS_ENABLE_ONDEVICE_JIT 0
#endif

#define MMX_JIT_BUF_MAX 2048u

bool medomax_jit_available(void);
void *medomax_jit_alloc_exec(size_t bytes);
void  medomax_jit_free_exec(void *ptr);

/* Attempt to JIT-compile a pure int32 kernel; returns false to fall back to VM */
bool medomax_jit_try_exec_add_const(int32_t x, int32_t k, int32_t *out_res);

#ifdef __cplusplus
}
#endif
