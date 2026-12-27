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

#ifndef SSRJSON_SIMD_MEMCPY_H
#define SSRJSON_SIMD_MEMCPY_H

#include "ssrjson.h"

#if !SSRJSON_SCALAR && defined(__AVX512F__)
#    define SSRJSON_MEMCPY_SIMD_SIZE 64
#elif !SSRJSON_SCALAR && defined(__AVX__)
#    define SSRJSON_MEMCPY_SIMD_SIZE 32
#else
#    define SSRJSON_MEMCPY_SIMD_SIZE 16
#endif

#define raw_memcpy memcpy
#if SSRJSON_SCALAR
#    define fast_memcpy memcpy
#    define fast_memcpy_aligned memcpy
#else
#    define fast_memcpy(_d, _s, _size) memcpy_simd((_d), (_s), (_size), false)
// Source and destination have the same offset within a SIMD block.
#    define fast_memcpy_aligned(_d, _s, _size) memcpy_simd((_d), (_s), (_size), true)

finline void power2_check(usize cnt) { assume((cnt & (cnt - 1)) == 0); }

finline void small_check(usize cnt) { assume(cnt <= 128); }

finline void memcpy_step(u8 **restrict dest_addr, const u8 **restrict src_addr, ct_arg usize n_bytes) {
    memcpy(*dest_addr, *src_addr, n_bytes);
    *dest_addr += n_bytes;
    *src_addr += n_bytes;
}

// The four-block loop only guarantees one block of alignment. Inline memcpy
// groups adjacent stores when multiple stores share a 64-byte x86 cache line.
// With full cache-line stores, a vector assignment avoids extra spills.
// Single-lane blocks avoid lane widening for small copies on Apple Clang.
finline void memcpy_pow2(void *restrict dest, const void *restrict src, ct_arg usize n_bytes, ct_arg bool src_aligned) {
#    define COPY_CASE(_bytes, _elem)                                                                \
        case _bytes: {                                                                              \
            enum { alignment = min_of(_bytes, SSRJSON_MEMCPY_SIMD_SIZE) };                          \
            typedef _elem block_t __attribute__((__vector_size__(_bytes), __aligned__(alignment))); \
            typedef block_t unaligned_t __attribute__((__aligned__(1)));                            \
            if (ct_if(!src_aligned)) {                                                              \
                *(block_t *)dest = *(const unaligned_t *)src;                                       \
            } else if (_bytes > alignment && alignment < 64) {                                      \
                __builtin_memcpy_inline((block_t *)dest, (const block_t *)src, _bytes);             \
            } else {                                                                                \
                *(block_t *)dest = *(const block_t *)src;                                           \
            }                                                                                       \
            return;                                                                                 \
        }

    switch (ct_if(n_bytes)) {
        COPY_CASE(1, u8)
        COPY_CASE(2, u16)
        COPY_CASE(4, u32)
        COPY_CASE(8, u64)
        COPY_CASE(16, u64)
        COPY_CASE(32, u64)
        COPY_CASE(64, u64)
        COPY_CASE(128, u64)
        COPY_CASE(256, u64)
        default:
            unreachable();
    }
#    undef COPY_CASE
}

finline void memcpy_store_aligned_step(u8 **restrict dest_addr, const u8 **restrict src_addr, ct_arg usize n_bytes) {
    memcpy_pow2(*dest_addr, *src_addr, n_bytes, false);
    *dest_addr += n_bytes;
    *src_addr += n_bytes;
}

finline void memcpy_short_small_first(u8 **restrict dest_addr, const u8 **restrict src_addr, usize n_bytes,
                                      ct_arg usize size_less_than) {
    power2_check(size_less_than);
    small_check(size_less_than);
    assume(n_bytes < size_less_than);
    if (size_less_than >= 2 && (n_bytes & 1)) memcpy_step(dest_addr, src_addr, 1);
    if (size_less_than >= 4 && (n_bytes & 2)) memcpy_step(dest_addr, src_addr, 2);
    if (size_less_than >= 8 && (n_bytes & 4)) memcpy_step(dest_addr, src_addr, 4);
    if (size_less_than >= 16 && (n_bytes & 8)) memcpy_step(dest_addr, src_addr, 8);
    if (size_less_than >= 32 && (n_bytes & 16)) memcpy_step(dest_addr, src_addr, 16);
    if (size_less_than >= 64 && (n_bytes & 32)) memcpy_step(dest_addr, src_addr, 32);
    if (size_less_than >= 128 && (n_bytes & 64)) memcpy_step(dest_addr, src_addr, 64);
}

