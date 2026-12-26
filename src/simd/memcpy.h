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

#ifndef SSRJSON_MEMCPY_H
#define SSRJSON_MEMCPY_H

#include "ssrjson.h"
#include "vec.h"

// provide inline version of memcpy.
#if SSRJSON_SCALAR
#    define ssrjson_memcpy memcpy
#    define ssrjson_memcpy_prealigned memcpy
#    define SSRJSON_MEMCPY_SIMD_SIZE 16
#elif __AVX512F__
#    define ssrjson_memcpy(_d, _s, _size) ssrjson_memcpy_simd((_d), (_s), (_size), 512, false)
#    define ssrjson_memcpy_prealigned(_d, _s, _size) ssrjson_memcpy_simd((_d), (_s), (_size), 512, true)
#    define SSRJSON_MEMCPY_SIMD_SIZE 64
#elif __AVX__
#    define ssrjson_memcpy(_d, _s, _size) ssrjson_memcpy_simd((_d), (_s), (_size), 256, false)
#    define ssrjson_memcpy_prealigned(_d, _s, _size) ssrjson_memcpy_simd((_d), (_s), (_size), 256, true)
#    define SSRJSON_MEMCPY_SIMD_SIZE 32
#else
#    define ssrjson_memcpy(_d, _s, _size) ssrjson_memcpy_simd((_d), (_s), (_size), 128, false)
#    define ssrjson_memcpy_prealigned(_d, _s, _size) ssrjson_memcpy_simd((_d), (_s), (_size), 128, true)
#    define SSRJSON_MEMCPY_SIMD_SIZE 16
#endif
// use libc memcpy if need noinline version.
#define ssrjson_memcpy_noinline memcpy

#if !SSRJSON_SCALAR
force_inline void power2_check(usize cnt) { assume((cnt & (cnt - 1)) == 0); }

force_inline void small_check(usize cnt) { assume(cnt <= 128); }

force_inline void __ssrjson_memcpy(u8 **restrict dest_addr, const u8 **restrict src_addr,
                                   ssrjson_compiletime usize n_bytes) {
    memcpy((void *)*dest_addr, (const void *)*src_addr, n_bytes);
    *dest_addr += n_bytes;
    *src_addr += n_bytes;
}

