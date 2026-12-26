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
#    include "checker.h"
#    include "common.h"
#    include "cvt.h"
#    ifndef CTX_R
#        define CTX_R 1
#    endif
#    ifndef CTX_W
#        define CTX_W 1
#    endif
#    ifndef CTX_BITS
#        define CTX_BITS 128
#    endif
#endif

#ifndef CTX_BITS
#    error "CTX_BITS is not defined"
#endif
#ifndef CTX_R
#    error "CTX_R is not defined"
#endif
#ifndef CTX_W
#    error "CTX_W is not defined"
#endif


#include "ctx/enter.h"
#include "ctx/simd_enter.h"

extern const dst_t ControlEscapeTable[256 * 8];
extern const ssize ControlJumpTable[256];

finline void srw_fn(_addr_cvt)(dst_t *restrict dst, const src_t *restrict src) {
    for (usize i = 0; i < READ_BATCH_COUNT; ++i) { dst[i] = (dst_t)src[i]; }
}

finline nofail dst_t *srw_fn(encode_unicode_loop)(register dst_t *dst, const src_t **src_addr, usize *len_addr) {
    register usize len = *len_addr;
    register const src_t *src = *src_addr;
    while (len >= READ_BATCH_COUNT) {
        vec_a x = *(vec_u *)src;
        vec_a escape_mask = get_escape_mask(x);
        srw_fn(_addr_cvt)(dst, src);
        if (likely(testz((u128)escape_mask))) {
            src += READ_BATCH_COUNT;
            dst += READ_BATCH_COUNT;
            len -= READ_BATCH_COUNT;
        } else {
            u32 done_count = escape_mask_to_done_count(escape_mask);
            const src_t *escape_pos = src + done_count;
            src += done_count + 1;
            src_t escape_unicode = *escape_pos;
            assert(escape_unicode == CH_QUOTE || escape_unicode == CH_SLASH || escape_unicode < CH_CTRL_MAX);
            dst += done_count;
            len -= done_count + 1;
            memcpy(dst, &ControlEscapeTable[escape_unicode * 8], 8 * sizeof(dst_t));
            dst += ControlJumpTable[escape_unicode];
        }
    }
    *len_addr = len;
    *src_addr = src;
    return dst;
}

finline nofail dst_t *srw_fn(encode_trailing_copy_with_cvt)(register dst_t *dst, const src_t *src, usize copy_len) {
    assert(copy_len * sizeof(src_t) < 16);
    const src_t *const load_start = src + copy_len - 16 / sizeof(src_t);
    const vec_a vec = *(vec_u *)load_start;
    vec_a old_escape_mask = get_escape_mask(vec);
restart:;
    vec_a escape_mask = high_mask(old_escape_mask, copy_len);
    vec_a vec_shifted = runtime_byte_rshift_128(vec, 16 - copy_len * sizeof(src_t));
    srw_fn(_addr_cvt)(dst, (const src_t *)&vec_shifted);
    if (likely(testz(escape_mask))) {
        dst += copy_len;
    } else {
        usize done_count = escape_mask_to_done_count(escape_mask);
        usize real_done_count = done_count + copy_len - READ_BATCH_COUNT;
        dst += real_done_count;
        const src_t *escape_ptr = src + real_done_count;
        src += real_done_count + 1;
        copy_len -= real_done_count + 1;
        usize unicode = *escape_ptr;
        assert(unicode < CH_CTRL_MAX || unicode == CH_SLASH || unicode == CH_QUOTE);
        memcpy(dst, ControlEscapeTable + unicode * 8, 8 * sizeof(dst_t));
        dst += ControlJumpTable[unicode];
        if (copy_len) goto restart;
    }
    return dst;
}

// excess written count = ssrjson_max(READ_BATCH_COUNT, 8) - max_json_bytes_per_unicode
// 10 >= excess written count >= 2
finline nofail dst_t *srw_fn(encode_unicode_impl)(dst_t *dst, const src_t *src, usize len) {
    dst = srw_fn(encode_unicode_loop)(dst, &src, &len);
    if (len) dst = srw_fn(encode_trailing_copy_with_cvt)(dst, src, len);
    return dst;
}

#include "ctx/leave.h"
