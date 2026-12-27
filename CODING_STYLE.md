# ssrJSON C Coding Style & Repository Layout Guide

This document defines the naming conventions, type system, directory layout, and
macro-template rules for C source code under `src/`. All new code and refactoring
changes should follow these rules.

## 1. General Rules

- **Compiler & Standard:** C17 with Clang extensions (`clang` on Linux/macOS,
  `clang-cl` on Windows). Do not add GCC-only or non-Clang MSVC compatibility
  shims.
- **Pure ASCII:** Every non-vendored file under `src/`, `cmake/`, and
  `CMakeLists.txt` must contain pure ASCII bytes only (enforced by
  `ci/check_non_ascii.py`).
- **Formatting:** Always format with `python ci/format_src.py` (`clang-format`,
  `cmake-format`, `ruff`).
- **No C17 Reserved Identifiers:** Never begin any identifier with `__` (double
  underscore), `_` followed by an uppercase letter (`_Foo`), or `_` at file scope
  (`_bar`).
- **Minimal Linkage:** Functions and globals used only within one translation
  unit must be `static`. Read-only lookup tables and local constant arrays must
  be `const`.

---

## 2. Primitive & Size Types

Defined in `src/config.h`. Always use these aliases in owned code instead of raw
`Py_ssize_t`, `size_t`, `uint8_t`, `int64_t`, `float`, `double`, or `Py_intptr_t`:

| Alias | Underlying Type | Notes |
|---|---|---|
| `i8`, `i16`, `i32`, `i64` | `int8_t` .. `int64_t` | Signed fixed-width integers |
| `u8`, `u16`, `u32`, `u64` | `uint8_t` .. `uint64_t` | Unsigned fixed-width integers |
| `f32`, `f64` | `float`, `double` | IEEE-754 floating-point |
| `usize` | `size_t` | Unsigned sizes, lengths, capacities, counts |
| `ssize` | `Py_ssize_t` | Signed sizes, offsets, strides, CPython vectorcall `nargsf` |
| `uptr` | `uintptr_t` | Pointer-to-integer arithmetic / hashing |
| `bool` | `<stdbool.h>` | Boolean values (`true` / `false`) |

- Because `ssize` is a direct `typedef` of `Py_ssize_t`, it is ABI- and
  type-identical in CPython callbacks (e.g. vectorcall `ssize nargsf`).
- Raw `char *` is only used at boundaries with C string APIs and CPython APIs
  requiring `char *` (e.g. `PyBytes_AsStringAndSize`, `PyErr_Format`).
- Use `SSR_SSIZE_MAX` / `SSR_SSIZE_MIN` (derived from `PY_SSIZE_T_MAX` /
  `PY_SSIZE_T_MIN`) rather than POSIX `SSIZE_MAX` for cross-platform safety.

---

## 3. SIMD Vector Types (`src/simd/vec.h`)

Shared SIMD vector types live in `src/simd/vec.h` and follow a single formula:

```text
vec_<elem>_<bits>_<align>
```

- `<elem>`: `u8`, `u16`, or `u32`.
- `<bits>`: total vector bit width (`32`, `64`, `128`, `256`, `512`,
  `1024`, `2048`).
- Element count is always `(bits / 8) / sizeof(elem)`; total byte size is
  `bits / 8`.
- `<align>` suffix:
  - **`_a` (vector-aligned):** alignment equals total vector byte size
    (`__aligned__(bits / 8)`). On AArch64 NEON, 64-bit and 128-bit `_a` types
    alias the native `<arm_neon.h>` vector types (`uint8x8_t`, `uint16x4_t`,
    `uint32x2_t`, `uint8x16_t`, `uint16x8_t`, `uint32x4_t`).
  - **`_u` (element-aligned):** alignment equals `sizeof(elem)` (`u8` -> 1,
    `u16` -> 2, `u32` -> 4), matching CPython ASCII/UCS1/UCS2/UCS4 string
    pointer alignment.

```c
typedef u8  vec_u8_128_a  __attribute__((__vector_size__(16), __aligned__(16)));
typedef u8  vec_u8_128_u  __attribute__((__vector_size__(16), __aligned__(1)));
typedef u16 vec_u16_128_a __attribute__((__vector_size__(16), __aligned__(16)));
typedef u16 vec_u16_128_u __attribute__((__vector_size__(16), __aligned__(2)));
typedef u32 vec_u32_128_a __attribute__((__vector_size__(16), __aligned__(16)));
typedef u32 vec_u32_128_u __attribute__((__vector_size__(16), __aligned__(4)));
```

