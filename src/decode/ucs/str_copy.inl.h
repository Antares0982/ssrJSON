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
#        include "simd/impl.h"
#        include "simd/vec.h"
#        include "str_loop.h"
#        define CTX_BITS SIMD_BITS
#        define CTX_U 1
#        define CTX_R 1
#        define CTX_W 1
#    endif
#endif

#ifndef CTX_BITS
#    error "CTX_BITS is not defined"
#endif
#ifndef CTX_U
#    error "CTX_U is not defined"
#endif
#ifndef CTX_R
#    error "CTX_R is not defined"
#endif
#ifndef CTX_W
#    error "CTX_W is not defined"
#endif

#include "ctx/enter.h"
#include "ctx/simd_enter.h"

#if SSRJSON_SCALAR
finline int uw_fn(decode_str_copy_loop)(dst_t **dst_addr, const src_t **src_addr, const src_t *end, EscapeInfo *escape,
                                        src_t *maximum) {
    const src_t *start = *src_addr;
    int ret = r_fn(scan_string)(src_addr, end, escape, maximum);
    dst_t *dst = *dst_addr;
    while (start < *src_addr) *dst++ = (dst_t)*start++;
    *dst_addr = dst;
    return ret;
}

#else
finline int uw_fn(decode_str_copy_loop4)(dst_t **dst_addr, const src_t **src_addr, const src_t *src_end,
                                         EscapeInfo *escapeval_addr, vec_a *maxvec_addr) {
    int ret;
    //
    vec4_a vec;
    anymask_t check_mask[4];
    anymask_t check_mask_total;
    //
    r_fn(_decode_str_loop4_read_src_impl)(*src_addr, &vec, check_mask, &check_mask_total);
    dst_t *const dst = *dst_addr;
    cvt_to_dst(dst + 0 * READ_BATCH_COUNT, vec.x[0]);
    cvt_to_dst(dst + 1 * READ_BATCH_COUNT, vec.x[1]);
    cvt_to_dst(dst + 2 * READ_BATCH_COUNT, vec.x[2]);
    cvt_to_dst(dst + 3 * READ_BATCH_COUNT, vec.x[3]);
    usize moved_count = r_fn(_decode_str_loop4_decoder_impl)(
            src_addr, src_end, check_mask, check_mask_total, &ret, true, maxvec_addr, vec, escapeval_addr);
    *dst_addr += moved_count;
    return ret;
}

finline int uw_fn(decode_str_copy_loop)(dst_t **dst_addr, const src_t **src_addr, const src_t *src_end,
                                        EscapeInfo *escapeval_addr, vec_a *maxvec_addr) {
    int ret;
    //
    vec_a vec;
    anymask_t check_mask;
    //
    r_fn(_decode_str_loop_read_src_impl)(*src_addr, &vec, &check_mask);
    dst_t *const dst = *dst_addr;
    cvt_to_dst(*dst_addr, vec);
    usize moved_count = r_fn(_decode_str_loop_decoder_impl)(
            src_addr, src_end, check_mask, &ret, true, maxvec_addr, vec, escapeval_addr);
    *dst_addr += moved_count;
    return ret;
}

finline int uw_fn(decode_str_copy_trailing)(dst_t **dst_addr, const src_t **src_addr, const src_t *src_end,
                                            EscapeInfo *escape_info_addr, vec_a *maxvec_addr) {
    int ret;
    //
    vec_a vec;
    anymask_t check_mask;
    //
    r_fn(_decode_str_trailing_read_src_impl)(*src_addr, src_end, &vec, &check_mask);
#    if SSRJSON_SIMD_X64 && CTX_BITS == 256
    rw_fn(avx2_trailing_cvt)(*src_addr, src_end, *dst_addr);
#    else
    cvt_to_dst(*dst_addr, vec);
#    endif
    usize done_count = r_fn(_decode_str_trailing_decoder_impl)(
            src_addr, src_end, check_mask, &ret, false, maxvec_addr, vec, escape_info_addr);
    *dst_addr += done_count;
    //
    return ret;
}

#endif

#include "ctx/leave.h"
