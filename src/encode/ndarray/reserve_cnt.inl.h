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
#    ifndef CTX_I
#        include "common.h"
#        define CTX_I 2
#    endif
#endif

#ifndef CTX_I
#    error "CTX_I is not defined"
#endif

#include "ctx/enter.h"

finline bool i_fn(get_1darray_reserve_cnt)(usize cur_nested_depth, usize length, NDATypes ndatype, usize *out) {
    if (!length) {
        *out = 3;
        return true;
    }
    // pre indent size (with '\n' added below)
    usize indent = cur_nested_depth * CTX_I;
    // elements with comma and extra indent
    usize element = get_elem_write_size(ndatype) + 1 + CTX_I + (CTX_I ? indent + 1 : 0);
    // brackets and last comma, also remove comma of last element
    usize trailing = CTX_I ? indent + 3 : 2;
    if (unlikely(size_mul_add_overflow(length, element, trailing, out))) {
        PyErr_NoMemory();
        return false;
    }
    return true;
}

finline bool i_fn(get_ndarray_reserve_cnt_internal)(int nd, ssize *shape, usize cur_nested_depth, NDATypes ndatype,
                                                    bool is_in_obj, usize *out) {
    if (nd == 1) return i_fn(get_1darray_reserve_cnt)(cur_nested_depth, shape[0], ndatype, out);

    struct {
        usize length;
#if CTX_I > 0
        usize depth;
#endif
    } stack[MAX_NDARRAY_DIMENSION];

    int top = 0;

    // walk forward, pushing each dimension until we reach the base case
    usize cnt;
    while (nd > 1) {
        usize length = shape[0];
        if (unlikely(!length)) {
            cnt = 3; // empty array: "[],"
            goto unwind;
        }
        stack[top].length = length;
#if CTX_I > 0
        stack[top].depth = cur_nested_depth;
#endif
        top++;
        nd--;
        shape++;
        cur_nested_depth++;
    }

    // base case: 1-d array
    if (unlikely(!i_fn(get_1darray_reserve_cnt)(cur_nested_depth, shape[0], ndatype, &cnt))) return false;
unwind:

    // unwind: accumulate each outer dimension back
    while (top > 0) {
        top--;
        usize length = stack[top].length;
#if CTX_I > 0
        usize depth = stack[top].depth;
        usize indent = (depth + 1) * CTX_I + 1;
        // inner arrays: cnt * length
        // indent between inner arrays: indent * (length - 1)
        // first bracket + '\n' + indent: indent + 1
        // last bracket + indent + comma - last inner comma: depth * CTX_I + 2
        if (unlikely(size_add(cnt, indent, &cnt))) goto overflow;
        usize trailing = depth * CTX_I + 3;
#else
        usize trailing = 2; // inner arrays + bracket + bracket + comma - last inner comma
#endif
        if (unlikely(size_mul_add_overflow(cnt, length, trailing, &cnt))) goto overflow;
    }

    *out = cnt;
    return true;

overflow:
    PyErr_NoMemory();
    return false;
}

#include "ctx/leave.h"
