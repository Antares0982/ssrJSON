/*==============================================================================
 Copyright (c) 2025 Antares <antares0982@gmail.com>

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 *============================================================================*/

#ifdef SSRJSON_CLANGD_CHECKING
#    ifndef TYPED_BYTES_CHECKING
#        define TYPED_BYTES_CHECKING
#        define COMPILE_CONTEXT_DECODE 1
#        include "decode/bytes/utf8_shared.h"
#        include "decode/decode_float_wrap.h"
#        include "decode/decode_shared.h"
#        include "decode/str/tools.h"
#        include "simd/compile_feature_check.h"
#        include "simd/simd_impl.h"
#    endif
#endif

#include "compile_context/s_in.inl.h"

internal_simd_noinline PyObject *loads_bytes_not_key(const u8 **ptr, u8 *write_buffer,
                                                     const u8 *src_end DECODER_TLS_KEYCACHE_ADDITIONAL_ARGDEF);

/* Validate a string without building it, as loads_bytes would; cur at the opening quote. */
force_inline bool typed_skip_bytes_str(const u8 **cur_addr, const u8 *end) {
    const u8 *p = *cur_addr + 1;
    while (true) {
#if SSRJSON_SCALAR
        while (!char_is_ascii_stop(*p)) p++;
#else
        // the source copy is padded and terminated, so the scan stops by itself
        while (decode_bytes_scan_loop(&p));
#endif
        u8 c = *p;
        if (likely(c == _Quote)) {
            *cur_addr = p + 1;
            return true;
        }
        if (c == _Slash) {
            EscapeInfo escape = do_decode_escape_u8(p, end);
            if (unlikely(escape.escape_val == _DECODE_UNICODE_ERR)) break;
            p += escape.escape_size;
            continue;
        }
        if (c < 0x80) {
            PyErr_SetString(
                    JSONDecodeError, p >= end ? "Unexpected end of string" : "Invalid control character in string");
            break;
        }
        // stay scalar across a run of non-ASCII text
        u32 uni, tmp;
        do {
            uni = byte_load_4(p);
            if (utf8_is_seq_3(uni, tmp)) {
                p += 3;
            } else if (utf8_is_seq_2(uni)) {
                p += 2;
            } else if (utf8_is_seq_4(uni, tmp)) {
                p += 4;
            } else {
                utf8_set_seq_error(p, end);
                goto fail;
            }
        } while (*p >= 0x80);
    }
fail:
    *cur_addr = p;
    return false;
}

#define src_t u8
#define TYPED_IMPL loads_bytes_typed
#define TD_RESERVE_BUFFER(_len, _head_addr, _dealloc_addr) \
    check_and_reserve_bytes_str_buffer(decoder_context, (_len), (_head_addr), (_dealloc_addr))
#define TD_FREE_BUFFER(_head, _dealloc) free_bytes_str_buffer((_head), (_dealloc))
#define TD_IS_SPACE(_ptr) char_is_space(*(_ptr))
#define TD_FAST_SKIP_SPACES() fast_skip_spaces_u8(&cur, end)
#define TD_READ_KEY() loads_bytes(&cur, string_buffer_head, end, true DECODER_TLS_KEYCACHE_ADDITIONAL_ARG)
#define TD_READ_STR() loads_bytes_not_key(&cur, string_buffer_head, end DECODER_TLS_KEYCACHE_ADDITIONAL_ARG)
#define TD_SKIP_STR() typed_skip_bytes_str(&cur, end)
#define TD_READ_NUMBER() loads_number_u8(&cur, end)
#define TD_READ_INF_OR_NAN() loads_inf_or_nan_u8(false, &cur, end)
#define TD_READ_TRUE() _read_true_u8(&cur, end)
#define TD_READ_FALSE() _read_false_u8(&cur, end)
#define TD_READ_NULL() _read_null_u8(&cur, end)
#define TD_READ_NAN() _read_nan_u8(&cur, end)

#include "decode/_decode_typed.inl.h"

#undef src_t
#undef TYPED_IMPL
#undef TD_RESERVE_BUFFER
#undef TD_FREE_BUFFER
#undef TD_IS_SPACE
#undef TD_FAST_SKIP_SPACES
#undef TD_READ_KEY
#undef TD_READ_STR
#undef TD_SKIP_STR
#undef TD_READ_NUMBER
#undef TD_READ_INF_OR_NAN
#undef TD_READ_TRUE
#undef TD_READ_FALSE
#undef TD_READ_NULL
#undef TD_READ_NAN

#include "compile_context/s_out.inl.h"
