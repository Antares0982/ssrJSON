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

#ifndef SSRJSON_SIMD_MASK_TABLE_H
#define SSRJSON_SIMD_MASK_TABLE_H

#include "ssrjson.h"


extern ssr_align(64) const u8 TailMaskTableU8[65][64];
extern ssr_align(64) const u8 HeadMaskTableU8[65][64];
extern ssr_align(64) const u8 RShiftMaskTable[17][16];
extern ssr_align(16) const u8 Avx2CvtRShiftMaskU32ToU8[5][16];
extern ssr_align(16) const u64 LenToMaskZTable[64];

extern ssr_align(16) const u8 CheckerMasksU8x128[3][16];
extern ssr_align(16) const u16 CheckerMasksU16x128[3][8];
extern ssr_align(16) const u32 CheckerMasksU32x128[3][4];

extern ssr_align(32) const u8 CheckerMasksU8x256[3][32];
extern ssr_align(32) const u16 CheckerMasksU16x256[3][16];
extern ssr_align(32) const u32 CheckerMasksU32x256[3][8];

extern ssr_align(64) const u8 CheckerMasksU8x512[3][64];
extern ssr_align(64) const u16 CheckerMasksU16x512[3][32];
extern ssr_align(64) const u32 CheckerMasksU32x512[3][16];

/*==============================================================================
 * Read mask from tail mask table.
 * `read_tail_mask_table_x` gives `row` zeroes in the front of the mask.
 *============================================================================*/

/* Read tail mask of u8. The result has `row` zeros at head. */
finline const void *read_tail_mask_table_8(ssize row) { return (const void *)&TailMaskTableU8[row][0]; }

/* Read tail mask of u16. The result has `row` zeros at head. */
// force_inline const void *read_tail_mask_table_16(Py_ssize_t row) {
//     return (const void *)&_TailmaskTable_8[2 * row][0];
// }

/* Read tail mask of u32. The result has `row` zeros at head. */
// force_inline const void *read_tail_mask_table_32(Py_ssize_t row) {
//     return (const void *)&_TailmaskTable_8[4 * row][0];
// }

/* Read head mask of u8. The result has `row` "0xff"s at head. */
finline const void *read_head_mask_table_8(ssize row) { return (const void *)&HeadMaskTableU8[row][0]; }

/* Read head mask of u16. The result has `row` "0xffff"s at head. */
// force_inline const void *read_head_mask_table_16(Py_ssize_t row) {
//     return (const void *)&_HeadmaskTable_8[2 * row][0];
// }

/* Read head mask of u32. The result has `row` "0xffffffff"s at head. */
// force_inline const void *read_head_mask_table_32(Py_ssize_t row) {
//     return (const void *)&_HeadmaskTable_8[4 * row][0];
// }

finline const void *byte_rshift_mask_table(int row) { return (const void *)&RShiftMaskTable[row][0]; }

#endif // SSRJSON_SIMD_MASK_TABLE_H