- **Arbitrary byte buffers (1-byte alignment):** use `vec_u8_<bits>_u` (since
  `sizeof(u8) == 1`).
- **Fixed-size copies:** `simd/memcpy.h` defines its own block types locally.
  Copy lengths and alignments are in bytes. Use single-lane blocks for 1, 2,
  4 and 8 bytes to keep small copies efficient on AArch64.
- **Multi-register union vectors:** `vec2_<elem>_<bits>_a` and
  `vec4_<elem>_<bits>_a` (always vector-aligned `_a`).
- **Template context aliases:** `vec_a`, `vec_u`, `vec2_a`, `vec4_a`.
- Do not introduce `SIMD_128` / `SIMD_256` / `SIMD_512` aliases; use
  `vec_*_a` in portable SIMD code and `__m128i` / `__m256i` / `__m512i` directly
  only where x86 intrinsics require them.

---

## 4. Naming Conventions

### 4.1 Custom Types (Structs, Unions, Enums, Typedefs)

- **All lowercase `snake_case`**, suffixed with `_t` for typedefs:
  - Structs / unions / enums: `enc_buf_t`, `enc_ucs_info_t`, `enc_ctn_t`,
    `dec_buf_t`, `dec_ctn_t`, `dec_key_cache_t`, `schema_node_t`,
    `schema_field_t`, `typed_frame_t`, `numpy_types_t`, `nda_frame_t`,
    `simd_level_t`.
  - Struct tag (when self-referential): same stem without `_t`
    (`typedef struct schema_node schema_node_t;`).
- **Enum constants:** `UPPER_SNAKE_CASE` with a short module prefix:
  - `STR_KIND_ASCII`, `STR_KIND_UCS1`, `STR_KIND_UCS2`, `STR_KIND_UCS4`
  - `ENC_TYPE_UNICODE`, `ENC_TYPE_LONG`, `ENC_TYPE_NP_F32`, ...
  - `ENC_CTN_DICT`, `ENC_CTN_LIST`, `ENC_CTN_TUPLE`
  - `SCHEMA_ANY`, `SCHEMA_DATACLASS`, ...
  - `NDA_TYPE_F64`, `NDA_TYPE_BOOL`, ...
  - `SIMD_SCALAR`, `SIMD_SSE4_2`, `SIMD_AVX2`, `SIMD_AVX512`, `SIMD_NEON`

### 4.2 Global Variables & Lookup Tables

- **Strictly `PascalCase`**, starting with an uppercase letter, **no underscores**
  (no leading `_`, no `snake_case`):
  - Mutable module state: `WriteUtf8Cache`, `NonstrictArgparse`,
    `InvalidArgWarned`, `ModuleInstanceCount`, `TlsInitialized`,
    `JsonDecodeError`, `JsonEncodeError`, `PyNoneType`, `PyFastType`,
    `NumpyTypes`, `NumpyGetters`, `CurrentSimdLevel`, `DefaultDecCtx`,
    `DefaultDecCtxInUse`, `DecKeyCache`, `EncCtnStack`.
  - Dispatch function pointers: `DumpsDispatch`, `DumpsToBytesDispatch`,
    `LoadsDispatch`, `CvtU8ToU16Dispatch`, ...
  - TLS keys: `DecBufTlsKey`, `EncStackTlsKey`, `DecKeyCacheTlsKey`.
  - Module-static metadata: `DumpsMethodDef`, `LoadsMethodDef`, `ModuleSlots`,
    `ModuleDef`.
  - Read-only lookup tables: `Pow10SigTable`, `EncodePow10Table`,
    `EncodeDigitTable`, `DigiTypeTable`, `CharTypeTable`, `HexConvTable`,
    `ControlJumpTable`, `ControlEscapeTableU8`, `ControlEscapeTableU16`,
    `ControlEscapeTableU32`, `TailMaskTableU8`, `HeadMaskTableU8`,
    `RShiftMaskTable`, `LenToMaskZTable`, `Avx2CvtRShiftMaskU32ToU8`,
    `CheckerMasksU8x128`, `NdaElemSizeTable`, `Utf8ToUcsShuffle`,
    `Utf8ToUcsIndex`.

