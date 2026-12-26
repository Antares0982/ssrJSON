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
#    ifndef COMPILE_CONTEXT_ENCODE
#        define COMPILE_CONTEXT_ENCODE
#        include "py_compat.h"
#        include "shared.h"
#        include "simd/detect.h"
#        include "simd/impl.h"
#        define CTX_BITS SIMD_BITS
#        define CTX_R 1
#        define CTX_W 1
#    endif
#endif

#ifndef CTX_BITS
#    error "CTX_BITS is not defined"
#endif
#ifndef CTX_R
#    error "CTX_R is not defined"
#endif
#ifndef CTX_W
#    error "CTX_W is not defined"
#endif

/* Macro IN */
#include "ctx/enter.h"

fnoinline nofail dst_t *rw_fn(encode_unicode_noinline)(dst_t *writer, const src_t *str_data, usize len) {
    return srw_fn(encode_unicode_impl)(writer, str_data, len);
}

// call u_buf_apd_key_rsv_idt before calling this.
finline nofail dst_t *rw_fn(u_buf_apd_key_impl)(dst_t *writer, const src_t *str_data, usize len,
                                                ct_arg bool is_compact) {
    *writer++ = '"';
#if !SSRJSON_SCALAR
    if (ct_if(!USING_AVX512 && !is_compact) && len < (ENCODE_READ_PADDING / sizeof(src_t))) {
        writer = rw_fn(encode_scalar)(writer, str_data, len);
    } else
#endif
    {
        writer = rw_fn(encode_unicode_noinline)(writer, str_data, len);
    }
    *writer++ = '"';
    *writer++ = ':';
    return writer;
}

// call u_buf_apd_str_rsv_idt before calling this.
finline nofail dst_t *rw_fn(u_buf_apd_str_impl)(dst_t *writer, const src_t *str_data, usize len,
                                                ct_arg bool is_compact) {
    *writer++ = '"';
#if !SSRJSON_SCALAR
    if (ct_if(!USING_AVX512 && !is_compact) && len < (ENCODE_READ_PADDING / sizeof(src_t))) {
        writer = rw_fn(encode_scalar)(writer, str_data, len);
    } else
#endif
    {
        writer = rw_fn(encode_unicode_noinline)(writer, str_data, len);
    }
    *writer++ = '"';
    *writer++ = ',';
    return writer;
}

#include "ctx/leave.h"
