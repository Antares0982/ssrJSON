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
 * High-frequency SIMD primitive aliases for vector kernels.
 * Requires ctx/enter.h and CTX_BITS to be active.
 * Must be paired with #include "ctx/simd_leave.h" before #include "ctx/leave.h".
 */

#ifdef SSRJSON_CLANGD_CHECKING
#    ifndef SSRJSON_CTX_ACTIVE
#        include "simd/detect.h"
#        include "ssrjson.h"
#        define CTX_BITS 256
#        define CTX_R 1
#        define CTX_W 1
#        include "ctx/enter.h"
#    endif
#endif

#ifndef SSRJSON_CTX_ACTIVE
#    error "ctx/simd_enter.h requires ctx/enter.h"
#endif
#ifndef CTX_BITS
#    error "ctx/simd_enter.h requires CTX_BITS"
#endif
#ifdef SSRJSON_CTX_SIMD_ACTIVE
#    error "Nested ctx/simd_enter.h without matching ctx/simd_leave.h"
#endif
#define SSRJSON_CTX_SIMD_ACTIVE

#if CTX_BITS > 0
/* Width-only SIMD primitives */
#    define broadcast_u8 s_fn(broadcast_u8)
#    define broadcast_u16 s_fn(broadcast_u16)
#    define broadcast_u32 s_fn(broadcast_u32)
#    define setzero s_fn(setzero)
#    define cvt_u16_to_u32 s_fn(cvt_u16_to_u32)
#    define cvt_u8_to_u16 s_fn(cvt_u8_to_u16)
#    define cvt_u8_to_u32 s_fn(cvt_u8_to_u32)
#    define rshift_u16 s_fn(rshift_u16)
#    define rshift_u32 s_fn(rshift_u32)
#    define lshift_u16 s_fn(lshift_u16)
#    define lshift_u32 s_fn(lshift_u32)
#    define get_bitmask_from_u8 s_fn(get_bitmask_from_u8)
#    define testz s_fn(testz)

/* Width + reader SIMD primitives */
#    ifdef CTX_R
#        if !SSRJSON_SIMD_X64 || CTX_R == 4
#            define CHECK_ESCAPE_LT512_USE_SIGNED_SATURATED_MINUS 0
#        else
#            define CHECK_ESCAPE_LT512_USE_SIGNED_SATURATED_MINUS 1
#        endif

#        define get_bitmask_from sr_fn(get_bitmask_from)
#        define get_escape_mask sr_fn(get_escape_mask)
#        define escape_mask_to_bitmask sr_fn(escape_mask_to_bitmask)
#        define escape_mask_to_done_count sr_fn(escape_mask_to_done_count)
#        define escape_mask_to_done_count_no_eq0 sr_fn(escape_mask_to_done_count_no_eq0)
#        define escape_mask_to_done_count_track_max sr_fn(escape_mask_to_done_count_track_max)
#        define joined4_escape_mask_to_done_count sr_fn(joined4_escape_mask_to_done_count)
#        define joined4_escape_mask_to_done_count_track_max sr_fn(joined4_escape_mask_to_done_count_track_max)
#        define broadcast sr_fn(broadcast)
#        define unsigned_saturate_minus sr_fn(unsigned_saturate_minus)
#        define signed_cmplt sr_fn(signed_cmplt)
#        define signed_cmpgt sr_fn(signed_cmpgt)
#        define cmpeq sr_fn(cmpeq)
#        define get_escape_bitmask sr_fn(get_escape_bitmask)
#        define escape_bitmask_to_done_count sr_fn(escape_bitmask_to_done_count)
#        define escape_bitmask_to_done_count_track_max sr_fn(escape_bitmask_to_done_count_track_max)
#        define joined4_escape_bitmask_to_done_count sr_fn(joined4_escape_bitmask_to_done_count)
#        define joined4_escape_bitmask_to_done_count_track_max sr_fn(joined4_escape_bitmask_to_done_count_track_max)
#        define cmpeq_bitmask sr_fn(cmpeq_bitmask)
#        define cmpneq_bitmask sr_fn(cmpneq_bitmask)
#        define unsigned_cmple_bitmask sr_fn(unsigned_cmple_bitmask)
#        define unsigned_cmplt_bitmask sr_fn(unsigned_cmplt_bitmask)
#        define unsigned_cmpge_bitmask sr_fn(unsigned_cmpge_bitmask)
#        define unsigned_cmpgt_bitmask sr_fn(unsigned_cmpgt_bitmask)
#        define signed_cmpgt_bitmask sr_fn(signed_cmpgt_bitmask)
#        define get_high_mask sr_fn(get_high_mask)
#        define high_mask sr_fn(high_mask)
#        define get_low_mask sr_fn(get_low_mask)
#        define low_mask sr_fn(low_mask)
#        define maskz_loadu sr_fn(maskz_loadu)
#        define checkmax sr_fn(checkmax)
#        define unsigned_max sr_fn(unsigned_max)
#        define unsigned_max4 sr_fn(unsigned_max4)

#        if SSRJSON_SIMD_X64 && CTX_BITS == 512
#            define anymask_t avx512_bitmask_t
#            define get_escape_anymask get_escape_bitmask
#            define testz_escape_mask(_x_) ((_x_) == 0)
#            define escape_anymask_to_done_count escape_bitmask_to_done_count
#            define escape_anymask_to_done_count_no_eq0 escape_bitmask_to_done_count
#            define escape_anymask_to_done_count_track_max escape_bitmask_to_done_count_track_max
#            define joined4_escape_anymask_to_done_count joined4_escape_bitmask_to_done_count
#            define joined4_escape_anymask_to_done_count_track_max joined4_escape_bitmask_to_done_count_track_max
#        elif SSRJSON_SIMD_X64
#            define anymask_t vec_a
#            define get_escape_anymask get_escape_mask
#            define testz_escape_mask testz
#            define escape_anymask_to_done_count escape_mask_to_done_count
#            define escape_anymask_to_done_count_no_eq0 escape_mask_to_done_count_no_eq0
#            define escape_anymask_to_done_count_track_max escape_mask_to_done_count_track_max
#            define joined4_escape_anymask_to_done_count joined4_escape_mask_to_done_count
#            define joined4_escape_anymask_to_done_count_track_max joined4_escape_mask_to_done_count_track_max
#        elif SSRJSON_SIMD_NEON
#            define anymask_t vec_a
#            define get_escape_anymask get_escape_mask
#            define testz_escape_mask testz
#            define escape_anymask_to_done_count escape_mask_to_done_count
#            define escape_anymask_to_done_count_no_eq0 escape_mask_to_done_count
#            define escape_anymask_to_done_count_track_max escape_mask_to_done_count_track_max
#            define joined4_escape_anymask_to_done_count joined4_escape_mask_to_done_count
#            define joined4_escape_anymask_to_done_count_track_max joined4_escape_mask_to_done_count_track_max
#        endif
#    endif /* CTX_R */

/* Width + reader + writer SIMD primitives */
#    if defined(CTX_R) && defined(CTX_W)
#        define cvt_to_dst srw_fn(cvt_to_dst)
#    endif
#endif /* CTX_BITS > 0 */
