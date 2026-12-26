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

#ifndef SSRJSON_SIMD_IMPL_H
#define SSRJSON_SIMD_IMPL_H

#include "detect.h"
#include "ssrjson.h"
#include "vec.h"
//

#if SSRJSON_SCALAR
#    include "simd/scalar/full.h"
#elif SSRJSON_SIMD_X64
#    if __AVX512VL__ && __AVX512DQ__ && __AVX512BW__
#        include "simd/avx512bw/full.h"
#    endif
#    if __AVX512F__ && __AVX512CD__
#        include "simd/avx512f/full.h"
#    endif
#    if __AVX2__
#        include "simd/avx2/full.h"
#    endif
#    if __AVX__
#        include "simd/avx/full.h"
#    endif
#    if __SSE4_1__
#        include "simd/sse4_1/full.h"
#    endif
#    if __SSSE3__
#        include "simd/ssse3/full.h"
#    endif
#    include "simd/sse2/full.h"


#elif SSRJSON_SIMD_NEON

#    include "simd/neon/full.h"

#endif
#endif // SSRJSON_SIMD_IMPL_H
