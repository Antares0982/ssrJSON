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
#    ifndef CTX_U
#        define COMPILE_CONTEXT_DECODE
#        include "ascii.h"
#        include "decode/num/float_utils.h"
#        include "decode/num/num.h"
#        include "decode/shared.h"
#        define CTX_U 0
#        define CTX_R 1
#        define CTX_BITS SIMD_BITS
#    endif
#endif

#include "ctx/enter.h"
#include "ctx/simd_enter.h"

finline bool u_fn(check_and_reserve_str_buffer)(dec_buf_t *decoder_context, ssize len, src_t **buffer_head_addr,
                                                bool *need_dealloc);

#define TYPED_SKIP_STR u_fn(typed_skip_str)

/* Validate a string without building it, as decode_str would; cur at the opening quote. */
finline bool TYPED_SKIP_STR(const src_t **cur_addr, const src_t *end) {
    const src_t *p = *cur_addr + 1;
    while (true) {
#if !SSRJSON_SCALAR
        // str data has no padding after its terminator
        while (end - p >= cast(ssize, READ_BATCH_COUNT)) {
            anymask_t mask = get_escape_anymask(*(const vec_u *)p);
            if (!testz_escape_mask(mask)) {
                p += escape_anymask_to_done_count(mask);
                goto stopped;
            }
            p += READ_BATCH_COUNT;
        }
#endif
        while (*p != CH_QUOTE && *p != CH_SLASH && *p >= CH_CTRL_MAX) p++;
    stopped:;
        src_t c = *p;
        if (likely(c == CH_QUOTE)) {
            *cur_addr = p + 1;
            return true;
        }
        if (likely(c == CH_SLASH)) {
            escape_info_t escape = r_fn(dec_read_escape)(p, end);
            if (unlikely(escape.escape_val == DEC_UNICODE_ERR)) break;
            p += escape.escape_size;
            continue;
        }
        PyErr_SetString(JsonDecodeError, p >= end ? "Unexpected end of string" : "Invalid control character in string");
        break;
    }
    *cur_addr = p;
    return false;
}

#define TYPED_IMPL u_fn(dec_ucs_typed)
#define TD_RESERVE_BUFFER(_len, _head_addr, _dealloc_addr) \
    u_fn(check_and_reserve_str_buffer)(decoder_context, (_len), (_head_addr), (_dealloc_addr))
#define TD_FREE_BUFFER(_head, _dealloc)                                 \
    do {                                                                \
        if (_dealloc) SSRJSON_FREE((void *)((u8 *)(_head) - TAIL_PAD)); \
    } while (0)
#define TD_FN(_f) r_fn(_f)
#define TD_SKIP_SPACES() sr_fn(fast_skip_spaces)(&cur, end)
#define TD_IS_SPACE(_ptr) (*(_ptr) <= U8MAX && char_is_space(*(_ptr)))
#define TD_READ_KEY() (cur++, u_fn(dec_ucs_read_str)(&cur, end, string_buffer_head, true kc_arg))
#if CTX_U == 0
#    define TD_READ_STR() (cur++, dec_ucs_read_str_ascii_val(&cur, end, string_buffer_head kc_arg))
#else
#    define TD_READ_STR() (cur++, u_fn(dec_ucs_read_str)(&cur, end, string_buffer_head, false kc_arg))
#endif
#define TD_SKIP_STR() TYPED_SKIP_STR(&cur, end)

#include "decode/typed_core.inl.h"

#undef TYPED_IMPL
#undef TD_RESERVE_BUFFER
#undef TD_FREE_BUFFER
#undef TD_FN
#undef TD_SKIP_SPACES
#undef TD_IS_SPACE
#undef TD_READ_KEY
#undef TD_READ_STR
#undef TD_SKIP_STR
#undef TYPED_SKIP_STR

#include "ctx/leave.h"
