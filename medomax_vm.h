#pragma once
#include "medomax_parser.h"
#include "medomax_types.h"
#include <stdbool.h>

/**
 * Compile a Medo Max AST into compact 4-byte bytecode instructions with
 * constant folding and indexed variable slots (zero strcmp at runtime),
 * then execute on a fast stack VM.
 *
 * Returns true if compiled and executed on the bytecode VM.
 * Returns false if the AST contains constructs requiring the tree-walk
 * fallback (e.g. user-defined functions or object subscripts).
 */
bool medomax_vm_exec(medomax_node_t *root, medomax_arena_t *arena,
                     medomax_value_t *out_result);
