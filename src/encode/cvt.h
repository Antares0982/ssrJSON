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

#ifndef SSRJSON_ENCODE_CVT_H
#define SSRJSON_ENCODE_CVT_H

#include "py_compat.h"
#include "shared.h"
#include "simd/cvt.h"
#include "simd/detect.h"
#include "ssrjson.h"

finline void ascii_elevate2(EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info) {
    u8 *start = ((u8 *)buf_ascii_start(u_buf_info));
    u16 *write_start = ((u16 *)buf_ucs_start(u_buf_info));
    simd_sym(ssrjson_cvt_back_u8_u16)(write_start, start, unicode_info->ascii_size);
}

finline void ascii_elevate4(EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info) {
    u8 *start = ((u8 *)buf_ascii_start(u_buf_info));
    u32 *write_start = ((u32 *)buf_ucs_start(u_buf_info));
    simd_sym(ssrjson_cvt_back_u8_u32)(write_start, start, unicode_info->ascii_size);
}

finline void ucs1_elevate2(EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info) {
    ssize offset = unicode_info->ascii_size;
    u8 *start = ((u8 *)buf_ucs_start(u_buf_info)) + offset;
    u16 *write_start = ((u16 *)buf_ucs_start(u_buf_info)) + offset;
    simd_sym(ssrjson_cvt_back_u8_u16)(write_start, start, unicode_info->u8_size);
}

finline void ucs1_elevate4(EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info) {
    ssize offset = unicode_info->ascii_size;
    u8 *start = ((u8 *)buf_ucs_start(u_buf_info)) + offset;
    u32 *write_start = ((u32 *)buf_ucs_start(u_buf_info)) + offset;
    simd_sym(ssrjson_cvt_back_u8_u32)(write_start, start, unicode_info->u8_size);
}

finline void ucs2_elevate4(EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info) {
    ssize offset = unicode_info->ascii_size + unicode_info->u8_size;
    u16 *start = ((u16 *)buf_ucs_start(u_buf_info)) + offset;
    u32 *write_start = ((u32 *)buf_ucs_start(u_buf_info)) + offset;
    simd_sym(ssrjson_cvt_back_u16_u32)(write_start, start, unicode_info->u16_size);
}

finline void ascii_elevate1(EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info) {
    memmove(buf_ucs_start(u_buf_info), buf_ascii_start(u_buf_info), unicode_info->ascii_size);
}

#endif // SSRJSON_ENCODE_CVT_H
