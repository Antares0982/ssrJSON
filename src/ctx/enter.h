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

/*
 * Unified template compile-context entry header.
 *
 * Caller (wrapper .h) defines any subset of input axis macros:
 *   CTX_BITS : 0 (scalar), 128, 256, 512
 *   CTX_R    : 1, 2, 4           (source element byte width -> src_t)
 *   CTX_W    : 1, 2, 4           (destination element byte width -> dst_t)
 *   CTX_U    : 0, 1, 2, 4        (Python string kind: ascii, ucs1, ucs2, ucs4)
 *   CTX_I    : 0, 2, 4           (indent width: i0, i2, i4)
 *
 * Canonical mangling suffix order: <r>_<u>_<w>_<i>_<bits> (omitting unused axes).
 * Must be paired with #include "ctx/leave.h".
 */

#ifdef SSRJSON_CTX_ACTIVE
#    error "Nested ctx/enter.h without matching ctx/leave.h"
#endif
#define SSRJSON_CTX_ACTIVE

/* ---- Axis S: CTX_BITS ---- */
#ifdef CTX_BITS
#    if CTX_BITS == 0
#        define CTX_BITS_TAG scalar
#    elif CTX_BITS == 128
#        define CTX_BITS_TAG 128
#    elif CTX_BITS == 256
#        define CTX_BITS_TAG 256
#    elif CTX_BITS == 512
#        define CTX_BITS_TAG 512
#    else
#        error "CTX_BITS must be 0, 128, 256, or 512"
#    endif
#    define s_fn(fn) cat2(fn, CTX_BITS_TAG)
#endif

/* ---- Axis R: CTX_R ---- */
#ifdef CTX_R
#    if CTX_R == 1
#        define READ_BIT_SIZE 8
#        define READ_BIT_SIZEx2 16
#        define READ_BIT_SIZEx4 32
#        define READ_BIT_SIZEx8 64
#        define AVX512BITMASK_SIZE 64
#        define SRC_CAP U8
#    elif CTX_R == 2
#        define READ_BIT_SIZE 16
#        define READ_BIT_SIZEx2 32
#        define READ_BIT_SIZEx4 64
#        define READ_BIT_SIZEx8 128
#        define AVX512BITMASK_SIZE 32
#        define SRC_CAP U16
#    elif CTX_R == 4
#        define READ_BIT_SIZE 32
#        define READ_BIT_SIZEx2 64
#        define READ_BIT_SIZEx4 128
#        define READ_BIT_SIZEx8 256
#        define AVX512BITMASK_SIZE 16
#        define SRC_CAP U32
#    else
#        error "CTX_R must be 1, 2, or 4"
#    endif
#    define src_t paste2(u, READ_BIT_SIZE)
#    define avx512_bitmask_t paste2(u, AVX512BITMASK_SIZE)
#    define r_fn(fn) cat2(fn, src_t)
#endif

/* ---- Axis W: CTX_W ---- */
#ifdef CTX_W
#    if CTX_W == 1
#        define WRITE_BIT_SIZE 8
#        define DST_CAP U8
#        define dst_view dst_u8
#    elif CTX_W == 2
#        define WRITE_BIT_SIZE 16
#        define DST_CAP U16
#        define dst_view dst_u16
#    elif CTX_W == 4
#        define WRITE_BIT_SIZE 32
#        define DST_CAP U32
#        define dst_view dst_u32
#    else
#        error "CTX_W must be 1, 2, or 4"
#    endif
#    define dst_t paste2(u, WRITE_BIT_SIZE)
#    define w_fn(fn) cat2(fn, dst_t)
#    define ControlEscapeTable paste2(ControlEscapeTable, DST_CAP)
#endif

/* ---- Axis U: CTX_U ---- */
#ifdef CTX_U
#    if CTX_U == 0
#        define CTX_U_TAG ascii
#    elif CTX_U == 1
#        define CTX_U_TAG ucs1
#    elif CTX_U == 2
#        define CTX_U_TAG ucs2
#    elif CTX_U == 4
#        define CTX_U_TAG ucs4
#    else
#        error "CTX_U must be 0, 1, 2, or 4"
#    endif
#    define u_fn(fn) cat2(fn, CTX_U_TAG)
#endif

/* ---- Axis I: CTX_I ---- */
#ifdef CTX_I
#    if CTX_I == 0
#        define CTX_I_TAG i0
#    elif CTX_I == 2
#        define CTX_I_TAG i2
#    elif CTX_I == 4
#        define CTX_I_TAG i4
#    else
#        error "CTX_I must be 0, 2, or 4"
#    endif
#    define i_fn(fn) cat2(fn, CTX_I_TAG)
#endif

/* ---- Combined Manglers (suffix order: <r>_<u>_<w>_<i>_<bits>) ---- */
#if defined(CTX_R) && defined(CTX_W)
#    define rw_fn(fn) cat3(fn, src_t, dst_t)
#endif

#if defined(CTX_U) && defined(CTX_W)
#    define uw_fn(fn) cat3(fn, CTX_U_TAG, dst_t)
#endif

#if defined(CTX_W) && defined(CTX_I)
#    define iw_fn(fn) cat3(fn, dst_t, CTX_I_TAG)
#endif

#if defined(CTX_U) && defined(CTX_I)
#    define iu_fn(fn) cat3(fn, CTX_U_TAG, CTX_I_TAG)
#endif

#if defined(CTX_R) && defined(CTX_W) && defined(CTX_I)
#    define irw_fn(fn) cat4(fn, src_t, dst_t, CTX_I_TAG)
#endif

#if defined(CTX_BITS) && defined(CTX_R)
#    define sr_fn(fn) cat3(fn, src_t, CTX_BITS_TAG)
#    if CTX_BITS > 0
#        define READ_BATCH_COUNT (CTX_BITS / 8 / sizeof(src_t))
#        define vec_a cat4(vec, src_t, CTX_BITS, a)
#        define vec_u cat4(vec, src_t, CTX_BITS, u)
#        define vec2_a cat4(vec2, src_t, CTX_BITS, a)
#        define vec4_a cat4(vec4, src_t, CTX_BITS, a)
#        define CheckerMasks paste4(CheckerMasks, SRC_CAP, x, CTX_BITS)
#    endif
#endif

#if defined(CTX_BITS) && defined(CTX_U)
#    define su_fn(fn) cat3(fn, CTX_U_TAG, CTX_BITS_TAG)
#endif

#if defined(CTX_BITS) && defined(CTX_R) && defined(CTX_W)
#    define srw_fn(fn) cat4(fn, src_t, dst_t, CTX_BITS_TAG)
#endif
