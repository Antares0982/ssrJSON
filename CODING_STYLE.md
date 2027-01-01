# ssrJSON C Coding Style Guide

Evergreen conventions for C code under `src/`. Keep this file rule-based; refer
to the codebase itself for specific symbols and layout.

## 1. General

- **Compiler & Standard:** C17 with Clang extensions (`clang` / `clang-cl`). Do
  not add GCC-only or non-Clang MSVC shims.
- **Pure ASCII:** All owned files under `src/`, `cmake/`, and `CMakeLists.txt`
  must be pure ASCII.
- **Formatting:** Format with `python ci/format_src.py`.
- **No C17 Reserved Identifiers:** Never start identifiers with `__`, `_Upper`,
  or leading `_` at file scope.
- **Minimal Linkage:** Mark TU-private functions and globals `static`. Mark
  read-only tables and constant arrays `const`.

## 2. Types

### Primitives

Use the project's short aliases instead of raw `stdint.h` types, `size_t`,
`Py_ssize_t`, `float`, or `double`:

- Integers: `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`, `u64`
- Floats: `f32`, `f64`
- Sizes & pointers: `usize` (`size_t`), `ssize` (`Py_ssize_t`), `uptr`
  (`uintptr_t`), `bool`
- Bounds: `SSR_SSIZE_MAX`, `SSR_SSIZE_MIN`
- Use `char *` only at C stdlib / CPython API boundaries.

### SIMD Vectors

Shared SIMD vector types follow:

```text
vec_<elem>_<bits>_<align>
```

- `<elem>`: `u8`, `u16`, `u32`.
- Element count is always `(bits / 8) / sizeof(elem)`.
- `_a`: vector-aligned (`align == bits / 8`; native NEON types on AArch64 where
  applicable).
- `_u`: element-aligned (`align == sizeof(elem)`, matching CPython UCS buffer
  alignment). Use `vec_u8_*_u` for 1-byte-aligned byte buffers.
- Multi-register unions: `vec2_<elem>_<bits>_a`, `vec4_<elem>_<bits>_a`.
- Avoid width-only aliases like `SIMD_128`; use `vec_*` in portable code and
  intrinsic types (`__m128i`, etc.) only where intrinsics require them.

## 3. Naming

| Kind | Style | Example |
|---|---|---|
| Globals & lookup tables | `PascalCase` (no underscores) | `WriteUtf8Cache`, `EncodeDigitTable` |
| Custom types (`typedef`) | lowercase `snake_case_t` (struct tag omits `_t`) | `enc_buf_t`, `struct schema_node` |
| Functions & local variables | lowercase `snake_case` | `enc_ucs_put_str`, `src_end` |
| High-frequency helper macros | short lowercase `snake_case` | `cast`, `finline`, `likely` |
| Enum values, build flags, constants | `UPPER_SNAKE_CASE` (short module prefix for enums) | `ENC_TYPE_LONG`, `SSRJSON_SCALAR` |

> Rule of thumb: **only globals are `PascalCase`**.

### Functions & Visibility

- **Module entry:** `PyInit_ssrjson`.
- **Public Python API & exported test symbols:** `ssrjson_<name>` (ISA variants
  use `simd_sym()`).
- **Cross-TU internal (`-fvisibility=hidden`) & TU-private helpers:** lowercase
  `<mod>_<action>` (or a short local name for `static` helpers), never with a
  leading `_`.

### Domain & I/O Terminology

- Reserve `dumps`, `dumps_to_bytes`, and `loads` for public API entry points;
  use `enc_*` and `dec_*` internally.
- Use `ascii`, `ucs1`, `ucs2`, `ucs4` for Python string kinds (never `latin1`),
  and `utf8` for UTF-8 byte paths.
- Action verbs:
  - `read`: parse / consume from input `src`.
  - `write`: write into a **pre-reserved** output `dst`.
  - `put`: reserve capacity (+ optional indent) and write.
  - `rsv`: reserve output buffer capacity.
- Parameter conventions: input is `src` (with `src_end` or `len`), output is
  `dst`. For any write, copy, convert, or put function, **`dst` is always the
  first parameter** (matching `memcpy`).

## 4. Files & Headers

- **Directory is the namespace:** do not repeat directory names in filenames.
- **Keep layout flat:** avoid single-file subdirectories.
- **Templates & wrappers:** multi-included templates use `.inl.h` (no leading
  `_`, no context prefix, no include guard) paired by stem with a `.h` wrapper
  (`foo.h` + `foo.inl.h`).
- **Include guards:** `SSRJSON_<PATH>_H` derived from the path relative to
  `src/`.
- **Third-party code:** keep all vendored code under `src/vendor/`.

## 5. Compile-Context Templates (`src/ctx/`)

- **Wrappers (`.h`) own axis macros** (`CTX_BITS`, `CTX_R`, `CTX_W`, `CTX_I`,
  `CTX_U`): `#define` before including `.inl.h` and `#undef` afterward.
- **Templates (`.inl.h`) own `ctx/enter.h` .. `ctx/leave.h`:**
  - Start with `#ifdef SSRJSON_CLANGD_CHECKING` defaults so clangd checks the
    file standalone.
  - Validate required `CTX_*` macros with `#ifndef ... #error`; never silently
    define or `#undef` input axes inside a template.
  - Open with `#include "ctx/enter.h"` (plus `#include "ctx/simd_enter.h"` for
    SIMD vector kernels) and close at EOF with `#include "ctx/leave.h"`.
- **Regular `.c`/`.h` files** do not open `ctx/` scopes; use `SIMD_BITS` and
  `simd_cur()` to reference current-TU ISA helpers.
- **Mangling:** canonical suffix order `<r>_<u>_<w>_<i>_<bits>` via explicit
  `*_fn()` macros for domain functions; `simd_enter.h` aliases only
  high-frequency SIMD primitives.
