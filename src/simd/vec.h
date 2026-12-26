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

#ifndef SSRJSON_SIMD_VECTOR_TYPES_H
#define SSRJSON_SIMD_VECTOR_TYPES_H
#include "ssrjson.h"
#if !SSRJSON_SCALAR

/*
 * Common SIMD vector types: vec_<elem>_<bits>_{a|u}
 *   - element count = (bits / 8) / sizeof(elem)
 *   - _a suffix: vector-aligned, align == bits / 8
 *   - _u suffix: element-aligned, align == sizeof(elem)
 */
#    if SSRJSON_SIMD_NEON
#        include <arm_neon.h>
#    endif

/* 8-bit and 16-bit byte vectors (used by inline memcpy). */
typedef u8 vec_u8_8_a __attribute__((__vector_size__(1), __aligned__(1)));
typedef u8 vec_u8_8_u __attribute__((__vector_size__(1), __aligned__(1)));
typedef u8 vec_u8_16_a __attribute__((__vector_size__(2), __aligned__(2)));
typedef u8 vec_u8_16_u __attribute__((__vector_size__(2), __aligned__(1)));

/* 32-bit vectors. */
typedef u8 vec_u8_32_a __attribute__((__vector_size__(4), __aligned__(4)));
typedef u8 vec_u8_32_u __attribute__((__vector_size__(4), __aligned__(1)));
typedef u16 vec_u16_32_a __attribute__((__vector_size__(4), __aligned__(4)));
typedef u16 vec_u16_32_u __attribute__((__vector_size__(4), __aligned__(2)));
typedef u32 vec_u32_32_a __attribute__((__vector_size__(4), __aligned__(4)));
typedef u32 vec_u32_32_u __attribute__((__vector_size__(4), __aligned__(4)));

/* 64-bit and 128-bit vectors. */
#    if SSRJSON_SIMD_NEON
typedef uint8x8_t vec_u8_64_a;
typedef u8 vec_u8_64_u __attribute__((__vector_size__(8), __aligned__(1)));
typedef uint16x4_t vec_u16_64_a;
typedef u16 vec_u16_64_u __attribute__((__vector_size__(8), __aligned__(2)));
typedef uint32x2_t vec_u32_64_a;
typedef u32 vec_u32_64_u __attribute__((__vector_size__(8), __aligned__(4)));
typedef uint8x16_t vec_u8_128_a;
typedef u8 vec_u8_128_u __attribute__((__vector_size__(16), __aligned__(1)));
typedef uint16x8_t vec_u16_128_a;
typedef u16 vec_u16_128_u __attribute__((__vector_size__(16), __aligned__(2)));
typedef uint32x4_t vec_u32_128_a;
typedef u32 vec_u32_128_u __attribute__((__vector_size__(16), __aligned__(4)));
#    else
typedef u8 vec_u8_64_a __attribute__((__vector_size__(8), __aligned__(8)));
typedef u8 vec_u8_64_u __attribute__((__vector_size__(8), __aligned__(1)));
typedef u16 vec_u16_64_a __attribute__((__vector_size__(8), __aligned__(8)));
typedef u16 vec_u16_64_u __attribute__((__vector_size__(8), __aligned__(2)));
typedef u32 vec_u32_64_a __attribute__((__vector_size__(8), __aligned__(8)));
typedef u32 vec_u32_64_u __attribute__((__vector_size__(8), __aligned__(4)));
typedef u8 vec_u8_128_a __attribute__((__vector_size__(16), __aligned__(16)));
typedef u8 vec_u8_128_u __attribute__((__vector_size__(16), __aligned__(1)));
typedef u16 vec_u16_128_a __attribute__((__vector_size__(16), __aligned__(16)));
typedef u16 vec_u16_128_u __attribute__((__vector_size__(16), __aligned__(2)));
typedef u32 vec_u32_128_a __attribute__((__vector_size__(16), __aligned__(16)));
typedef u32 vec_u32_128_u __attribute__((__vector_size__(16), __aligned__(4)));
#    endif

/* 256-bit, 512-bit, 1024-bit, and 2048-bit vectors. */
typedef u8 vec_u8_256_a __attribute__((__vector_size__(32), __aligned__(32)));
typedef u8 vec_u8_256_u __attribute__((__vector_size__(32), __aligned__(1)));
typedef u16 vec_u16_256_a __attribute__((__vector_size__(32), __aligned__(32)));
typedef u16 vec_u16_256_u __attribute__((__vector_size__(32), __aligned__(2)));
typedef u32 vec_u32_256_a __attribute__((__vector_size__(32), __aligned__(32)));
typedef u32 vec_u32_256_u __attribute__((__vector_size__(32), __aligned__(4)));

