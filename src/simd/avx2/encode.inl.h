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
#        define CTX_BITS 256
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
//

#include "ctx/enter.h"
#include "ctx/simd_enter.h"

extern const dst_t ControlEscapeTable[256 * 8];
extern const ssize ControlJumpTable[256];

finline nofail dst_t *srw_fn(encode_unicode_loop)(register dst_t *dst, const src_t **src_addr, usize *len_addr) {
    register usize len = *len_addr;
    register const src_t *src = *src_addr;
    while (len >= READ_BATCH_COUNT) {
        vec_a x = *(vec_u *)src;
        vec_a escape_mask = get_escape_mask(x);
        // no excess bytes written, 6 * len * sizeof(dst_t) should be reserved
        cvt_to_dst(dst, x);
        if (likely(CTX_R == 1 ? !escape_mask_to_bitmask(escape_mask) : testz(escape_mask))) {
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
            // excess written count = 2
            memcpy(dst, &ControlEscapeTable[escape_unicode * 8], 8 * sizeof(dst_t));
            dst += ControlJumpTable[escape_unicode];
        }
    }
    *len_addr = len;
    *src_addr = src;
    return dst;
}

#if CTX_R == 1 && CTX_W == 1
fnoinline nofail dst_t *srw_fn(encode_tail_escaped)(dst_t *dst, const src_t *src, usize len, u32 escape_mask) {
#else
finline nofail dst_t *srw_fn(encode_trailing_copy_with_cvt)(register dst_t *dst, const src_t *src, usize len) {
#endif
    assert(len && len < READ_BATCH_COUNT);
    dst_t *dst_old = dst;
    const src_t *src_end = src + len;
    const src_t *load_start = src_end - READ_BATCH_COUNT;
#if CTX_R != 1 || CTX_W != 1
    const vec_a vec = *(vec_u *)load_start;
    const u32 escape_mask = escape_mask_to_bitmask(get_escape_mask(vec));
#endif
restart:;
    dst_t *write_start = dst + len - READ_BATCH_COUNT;
    u32 real_escape_mask = escape_mask & (UINT32_MAX << (32 - len * sizeof(src_t)));
    // write READ_BATCH_COUNT unicodes
    // for the case len == 1 and every character escapes,
    // the reserved count is `max_json_bytes_per_unicode`.
    // excess written count = max(READ_BATCH_COUNT - max_json_bytes_per_unicode, 0)
    rw_fn(avx2_trailing_cvt)(src, src_end, dst);
    if (likely(!real_escape_mask)) {
        dst += len;
    } else {
        usize done_count = u32_tz_bits(real_escape_mask) / sizeof(src_t);
        usize real_done_count = done_count - (src - load_start);
        src_t unicode = load_start[done_count];
        src = load_start + done_count + 1;
        dst = write_start + done_count;
        len -= real_done_count + 1;
        assert(unicode == CH_SLASH || unicode == CH_QUOTE || unicode < CH_CTRL_MAX);
        // excess written count = 8 - max_json_bytes_per_unicode = 2
        memcpy(dst, &ControlEscapeTable[unicode * 8], 8 * sizeof(dst_t));
        dst += ControlJumpTable[unicode];
        if (len) goto restart;
    }
    // finally the excess written count is max(READ_BATCH_COUNT - max_json_bytes_per_unicode, 2)
    // calculate in usize: ssrjson_max(READ_BATCH_COUNT, 8) - max_json_bytes_per_unicode
    // the conclusion works for all SIMD features: NEON, SSE, AVX2, AVX512
    assert(dst > dst_old);
    return dst;
}

#if CTX_R == 1 && CTX_W == 1
finline nofail dst_t *srw_fn(encode_trailing_copy_with_cvt)(dst_t *dst, const src_t *src, usize len) {
    assert(len && len < READ_BATCH_COUNT);
    const src_t *src_end = src + len;
    const vec_a vec = *(vec_u *)(src_end - READ_BATCH_COUNT);
    const u32 escape_mask = escape_mask_to_bitmask(get_escape_mask(vec)) & (UINT32_MAX << (32 - len));
    if (unlikely(escape_mask)) return srw_fn(encode_tail_escaped)(dst, src, len, escape_mask);
    rw_fn(avx2_trailing_cvt)(src, src_end, dst);
    return dst + len;
}
#endif

// excess written count = READ_BATCH_COUNT - max_json_bytes_per_unicode
// 26 >= excess written count >= 2
finline nofail dst_t *srw_fn(encode_unicode_impl)(dst_t *dst, const src_t *src, usize len) {
    dst = srw_fn(encode_unicode_loop)(dst, &src, &len);
    if (len) dst = srw_fn(encode_trailing_copy_with_cvt)(dst, src, len);
    return dst;
}

#include "ctx/leave.h"
