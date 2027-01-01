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

#ifndef SSRJSON_DECODE_UCS_UCS_H
#define SSRJSON_DECODE_UCS_UCS_H

#include "copy_to_new.h"
#include "dispatch.h"
#include "escape.h"
#include "key_cache.h"
#include "simd/cvt_long.h"
#include "str_copy.h"

#define CTX_BITS SIMD_BITS

#define CTX_U 1
#define CTX_R 1
#include "ucs.inl.h"
#undef CTX_R
#undef CTX_U

#define CTX_U 2
#define CTX_R 2
#include "ucs.inl.h"
#undef CTX_R
#undef CTX_U

#define CTX_U 4
#define CTX_R 4
#include "ucs.inl.h"
#undef CTX_R
#undef CTX_U

#undef CTX_BITS

#if SSRJSON_SCALAR
#    define dec_ucs_read_str_ascii dec_ucs_read_str_ucs1

simd_noinline PyObject *dec_ucs_read_str_ascii_val(const u8 **src_addr, const u8 *src_end, void *temp_buffer kc_param) {
    return dec_ucs_read_str_ucs1(src_addr, src_end, temp_buffer, false kc_arg);
}
#endif

#endif // SSRJSON_DECODE_UCS_UCS_H
