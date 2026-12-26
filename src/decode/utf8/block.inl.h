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
#    ifndef CTX_W
#        include "decode/shared.h"
#        include "shared.h"
#        include "simd128.h"
#        define CTX_W 1
#    endif
#endif

#ifndef CTX_W
#    error "CTX_W is not defined"
#endif

#include "ctx/enter.h"

#define UTF8_MIN_SCALAR_BUDGET 32
#define UTF8_MAX_SCALAR_BUDGET 256

#if CTX_W == 1
#    define cvt_ascii_to_dst cvt_to_dst_u8_u8_128
#    define UTF8_PROMOTE_ABOVE 0xc3
#elif CTX_W == 2
#    define cvt_ascii_to_dst cvt_to_dst_u8_u16_128
#    define UTF8_PROMOTE_ABOVE 0xef
#else
#    define cvt_ascii_to_dst cvt_to_dst_u8_u32_128
#endif

finline int w_fn(dec_utf8_block_scalar)(dst_t **dst_addr, const u8 **src_addr, const u8 *src_end, bool *is_ascii_addr,
                                        const u8 *limit) {
    const u8 *src = *src_addr;
    dst_t *dst = *dst_addr;
    int ret;

    while (1) {
        u8 c;
        u32 uni, tmp;
        const u8 *run_start;
        while (src < limit && likely(!char_is_ascii_stop(*src))) { *dst++ = (dst_t)*src++; }
        if (src >= limit) {
            ret = DECODE_LOOPSTATE_CONTINUE;
            goto done;
        }
        c = *src;
        if (c < 0x80) {
            if (c == CH_QUOTE) {
                ret = DECODE_LOOPSTATE_END;
                goto done;
            }
            if (c == CH_SLASH) {
                ret = DECODE_LOOPSTATE_ESCAPE;
                goto done;
            }
            if (src >= src_end) {
                PyErr_SetString(JsonDecodeError, "Unexpected end of string");
            } else {
                PyErr_SetString(JsonDecodeError, "Invalid control character in string");
            }
            ret = DECODE_LOOPSTATE_INVALID;
            goto done;
        }
        /* Source padding terminates unbounded runs. */
        run_start = src;
        uni = byte_load_4(src);
#if CTX_W == 1
        while (utf8_is_seq_2(uni)) {
            u16 u = to_b2_unicode(uni);
            if (unlikely(u >= 0x100)) break;
            *dst++ = (dst_t)u;
            src += 2;
            uni = byte_load_4(src);
        }
        if (src != run_start) {
            *is_ascii_addr = false;
            continue;
        }
#elif CTX_W == 2
        while (utf8_is_seq_3(uni, tmp)) {
            *dst++ = (dst_t)to_b3_unicode(uni);
            src += 3;
            uni = byte_load_4(src);
        }
        if (!(uni & 0x80)) continue;
        while (utf8_is_seq_2(uni)) {
            *dst++ = (dst_t)to_b2_unicode(uni);
            src += 2;
            uni = byte_load_4(src);
        }
        if (src != run_start) continue;
#else
        while (utf8_is_seq_4(uni, tmp)) {
            *dst++ = to_b4_unicode(uni);
            src += 4;
            uni = byte_load_4(src);
        }
        if (!(uni & 0x80)) continue;
        while (utf8_is_seq_3(uni, tmp)) {
            *dst++ = to_b3_unicode(uni);
            src += 3;
            uni = byte_load_4(src);
        }
        if (!(uni & 0x80)) continue;
        while (utf8_is_seq_2(uni)) {
            *dst++ = to_b2_unicode(uni);
            src += 2;
            uni = byte_load_4(src);
        }
        if (src != run_start) continue;
#endif
#if CTX_W != 4
#    if CTX_W == 1
        if (likely(utf8_is_seq_2(uni) || utf8_is_seq_3(uni, tmp) || utf8_is_seq_4(uni, tmp)))
#    else
        if (likely(utf8_is_seq_4(uni, tmp)))
#    endif
        {
            ret = DECODE_LOOPSTATE_PROMOTE;
            goto done;
        }
#endif
        utf8_set_seq_error(src, src_end);
        ret = DECODE_LOOPSTATE_INVALID;
        goto done;
    }

done:;
    *src_addr = src;
    *dst_addr = dst;
    return ret;
}