typedef u8 vec_u8_512_a __attribute__((__vector_size__(64), __aligned__(64)));
typedef u8 vec_u8_512_u __attribute__((__vector_size__(64), __aligned__(1)));
typedef u16 vec_u16_512_a __attribute__((__vector_size__(64), __aligned__(64)));
typedef u16 vec_u16_512_u __attribute__((__vector_size__(64), __aligned__(2)));
typedef u32 vec_u32_512_a __attribute__((__vector_size__(64), __aligned__(64)));
typedef u32 vec_u32_512_u __attribute__((__vector_size__(64), __aligned__(4)));

typedef u8 vec_u8_1024_a __attribute__((__vector_size__(128), __aligned__(128)));
typedef u8 vec_u8_1024_u __attribute__((__vector_size__(128), __aligned__(1)));
typedef u16 vec_u16_1024_a __attribute__((__vector_size__(128), __aligned__(128)));
typedef u16 vec_u16_1024_u __attribute__((__vector_size__(128), __aligned__(2)));
typedef u32 vec_u32_1024_a __attribute__((__vector_size__(128), __aligned__(128)));
typedef u32 vec_u32_1024_u __attribute__((__vector_size__(128), __aligned__(4)));

typedef u8 vec_u8_2048_a __attribute__((__vector_size__(256), __aligned__(256)));
typedef u8 vec_u8_2048_u __attribute__((__vector_size__(256), __aligned__(1)));
typedef u16 vec_u16_2048_a __attribute__((__vector_size__(256), __aligned__(256)));
typedef u16 vec_u16_2048_u __attribute__((__vector_size__(256), __aligned__(2)));
typedef u32 vec_u32_2048_a __attribute__((__vector_size__(256), __aligned__(256)));
typedef u32 vec_u32_2048_u __attribute__((__vector_size__(256), __aligned__(4)));

/* Multi-register union vectors (vector-aligned). */
typedef union {
    vec_u8_128_a x[2];
    vec_u8_256_a y;
} vec2_u8_128_a;

typedef union {
    vec_u16_128_a x[2];
    vec_u16_256_a y;
} vec2_u16_128_a;

typedef union {
    vec_u32_128_a x[2];
    vec_u32_256_a y;
} vec2_u32_128_a;

typedef union {
    vec_u8_128_a x[4];
    vec_u8_256_a y[2];
    vec_u8_512_a z;
} vec4_u8_128_a;

typedef union {
    vec_u16_128_a x[4];
    vec_u16_256_a y[2];
    vec_u16_512_a z;
} vec4_u16_128_a;

typedef union {
    vec_u32_128_a x[4];
    vec_u32_256_a y[2];
    vec_u32_512_a z;
} vec4_u32_128_a;

typedef union {
    vec_u8_256_a x[2];
    vec_u8_512_a y;
} vec2_u8_256_a;

typedef union {
    vec_u16_256_a x[2];
    vec_u16_512_a y;
} vec2_u16_256_a;

typedef union {
    vec_u32_256_a x[2];
    vec_u32_512_a y;
} vec2_u32_256_a;

typedef union {
    vec_u8_256_a x[4];
    vec_u8_512_a y[2];
    vec_u8_1024_a z;
} vec4_u8_256_a;

typedef union {
    vec_u16_256_a x[4];
    vec_u16_512_a y[2];
    vec_u16_1024_a z;
} vec4_u16_256_a;

typedef union {
    vec_u32_256_a x[4];
    vec_u32_512_a y[2];
    vec_u32_1024_a z;
} vec4_u32_256_a;

typedef union {
    vec_u8_512_a x[2];
    vec_u8_1024_a y;
} vec2_u8_512_a;

typedef union {
    vec_u16_512_a x[2];
    vec_u16_1024_a y;
} vec2_u16_512_a;

typedef union {
    vec_u32_512_a x[2];
    vec_u32_1024_a y;
} vec2_u32_512_a;

typedef union {
    vec_u8_512_a x[4];
    vec_u8_1024_a y[2];
    vec_u8_2048_a z;
} vec4_u8_512_a;

typedef union {
    vec_u16_512_a x[4];
    vec_u16_1024_a y[2];
    vec_u16_2048_a z;
} vec4_u16_512_a;

typedef union {
    vec_u32_512_a x[4];
    vec_u32_1024_a y[2];
    vec_u32_2048_a z;
} vec4_u32_512_a;

#endif
#endif // SSRJSON_SIMD_VECTOR_TYPES_H
