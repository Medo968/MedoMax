#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "medomax_parser.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Emit standalone native C code from a Medo Max AST.
 * Returns true if the AST was fully transpiled to native C (100% C speed),
 * or false if it uses dynamic features needing the embedded VM fallback.
 */
bool medomax_codegen_emit_c(medomax_node_t *root, const char *out_c_path);

#ifdef __cplusplus
}
#endif