force_inline void ssrjson_memcpy_aligned_all_power2(void *restrict dest, const void *restrict src,
                                                    ssrjson_compiletime usize n_bytes) {
#    define COPY_ALIGNED(_bits)                       \
        {                                             \
            register vec_u8_##_bits##_a __tmp;        \
            __tmp = *(const vec_u8_##_bits##_a *)src; \
            *(vec_u8_##_bits##_a *)dest = __tmp;      \
            break;                                    \
        }

    switch (ssrjson_consteval(n_bytes)) {
        case 1:
            COPY_ALIGNED(8);
        case 2:
            COPY_ALIGNED(16);
        case 4:
            COPY_ALIGNED(32);
        case 8:
            COPY_ALIGNED(64);
        case 16:
            COPY_ALIGNED(128);
        case 32:
            COPY_ALIGNED(256);
        case 64:
            COPY_ALIGNED(512);
        case 128:
            COPY_ALIGNED(1024);
        case 256:
            COPY_ALIGNED(2048);
        default: {
            ssrjson_unreachable();
        }
    }
#    undef COPY_ALIGNED
}

force_inline void ssrjson_memcpy_aligned_store_power2(void *restrict dest, const void *restrict src,
                                                      ssrjson_compiletime usize n_bytes) {
#    define COPY_TO_ALIGNED_DST(_bits)                                      \
        {                                                                   \
            register vec_u8_##_bits##_a __tmp;                              \
            __tmp = (vec_u8_##_bits##_a)(*(const vec_u8_##_bits##_u *)src); \
            *(vec_u8_##_bits##_a *)dest = __tmp;                            \
            break;                                                          \
        }

    switch (ssrjson_consteval(n_bytes)) {
        case 1:
            COPY_TO_ALIGNED_DST(8);
        case 2:
            COPY_TO_ALIGNED_DST(16);
        case 4:
            COPY_TO_ALIGNED_DST(32);
        case 8:
            COPY_TO_ALIGNED_DST(64);
        case 16:
            COPY_TO_ALIGNED_DST(128);
        case 32:
            COPY_TO_ALIGNED_DST(256);
        case 64:
            COPY_TO_ALIGNED_DST(512);
        case 128:
            COPY_TO_ALIGNED_DST(1024);
        case 256:
            COPY_TO_ALIGNED_DST(2048);
        default: {
            ssrjson_unreachable();
        }
    }
#    undef COPY_TO_ALIGNED_DST
}

force_inline void __ssrjson_memcpy_aligned_store_power2(u8 **restrict dest_addr, const u8 **restrict src_addr,
                                                        usize n_bytes) {
    ssrjson_memcpy_aligned_store_power2(*dest_addr, *src_addr, n_bytes);
    *dest_addr += n_bytes;
    *src_addr += n_bytes;
}

force_inline void __ssrjson_short_memcpy_small_first(u8 **restrict dest_addr, const u8 **restrict src_addr,
                                                     usize n_bytes, ssrjson_compiletime usize size_less_than) {
    power2_check(size_less_than);
    small_check(size_less_than);
    assume(n_bytes < size_less_than);
    if (size_less_than >= 2 && (n_bytes & 1)) __ssrjson_memcpy(dest_addr, src_addr, 1);
    if (size_less_than >= 4 && (n_bytes & 2)) __ssrjson_memcpy(dest_addr, src_addr, 2);
    if (size_less_than >= 8 && (n_bytes & 4)) __ssrjson_memcpy(dest_addr, src_addr, 4);
    if (size_less_than >= 16 && (n_bytes & 8)) __ssrjson_memcpy(dest_addr, src_addr, 8);
    if (size_less_than >= 32 && (n_bytes & 16)) __ssrjson_memcpy(dest_addr, src_addr, 16);
    if (size_less_than >= 64 && (n_bytes & 32)) __ssrjson_memcpy(dest_addr, src_addr, 32);
    if (size_less_than >= 128 && (n_bytes & 64)) __ssrjson_memcpy(dest_addr, src_addr, 64);
}

force_inline void __ssrjson_short_memcpy_small_first_aligned_store(u8 **restrict dest_addr,
                                                                   const u8 **restrict src_addr, usize n_bytes,
                                                                   ssrjson_compiletime usize size_less_than) {
    power2_check(size_less_than);
    small_check(size_less_than);
    assume(n_bytes < size_less_than);
    if (size_less_than >= 2 && (n_bytes & 1)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 1);
    if (size_less_than >= 4 && (n_bytes & 2)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 2);
    if (size_less_than >= 8 && (n_bytes & 4)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 4);
    if (size_less_than >= 16 && (n_bytes & 8)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 8);
    if (size_less_than >= 32 && (n_bytes & 16)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 16);
    if (size_less_than >= 64 && (n_bytes & 32)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 32);
    if (size_less_than >= 128 && (n_bytes & 64)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 64);
}

force_inline void __ssrjson_short_memcpy_large_first(u8 **restrict dest_addr, const u8 **restrict src_addr,
                                                     usize n_bytes, ssrjson_compiletime usize size_less_than) {
    power2_check(size_less_than);
    small_check(size_less_than);
    assume(n_bytes < size_less_than);
    if (size_less_than >= 128 && (n_bytes & 64)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 64);
    if (size_less_than >= 64 && (n_bytes & 32)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 32);
    if (size_less_than >= 32 && (n_bytes & 16)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 16);
    if (size_less_than >= 16 && (n_bytes & 8)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 8);
    if (size_less_than >= 8 && (n_bytes & 4)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 4);
    if (size_less_than >= 4 && (n_bytes & 2)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 2);
    if (size_less_than >= 2 && (n_bytes & 1)) __ssrjson_memcpy_aligned_store_power2(dest_addr, src_addr, 1);
}

force_inline void ssrjson_memcpy_simd(void *restrict dest, const void *restrict src, usize n_bytes,
                                      usize per_cpy_bitsize, ssrjson_compiletime bool prealigned) {
    const usize per_cpy_bytesize = per_cpy_bitsize / 8;
    assert(per_cpy_bytesize && ((per_cpy_bytesize - 1) & per_cpy_bytesize) == 0);
    u8 *d = (u8 *)dest;
    uptr d_int = (uptr)d;
    const u8 *s = (const u8 *)src;
    uptr s_int = (uptr)s;
    usize n = n_bytes;

    // align dest
    if (d_int & (per_cpy_bytesize - 1)) {
        usize tmp = per_cpy_bytesize - (d_int & (per_cpy_bytesize - 1));
        if (tmp >= n) {
            __ssrjson_short_memcpy_small_first(&d, &s, n, per_cpy_bytesize);
            return;
        }
        usize nh = tmp;
        __ssrjson_short_memcpy_small_first_aligned_store(&d, &s, nh, per_cpy_bytesize);
        s_int += nh;
        n -= nh;
    }

    if (ssrjson_consteval(!prealigned) && (s_int & (per_cpy_bytesize - 1))) { // src is not aligned
        // unroll 4
        while (n >= 4 * per_cpy_bytesize) {
            ssrjson_memcpy_aligned_store_power2(d, s, 4 * per_cpy_bytesize);
            s += 4 * per_cpy_bytesize;
            d += 4 * per_cpy_bytesize;
            n -= 4 * per_cpy_bytesize;
        }
        while (n >= per_cpy_bytesize) {
            ssrjson_memcpy_aligned_store_power2(d, s, per_cpy_bytesize);
            s += per_cpy_bytesize;
            d += per_cpy_bytesize;
            n -= per_cpy_bytesize;
        }
    } else { // or it IS aligned
        // unroll 4
        while (n >= 4 * per_cpy_bytesize) {
            ssrjson_memcpy_aligned_all_power2(d, s, 4 * per_cpy_bytesize);
            s += 4 * per_cpy_bytesize;
            d += 4 * per_cpy_bytesize;
            n -= 4 * per_cpy_bytesize;
        }
        while (n >= per_cpy_bytesize) {
            ssrjson_memcpy_aligned_all_power2(d, s, per_cpy_bytesize);
            s += per_cpy_bytesize;
            d += per_cpy_bytesize;
            n -= per_cpy_bytesize;
        }
    }
    if (n) __ssrjson_short_memcpy_large_first(&d, &s, n, per_cpy_bytesize);
}

#endif
#endif // SSRJSON_MEMCPY_H
