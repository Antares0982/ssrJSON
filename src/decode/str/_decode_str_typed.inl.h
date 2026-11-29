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
#    ifndef COMPILE_UCS_LEVEL
#        define COMPILE_CONTEXT_DECODE
#        include "decode/decode_float_wrap.h"
#        include "decode/decode_shared.h"
#        include "decode/float/decode_float_utils.h"
#        include "decode/str/ascii.h"
#        define COMPILE_UCS_LEVEL 0
#        define COMPILE_READ_UCS_LEVEL 1
#        include "simd/compile_feature_check.h"
#    endif
#endif

#include "compile_context/sr_in.inl.h"

force_inline bool check_and_reserve_str_buffer(DecoderBuffers *decoder_context, Py_ssize_t len,
                                               src_t **buffer_head_addr, bool *need_dealloc);

#define TYPED_SKIP_STR make_ucs_name(typed_skip_str)

/* Validate a string without building it, as decode_str would; cur at the opening quote. */
force_inline bool TYPED_SKIP_STR(const src_t **cur_addr, const src_t *end) {
    const src_t *p = *cur_addr + 1;
    while (true) {
#if !SSRJSON_SCALAR
        // str data has no padding after its terminator
        while (end - p >= (Py_ssize_t)READ_BATCH_COUNT) {
            anymask_t mask = get_escape_anymask(*(const vector_u *)p);
            if (!testz_escape_mask(mask)) {
                p += escape_anymask_to_done_count(mask);
                goto stopped;
            }
            p += READ_BATCH_COUNT;
        }
#endif
        while (*p != _Quote && *p != _Slash && *p >= _ControlMax) p++;
    stopped:;
        src_t c = *p;
        if (likely(c == _Quote)) {
            *cur_addr = p + 1;
            return true;
        }
        if (c == _Slash) {
            EscapeInfo escape = do_decode_escape(p, end);
            if (unlikely(escape.escape_val == _DECODE_UNICODE_ERR)) break;
            p += escape.escape_size;
            continue;
        }
        PyErr_SetString(JSONDecodeError, p >= end ? "Unexpected end of string" : "Invalid control character in string");
        break;
    }
    *cur_addr = p;
    return false;
}

#define TYPED_IMPL make_ucs_name(loads_typed)
#define TD_RESERVE_BUFFER(_len, _head_addr, _dealloc_addr) \
    check_and_reserve_str_buffer(decoder_context, (_len), (_head_addr), (_dealloc_addr))
#define TD_FREE_BUFFER(_head, _dealloc)                                     \
    do {                                                                    \
        if (_dealloc) SSRJSON_FREE((void *)((u8 *)(_head) - _TailPadding)); \
    } while (0)
#define TD_IS_SPACE(_ptr) (*(_ptr) <= U8MAX && char_is_space(*(_ptr)))
#define TD_FAST_SKIP_SPACES() fast_skip_spaces(&cur, end)
#define TD_READ_KEY() (cur++, decode_str(&cur, end, string_buffer_head, true DECODER_TLS_KEYCACHE_ADDITIONAL_ARG))
#if COMPILE_UCS_LEVEL == 0
#    define TD_READ_STR() \
        (cur++, decode_str_ascii_not_key(&cur, end, string_buffer_head DECODER_TLS_KEYCACHE_ADDITIONAL_ARG))
#else
#    define TD_READ_STR() (cur++, decode_str(&cur, end, string_buffer_head, false DECODER_TLS_KEYCACHE_ADDITIONAL_ARG))
#endif
#define TD_SKIP_STR() TYPED_SKIP_STR(&cur, end)
#define TD_READ_NUMBER() loads_number(&cur, end)
#define TD_READ_INF_OR_NAN() loads_inf_or_nan(false, &cur, end)
#define TD_READ_TRUE() _read_true(&cur, end)
#define TD_READ_FALSE() _read_false(&cur, end)
#define TD_READ_NULL() _read_null(&cur, end)
#define TD_READ_NAN() _read_nan(&cur, end)

#include "decode/_decode_typed.inl.h"

#undef TYPED_IMPL
#undef TD_RESERVE_BUFFER
#undef TD_FREE_BUFFER
#undef TD_IS_SPACE
#undef TD_FAST_SKIP_SPACES
#undef TD_READ_KEY
#undef TD_READ_STR
#undef TD_SKIP_STR
#undef TYPED_SKIP_STR
#undef TD_READ_NUMBER
#undef TD_READ_INF_OR_NAN
#undef TD_READ_TRUE
#undef TD_READ_FALSE
#undef TD_READ_NULL
#undef TD_READ_NAN

#include "compile_context/sr_out.inl.h"
