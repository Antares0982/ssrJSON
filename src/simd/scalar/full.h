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

#ifndef SSRJSON_SIMD_SCALAR_FULL_H
#define SSRJSON_SIMD_SCALAR_FULL_H

#define CTX_BITS 0
#if defined(COMPILE_CONTEXT_DECODE)
#    define CTX_R 1
#    include "decode.inl.h"
#    include "simd/decode_tools.inl.h"
#    undef CTX_R
#    define CTX_R 2
#    include "decode.inl.h"
#    include "simd/decode_tools.inl.h"
#    undef CTX_R
#    define CTX_R 4
#    include "decode.inl.h"
#    include "simd/decode_tools.inl.h"
#    undef CTX_R
#endif
#if defined(COMPILE_CONTEXT_ENCODE)
#    define CTX_R 1
#    define CTX_W 1
#    include "encode.inl.h"
#    undef CTX_R
#    undef CTX_W
#    define CTX_R 1
#    define CTX_W 2
#    include "encode.inl.h"
#    undef CTX_R
#    undef CTX_W
#    define CTX_R 1
#    define CTX_W 4
#    include "encode.inl.h"
#    undef CTX_R
#    undef CTX_W
#    define CTX_R 2
#    define CTX_W 2
#    include "encode.inl.h"
#    undef CTX_R
#    undef CTX_W
#    define CTX_R 2
#    define CTX_W 4
#    include "encode.inl.h"
#    undef CTX_R
#    undef CTX_W
#    define CTX_R 4
#    define CTX_W 4
#    include "encode.inl.h"
#    undef CTX_R
#    undef CTX_W
#endif
#undef CTX_BITS
#endif