finline void memcpy_short_small_first_aligned(u8 **restrict dest_addr, const u8 **restrict src_addr, usize n_bytes,
                                              ct_arg usize size_less_than) {
    power2_check(size_less_than);
    small_check(size_less_than);
    assume(n_bytes < size_less_than);
    if (size_less_than >= 2 && (n_bytes & 1)) memcpy_store_aligned_step(dest_addr, src_addr, 1);
    if (size_less_than >= 4 && (n_bytes & 2)) memcpy_store_aligned_step(dest_addr, src_addr, 2);
    if (size_less_than >= 8 && (n_bytes & 4)) memcpy_store_aligned_step(dest_addr, src_addr, 4);
    if (size_less_than >= 16 && (n_bytes & 8)) memcpy_store_aligned_step(dest_addr, src_addr, 8);
    if (size_less_than >= 32 && (n_bytes & 16)) memcpy_store_aligned_step(dest_addr, src_addr, 16);
    if (size_less_than >= 64 && (n_bytes & 32)) memcpy_store_aligned_step(dest_addr, src_addr, 32);
    if (size_less_than >= 128 && (n_bytes & 64)) memcpy_store_aligned_step(dest_addr, src_addr, 64);
}

finline void memcpy_short_large_first(u8 **restrict dest_addr, const u8 **restrict src_addr, usize n_bytes,
                                      ct_arg usize size_less_than) {
    power2_check(size_less_than);
    small_check(size_less_than);
    assume(n_bytes < size_less_than);
    if (size_less_than >= 128 && (n_bytes & 64)) memcpy_store_aligned_step(dest_addr, src_addr, 64);
    if (size_less_than >= 64 && (n_bytes & 32)) memcpy_store_aligned_step(dest_addr, src_addr, 32);
    if (size_less_than >= 32 && (n_bytes & 16)) memcpy_store_aligned_step(dest_addr, src_addr, 16);
    if (size_less_than >= 16 && (n_bytes & 8)) memcpy_store_aligned_step(dest_addr, src_addr, 8);
    if (size_less_than >= 8 && (n_bytes & 4)) memcpy_store_aligned_step(dest_addr, src_addr, 4);
    if (size_less_than >= 4 && (n_bytes & 2)) memcpy_store_aligned_step(dest_addr, src_addr, 2);
    if (size_less_than >= 2 && (n_bytes & 1)) memcpy_store_aligned_step(dest_addr, src_addr, 1);
}

// Advance both pointers past the full blocks and return the tail length.
finline usize memcpy_blocks(u8 **restrict dest_addr, const u8 **restrict src_addr, usize n_bytes,
                            ct_arg bool src_aligned) {
    const usize block_bytes = SSRJSON_MEMCPY_SIMD_SIZE;
    while (n_bytes >= 4 * block_bytes) {
        memcpy_pow2(*dest_addr, *src_addr, 4 * block_bytes, src_aligned);
        *src_addr += 4 * block_bytes;
        *dest_addr += 4 * block_bytes;
        n_bytes -= 4 * block_bytes;
    }
    while (n_bytes >= block_bytes) {
        memcpy_pow2(*dest_addr, *src_addr, block_bytes, src_aligned);
        *src_addr += block_bytes;
        *dest_addr += block_bytes;
        n_bytes -= block_bytes;
    }
    return n_bytes;
}

finline void memcpy_simd(void *restrict dest, const void *restrict src, usize length, ct_arg bool same_alignment) {
    const usize block_bytes = SSRJSON_MEMCPY_SIMD_SIZE;
    u8 *d = (u8 *)dest;
    const u8 *s = (const u8 *)src;

    // Track source alignment independently of the individual prefix copies.
    uptr src_addr = (uptr)s;
    usize remaining = length;
    usize offset = (uptr)d & (block_bytes - 1);
    if (offset) {
        usize prefix = block_bytes - offset;
        if (remaining <= prefix) {
            memcpy_short_small_first(&d, &s, remaining, block_bytes);
            return;
        }
        memcpy_short_small_first_aligned(&d, &s, prefix, block_bytes);
        src_addr += prefix;
        remaining -= prefix;
    }

    if (ct_if(!same_alignment) && (src_addr & (block_bytes - 1))) {
        remaining = memcpy_blocks(&d, &s, remaining, false);
    } else {
        remaining = memcpy_blocks(&d, &s, remaining, true);
    }
    if (remaining) memcpy_short_large_first(&d, &s, remaining, block_bytes);
}

#endif
#endif // SSRJSON_SIMD_MEMCPY_H
