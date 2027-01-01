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

#ifndef SSRJSON_CTX_ACTIVE
#    error "ctx/leave.h without matching ctx/enter.h"
#endif
#ifdef SSRJSON_CTX_SIMD_ACTIVE
#    include "simd_leave.h"
#endif
#undef SSRJSON_CTX_ACTIVE

/* Axis S */
#undef CTX_BITS_TAG
#undef s_fn

/* Axis R */
#undef READ_BIT_SIZE
#undef READ_BIT_SIZEx2
#undef READ_BIT_SIZEx4
#undef READ_BIT_SIZEx8
#undef AVX512BITMASK_SIZE
#undef SRC_CAP
#undef src_t
#undef avx512_bitmask_t
#undef r_fn

/* Axis W */
#undef WRITE_BIT_SIZE
#undef DST_CAP
#undef dst_view
#undef dst_t
#undef w_fn
#undef ControlEscapeTable

/* Axis U */
#undef CTX_U_TAG
#undef u_fn

/* Axis I */
#undef CTX_I_TAG
#undef i_fn

/* Combined manglers & vector aliases */
#undef rw_fn
#undef uw_fn
#undef iw_fn
#undef iu_fn
#undef irw_fn
#undef sr_fn
#undef su_fn
#undef srw_fn
#undef READ_BATCH_COUNT
#undef vec_a
#undef vec_u
#undef vec2_a
#undef vec4_a
#undef CheckerMasks
