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

#ifndef SSRJSON_ENCODE_UCS_OBJ_H
#define SSRJSON_ENCODE_UCS_OBJ_H

#include "encode/ndarray/ndarray.h"
#include "shared.h"
#include "simd/cvt.h"
#include "tls.h"
#include "ucs_str.h"
#include "writers.h"

#define CTX_I 0

#define CTX_U 4
#define CTX_R 4
#define CTX_W 4
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 2
#define CTX_R 2
#define CTX_W 2
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 1
#define CTX_R 1
#define CTX_W 1
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 0
#define CTX_R 1
#define CTX_W 1
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#undef CTX_I

#define CTX_I 2

#define CTX_U 4
#define CTX_R 4
#define CTX_W 4
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 2
#define CTX_R 2
#define CTX_W 2
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 1
#define CTX_R 1
#define CTX_W 1
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 0
#define CTX_R 1
#define CTX_W 1
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#undef CTX_I

#define CTX_I 4

#define CTX_U 4
#define CTX_R 4
#define CTX_W 4
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 2
#define CTX_R 2
#define CTX_W 2
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 1
#define CTX_R 1
#define CTX_W 1
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#define CTX_U 0
#define CTX_R 1
#define CTX_W 1
#include "ucs_obj.inl.h"
#undef CTX_W
#undef CTX_R
#undef CTX_U

#undef CTX_I

#endif // SSRJSON_ENCODE_UCS_OBJ_H
