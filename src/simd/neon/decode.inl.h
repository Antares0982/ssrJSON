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
#    include "checker.h"
#    include "common.h"
#    ifndef CTX_R
#        define CTX_R 1
#    endif
#    ifndef SSRJSON_SIMD_NEON_DECODE_H
#        include "simd/decode_tools.inl.h"
#    endif
#    ifndef CTX_BITS
#        define CTX_BITS 128
#    endif
#endif

#ifndef CTX_BITS
#    error "CTX_BITS is not defined"
#endif
#ifndef CTX_R
#    error "CTX_R is not defined"
#endif

#include "ctx/enter.h"
#include "ctx/simd_enter.h"

finline void sr_fn(fast_skip_spaces)(const src_t **cur_addr, const src_t *end) {
    const vec_a template = broadcast(' ');
    const src_t *cur = *cur_addr;
    assert(*cur == ' ');
    const src_t *final_batch = end - READ_BATCH_COUNT;
loop:;
    if (likely(cur < final_batch)) {
        vec_a vec = *(const vec_u *)cur;
        vec_a mask = (vec == template) == setzero();
        if (testz(mask)) {
            cur += READ_BATCH_COUNT;
            goto loop;
        } else {
            u16 done_count = escape_mask_to_done_count(mask);
            cur += done_count;
        }
    } else {
        static const src_t two_spaces[2] = {' ', ' '};
        while (true)
            repeat_call_16({
                if (r_fn(cmpeq_2chars)(cur, two_spaces, end)) cur += 2;
                else
                    break;
            }) if (*cur == ' ') cur++;
    }
    *cur_addr = cur;
    assert(*cur != ' ');
}

#include "ctx/leave.h"