/* Requires padded source and destination buffers. */
finline int w_fn(dec_utf8_block)(dst_t **dst_addr, const u8 **src_addr, const u8 *src_end, bool *is_ascii_addr) {
#if SSRJSON_SCALAR
    return w_fn(dec_utf8_block_scalar)(dst_addr, src_addr, src_end, is_ascii_addr, src_end + 1);
#else
    const u8 *src = *src_addr;
    dst_t *dst = *dst_addr;
    /* Adapt scalar budget to mixed input. */
    usize budget = UTF8_MIN_SCALAR_BUDGET;

    while (1) {
        vec_u8_128_a in = *(const vec_u8_128_u *)src;

        if (unlikely(utf8_has_stop_128(in))) break;

        if (utf8_all_ascii_128(in)) {
            cvt_ascii_to_dst(dst, in);
            dst += 16;
            src += 16;
            continue;
        }

#    if CTX_W != 4
        if (unlikely(utf8_any_byte_above_128(in, UTF8_PROMOTE_ABOVE))) break;
#    endif
#    if CTX_W == 1
        *is_ascii_addr = false;
#    endif

        utf8_eocp_t eocp = utf8_end_of_cp_bitmask_128(in, src[16]);

        {
            if ((eocp & UTF8_EOCP_ALL) == UTF8_EOCP_SEQ2X8) {
                const vec_u8_128_a sh = UTF8_SHUF_SWAP2;
                vec_u16_128_a composed = utf8_compose_upto2_128(shuffle_128(in, sh));
                if (unlikely(utf8_seq2x8_has_error_128(in))) goto invalid_block;
#    if CTX_W == 1
                *(vec_u8_64_u *)dst = cvt_u16_to_u8_128(composed);
#    elif CTX_W == 2
                *(vec_u16_128_u *)dst = composed;
#    else
                cvt_to_dst_u16_u32_128(dst, composed);
#    endif
                dst += 8;
                src += 16;
                budget = UTF8_MIN_SCALAR_BUDGET;
                continue;
            }
#    if CTX_W == 4
            if ((eocp & UTF8_EOCP_ALL) == UTF8_EOCP_SEQ4X4) {
                const vec_u8_128_a sh = UTF8_SHUF_REV4;
                vec_u32_128_a composed = utf8_compose_4_128(shuffle_128(in, sh));
                if (unlikely(utf8_seq4x4_has_error_128(in, composed))) goto invalid_block;
                *(vec_u32_128_u *)dst = composed;
                dst += 4;
                src += 16;
                budget = UTF8_MIN_SCALAR_BUDGET;
                continue;
            }
#    endif
#    if CTX_W != 1
            if ((eocp & UTF8_EOCP_LOW12) == UTF8_EOCP_SEQ3X4) {
                const vec_u8_128_a sh = UTF8_SHUF_REV3;
                vec_u32_128_a composed = utf8_compose_upto3_128(shuffle_128(in, sh));
                if (unlikely(utf8_seq3x4_has_error_128(in, composed))) goto invalid_block;
#        if CTX_W == 2
                *(vec_u16_64_u *)dst = cvt_u32_to_u16_128(composed);
#        else
                *(vec_u32_128_u *)dst = composed;
#        endif
                dst += 4;
                src += 12;
                budget = UTF8_MIN_SCALAR_BUDGET;
                continue;
            }
#    endif
#    if CTX_W != 4 && SSRJSON_SIMD_X64
            if (__builtin_popcount(get_bitmask_from_u8_128(in)) >= 12 && !utf8_any_byte_above_128(in, 0xdf)) {
                /* Validate before indexing the shuffle table. */
                u32 m12;
                u8 idx;
                vec_u16_128_a composed;
                if (unlikely(utf8_block_has_error_128(in))) goto invalid_block;
                m12 = eocp & 0xfff;
                idx = Utf8ToUcsIndex[m12][0];
                /* Six code points fit twelve bytes. */
                assert(idx < 64);
                composed = utf8_compose_upto2_128(shuffle_128(in, *(const vec_u8_128_u *)Utf8ToUcsShuffle[idx]));
#        if CTX_W == 1
                *(vec_u8_64_u *)dst = cvt_u16_to_u8_128(composed);
#        else
                *(vec_u16_128_u *)dst = composed;
#        endif
                dst += 6;
                src += Utf8ToUcsIndex[m12][1];
                budget = UTF8_MIN_SCALAR_BUDGET;
                continue;
            }
#    endif
        }

        {
            int ret = w_fn(dec_utf8_block_scalar)(&dst, &src, src_end, is_ascii_addr, src + budget);
            if (budget < UTF8_MAX_SCALAR_BUDGET) budget *= 2;
            if (ret != DECODE_LOOPSTATE_CONTINUE) {
                *src_addr = src;
                *dst_addr = dst;
                return ret;
            }
        }
    }

    *src_addr = src;
    *dst_addr = dst;
    return w_fn(dec_utf8_block_scalar)(dst_addr, src_addr, src_end, is_ascii_addr, src_end + 1);

invalid_block:;
    PyErr_SetString(JsonDecodeError, "Invalid UTF-8 encoding in string");
    *src_addr = src;
    *dst_addr = dst;
    return DECODE_LOOPSTATE_INVALID;
#endif
}

#undef UTF8_MIN_SCALAR_BUDGET
#undef UTF8_MAX_SCALAR_BUDGET
#undef cvt_ascii_to_dst
#ifdef UTF8_PROMOTE_ABOVE
#    undef UTF8_PROMOTE_ABOVE
#endif

#include "ctx/leave.h"