> Visual rule of thumb: **only globals are `PascalCase`**. Types, functions,
> local variables, and high-frequency helper macros are all lowercase
> `snake_case`; compile-time configuration/constants are `UPPER_SNAKE_CASE`.

### 4.3 Visibility Tiers & Function Naming

Every function falls into one of four tiers:

| Tier | Scope | Linkage | Naming Pattern | Examples |
|---|---|---|---|---|
| **L0** | CPython module entry | `PyMODINIT_FUNC` | CPython ABI | `PyInit_ssrjson` |
| **L1** | Public Python API & exported CTest symbols | `ssr_export` / extern | `ssrjson_<name>` (all lowercase; ISA-dispatched variants add `_<isa>` via `simd_sym()`) | `ssrjson_dumps`, `ssrjson_dumps_to_bytes`, `ssrjson_loads`, `ssrjson_get_current_features`, `ssrjson_suppress_api_warning`, `ssrjson_strict_argparse`, `ssrjson_write_utf8_cache`, `ssrjson_setup_numpy_types`, `ssrjson_cvt_u8_u16`, `ssrjson_cvt_back_u8_u16` |
| **L2** | Cross-TU internal interfaces | extern (`-fvisibility=hidden`) | `<mod>_<action>` (all lowercase) | `simd_init`, `tls_init`, `tls_free`, `schema_init`, `schema_free`, `schema_resolve`, `schema_build_dataclass`, `schema_typed_error`, `py_unicode_init_noinline`, `py_unicode_from_raw_ucs4`, `py_err_unexpected_kw`, `enc_buf_grow`, `enc_buf_fit_ucs`, `enc_type_check_slow`, `dec_obj_stack_grow` |
| **L3** | TU-private & header-inline helpers | `static` / `finline` / `fnoinline` / `simd_noinline` | `<mod>_<action>` or concise local name, **no leading `_`** | `enc_ucs_put_str`, `dec_read_true`, `tls_free_key_cache` |

### 4.4 Domain & I/O Terminology (`enc`/`dec`, `read`/`write`/`put`)

Keep serialization direction and memory/buffer operations strictly orthogonal:

1. **Python API names (`dumps`, `dumps_to_bytes`, `loads`)** are reserved for L1
   entry points only. Do not name internal helpers `loads_*` or `dumps_*`.
2. **Domain prefixes:**
   - `enc_ucs_*`: Python object -> JSON `str` (ASCII / UCS1 / UCS2 / UCS4)
   - `enc_utf8_*`: Python object -> JSON UTF-8 `bytes`
   - `enc_nda_*`: NumPy `ndarray` serialization
   - `dec_ucs_*`: JSON `str` -> Python object
   - `dec_utf8_*`: JSON `bytes` / `bytearray` -> Python object
   - `schema_*` / `dec_typed_*`: `loads(s, *, type=T)` schema and typed decoding
3. **String width terminology:** always `ascii`, `ucs1`, `ucs2`, `ucs4` (never
   `latin1`).
4. **I/O action verbs:**
   - `read`: parse / consume from input cursor `src` (`dec_read_true`,
     `dec_read_num`, `dec_read_str`, `dec_read_escape`).
   - `write`: low-level write into a **pre-reserved** buffer `dst`
     (`enc_write_u64`, `enc_ucs_write_bool`, `enc_ucs_write_indent`).
   - `put`: reserve capacity + optional indent + write (`enc_ucs_put_str`,
     `enc_ucs_put_key`, `enc_utf8_put_str`, `enc_nda_put`).
   - `rsv`: buffer reservation helpers (`enc_ucs_rsv`, `enc_ucs_rsv_str`,
     `enc_ucs_rsv_key`).
5. **Parameter naming & order:**
   - Input pointer is `src` (with `src_end` or `len`); output pointer is `dst`.
   - For any write, append, copy, or convert function, **`dst` is always the
     first parameter** (matching `memcpy(dst, src, n)`).

### 4.5 High-Frequency Macros & Helper Shorthands

Frequently used macros should be concise and lowercase:

