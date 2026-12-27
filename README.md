# Medo Max (`.mmx`)

**Medo Max** is a bytecode virtual machine scripting language built for high-efficiency execution on **ESP32 (MedOS v6)** and cross-platform desktop/mobile targets (**MedoLangs**). It compiles source to compact bytecode with an unboxed `int32_t` fast path, zero garbage collection, and an optional 2 KB JIT buffer.

## Quick Syntax & Key Rules

```mmx
def add_and_print(a, b): {
    if a > 0: {
        print(a + b)
    }
}

add_and_print(10, 5)
```

Keep these parser/VM constraints in mind:
- **No `=` assignment AST node** — bind values as `def` function parameters.
- **`import` is a reserved keyword** — load files with `import_file("path")`.
- **Numeric fast path** — VM `+` is optimized for numbers; pass strings directly to `print(x)`.
- **List aliases** — `list_*` and `slist_*` both route to handle-based stdlib lists in Medo Max.

## Standard Library & Cluster Builtins

- **Lists**: `list_new`/`slist_new`, `list_push`, `list_get`, `list_set`, `list_pop`, `list_len`, `list_join`, `list_clear`
- **Dictionaries**: `dict_new`, `dict_set`, `dict_get`, `dict_has`, `dict_del`, `dict_keys`, `dict_len`
- **Classes / Objects**: `class_new`, `obj_new`, `obj_set`, `obj_get`, `obj_has`, `obj_class`
- **JSON & URL**: `json_encode`, `json_decode`, `json_get`, `url_encode`
- **Errors**: `last_error`, `clear_error`, `throw_err`, `is_error`
- **MedoMesh (ESP32)**: `mesh_init` (`"sys_ruler"`, `"ruler"`, `"worker"`, `"peer"`), `mesh_mode`, `mesh_set`, `mesh_get`, `mesh_call`, `mesh_trigger`, `mesh_peers`, `mesh_node_id`, `mesh_ram_alloc`, `mesh_ram_write`, `mesh_ram_read`, `mesh_ram_free`, `mesh_job`, `mesh_best_worker`

## VM Limits (ESP32 Defaults)
| Constant | Value |
| :--- | :--- |
| `MMX_MAX_CODE` | 320 instructions |
| `MMX_MAX_CONSTS` | 64 |
| `MMX_MAX_VARS` | 32 |
| `MMX_MAX_FUNCS` | 16 |
| `MMX_MAX_FRAMES` | 8 |
| `MMX_STACK_SIZE` | 32 |
| `MMX_JIT_BUF_MAX` | 2048 bytes |

## Running & Building

```bash
medomax                              # Start interactive VM REPL
medomax script.mmx                   # Execute a .mmx script
medomax --build script.mmx -o out    # Compile standalone native binary
```

Build from the `MedoLangs` root with `build.bat` / `build_release.bat` (Windows x64 & ARM64), `packaging/linux/build_deb.sh` (Linux `.deb`), or `packaging/android/build_android.sh` (Android/Termux). Inside **MedOS v6**, this engine lives under `components/ring2_medomax/`.

## Docs
- [`../LEARN_MEDO.md`](../LEARN_MEDO.md) — Human tutorial
- [`../MEDO_AI_SPEC.md`](../MEDO_AI_SPEC.md) — Spec for AI models
- [`../RELEASE_README.md`](../RELEASE_README.md) — Cross-platform install & uninstall
