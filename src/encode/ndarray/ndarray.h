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

#ifndef SSRJSON_ENCODE_NDARRAY_NDARRAY_H
#define SSRJSON_ENCODE_NDARRAY_NDARRAY_H

#include "common.h"
#include "encode/indent.h"

#define CTX_W 1

#define CTX_I 0
#include "reserve_cnt.inl.h"
#include "traverse.inl.h"
#undef CTX_I

#define CTX_I 2
#include "reserve_cnt.inl.h"
#include "traverse.inl.h"
#undef CTX_I

#define CTX_I 4
#include "reserve_cnt.inl.h"
#include "traverse.inl.h"
#undef CTX_I

#undef CTX_W

#endif // SSRJSON_ENCODE_NDARRAY_NDARRAY_H
