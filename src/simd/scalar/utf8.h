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

#ifndef SSRJSON_SIMD_SCALAR_UTF8_H
#define SSRJSON_SIMD_SCALAR_UTF8_H
#include "encode/utf8/shared.h"

#define UTF8_EXCESS_UCS1_TAIL_scalar 8

finline u8 *enc_utf8_write_ucs1_key(u8 *writer, const u8 *src, usize len, ct_arg bool is_compact) {
    return enc_utf8_ucs1_scalar(writer, src, len);
}

finline u8 *enc_utf8_write_ucs1_str(u8 *writer, const u8 *src, usize len, ct_arg bool is_compact) {
    return enc_utf8_ucs1_scalar(writer, src, len);
}

#define UTF8_EXCESS_UCS1_RAW_TAIL_scalar 8

finline u8 *enc_utf8_write_ucs1_raw_any(u8 *writer, const u8 *src, usize len, ct_arg bool is_key,
                                        ct_arg bool is_compact) {
    return enc_utf8_ucs1_raw_scalar(writer, src, len);
}

#define UTF8_EXCESS_UCS2_TAIL_scalar 8

finline u8 *enc_utf8_write_ucs2_key(u8 *writer, const u16 *src, usize len, ct_arg bool is_compact) {
    return enc_utf8_ucs2_scalar(writer, src, len);
}

finline u8 *enc_utf8_write_ucs2_str(u8 *writer, const u16 *src, usize len, ct_arg bool is_compact) {
    return enc_utf8_ucs2_scalar(writer, src, len);
}

#define UTF8_EXCESS_UCS2_RAW_TAIL_scalar 8

finline u8 *enc_utf8_write_ucs2_raw_any(u8 *writer, const u16 *src, usize len, ct_arg bool is_key,
                                        ct_arg bool is_compact) {
    return enc_utf8_ucs2_raw_scalar(writer, src, len);
}

#define UTF8_EXCESS_UCS4_TAIL_scalar 8

finline u8 *enc_utf8_write_ucs4_key(u8 *writer, const u32 *src, usize len, ct_arg bool is_compact) {
    return enc_utf8_ucs4_scalar(writer, src, len);
}

finline u8 *enc_utf8_write_ucs4_str(u8 *writer, const u32 *src, usize len, ct_arg bool is_compact) {
    return enc_utf8_ucs4_scalar(writer, src, len);
}

#define UTF8_EXCESS_UCS4_RAW_TAIL_scalar 8

finline u8 *enc_utf8_write_ucs4_raw_any(u8 *writer, const u32 *src, usize len, ct_arg bool is_key,
                                        ct_arg bool is_compact) {
    return enc_utf8_ucs4_raw_scalar(writer, src, len);
}

#endif