| Category | Standard Name | Meaning |
|---|---|---|
| Casts | `cast(T, x)` | `((T)(x))` |
| CPython casts | `py_obj(x)`, `py_ascii(x)`, `py_compact(x)`, `py_uni(x)`, `py_bytes(x)` | Cast to `PyObject *`, `PyASCIIObject *`, `PyCompactUnicodeObject *`, `PyUnicodeObject *`, `PyBytesObject *` |
| CPython str data | `py_ascii_data(x)`, `py_ucs1_data(x)`, `py_ucs2_data(x)`, `py_ucs4_data(x)` | Pointer to inline compact character buffer |
| Writer view | `dst_u8(w)`, `dst_u16(w)`, `dst_u32(w)` | Typed lvalue view of `enc_writer_t` |
| Attributes & hints | `finline`, `fnoinline`, `simd_noinline`, `noinline`, `ssr_export`, `ssr_align(x)` | `static always_inline`, `static noinline`, SIMD TU `static noinline`, non-static `noinline`, symbol export, alignment |
| Compile-time annotations | `ct_arg`, `ct_if(x)`, `nofail` | Compile-time constant param / branch / non-failing writer |
| Branch & control | `likely(x)`, `unlikely(x)`, `assume(x)`, `unreachable()`, `ret_if(x)`, `ret_oom(x)` | Branch hints, assumptions, early-return guards |
| Token pasting | `cat2..5(...)`, `paste2..4(...)` | Underscore-joined vs direct token concatenation |
| Math & utilities | `min_of(a, b)`, `max_of(a, b)`, `count_of(arr)`, `simd_sym(x)` | Safe min/max, array length, ISA symbol modifier |
| Key-cache TLS forwarding | `kc_arg`, `kc_param` | Empty under GIL; `, dec_key_cache` / `, dec_key_cache_t *dec_key_cache` under free-threading |
| Memory ops | `fast_memcpy`, `fast_memcpy_aligned`, `raw_memcpy`, `mem_neq_le64` | Inline SIMD memcpy, libc memcpy, short-key memcmp |

Build flags and compile-time tuning constants remain `UPPER_SNAKE_CASE`
(`SSRJSON_GIL_ENABLED`, `SSRJSON_SCALAR`, `BUILD_MULTI_LIB`,
`SSRJSON_STRING_BUFFER_SIZE`, etc.).

---

## 5. Directory & File Organization (`src/`)

Rules:
- **Directory is the namespace:** do not repeat directory names in filenames
  (e.g. `decode/utf8/root.h`, not `decode/decode_bytes_root_wrap.h`).
- **No single-file subdirectories:** keep module headers flat where sub-nesting
  would hold only one file.
- **Templates & Wrappers:** multi-included template files use `.inl.h` with **no
  leading `_`** and **no context prefix** (`_rw_`/`_sirw_`/`_sr_` drift out of
  sync). Pair wrappers and templates by stem (`foo.h` + `foo.inl.h`).
- **Vendored code:** all third-party sources live under `src/vendor/` (excluded
  by a single rule in `ci/format_src.py` and `ci/check_non_ascii.py`).
- **Include guards:** `SSRJSON_<PATH>_H` derived from the path relative to `src/`
  (template `.inl.h` files have no include guard).

```text
src/
├── config.h                     # Build/tuning constants, primitive typedefs
├── ssrjson.h                    # High-frequency macros, bit/math helpers
├── version.h.in / version.h     # Generated version header
├── module.c                     # PyInit_ssrjson, method table, config APIs
├── dispatch.h                   # CPUID & multi-lib/single-lib dispatch
├── dispatch_multi.c             # Multi-lib dispatch (x86-64)
├── dispatch_single.c            # Single-lib feature check (AArch64 / scalar / single ISA)
├── tls.h / tls.c                # Thread-local storage (POSIX / Windows FLS)
├── py_compat.h / py_compat.c    # CPython object/unicode helpers & fast type table
├── ctx/                         # Unified template compile-context (enter/leave)
├── tables/                      # Pure const lookup tables (char, float, simd, utf8)
├── simd/                        # ISA detection, vec.h, memcpy/memcmp, cvt, per-ISA backends
│   ├── scalar/
│   ├── neon/
│   ├── sse2/
│   ├── ssse3/
│   ├── sse4_1/
│   ├── avx/
│   ├── avx2/
│   ├── avx512f/
│   └── avx512bw/
├── encode/                      # JSON serialization (UCS str, UTF-8 bytes, ndarray)
│   ├── utf8/
│   └── ndarray/
├── decode/                      # JSON deserialization (UCS str, UTF-8 bytes, numbers, schema)
│   ├── num/
│   ├── ucs/
│   └── utf8/
├── vendor/                      # Third-party code (khash.h, xxhash.h, xjb/)
└── ctests/                      # Standalone C tests & libFuzzer harnesses
```

---

## 6. Template Instantiation & Compile Context (`src/ctx/`)

ssrJSON uses a **single strict contract** modeled on CPython's `stringlib` and
`zstd`/`glibc` single-entry context derivation.

### 6.1 Axis Macros (Input Parameters)

Callers (wrapper `.h` files) define only the input axis macros needed by a
template, and `#undef` them after inclusion:

| Macro | Valid Values | Meaning |
|---|---|---|
| `CTX_BITS` | `0` (scalar), `128`, `256`, `512` (or `SIMD_BITS`) | SIMD register width in bits (`0` = scalar) |
| `CTX_R` | `1`, `2`, `4` | Source element byte width (`src_t` = `u8`/`u16`/`u32`) |
| `CTX_W` | `1`, `2`, `4` | Destination element byte width (`dst_t` = `u8`/`u16`/`u32`) |
| `CTX_I` | `0`, `2`, `4` | Indentation width (`i0`/`i2`/`i4`) |
| `CTX_U` | `0`, `1`, `2`, `4` | Python string kind (`ascii`/`ucs1`/`ucs2`/`ucs4`) |

### 6.2 Strict Ownership Rules

1. **Wrapper (`.h`) owns input axes:** the wrapper `#define`s every axis macro
   required by the `.inl.h` template and `#undef`s them when done.
2. **Template (`.inl.h`) owns `enter.h` / `leave.h`:**
   - Begins with `#ifdef SSRJSON_CLANGD_CHECKING` supplying fallback includes
     and axis values so clangd type-checks the file standalone.
   - Validates required input axes with `#ifndef ... #error`. Never silently
     `#define`s or `#undef`s input axis macros inside the template body.
   - Opens context with `#include "ctx/enter.h"` (plus `#include "ctx/simd_enter.h"`
     inside SIMD kernels that use short vector op aliases).
   - Closes context at EOF with `#include "ctx/leave.h"`, which unconditionally
     `#undef`s every derived macro (and automatically closes `ctx/simd_enter.h`
     when active).
3. **Regular `.c`/`.h` files never open `ctx/` scopes:** to call a width-suffixed
   SIMD helper using the current TU's ISA width, use `simd_cur(fn)` directly.

### 6.3 Symbol Mangling (Hybrid Policy)

- **Suffix order is globally fixed:** `<r>_<u>_<w>_<i>_<bits>` (omitting unused
  axes). For example: `enc_ucs_put_key_u8_u16_i2`, `enc_ucs_write_indent_u16_i4`.
- **Business/algorithm functions use explicit mangling macros** provided by
  `ctx/enter.h` (`s_fn`, `r_fn`, `w_fn`, `i_fn`, `u_fn`, `rw_fn`, `uw_fn`,
  `sr_fn`, `su_fn`, `srw_fn`, `iw_fn`, `iu_fn`, `irw_fn`). Never maintain a
  central list of `#define my_func make_name(my_func)` aliases for domain functions.
- **High-frequency SIMD primitives** (`vec_a`, `vec_u`, `vec2_a`, `vec4_a`,
  `broadcast`, `cmpeq`, `testz`, `cvt_to_dst`, `get_escape_anymask`, etc.) are
  aliased via `ctx/simd_enter.h` / `ctx/simd_leave.h` to keep tight vector loops
  readable.
- **Global tables parameterized by width** use `SRC_CAP` / `DST_CAP`
  (`U8`/`U16`/`U32`) with `paste2`/`paste4` (e.g.
  `paste2(ControlEscapeTable, DST_CAP)` -> `ControlEscapeTableU8`,
  `paste4(CheckerMasks, SRC_CAP, x, CTX_BITS)` -> `CheckerMasksU8x128`).
