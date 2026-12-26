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
#        include "encode/indent.h"
#        define CTX_I 2
#        define CTX_W 1
#        include "reserve_cnt.inl.h"
#    endif
#endif

#ifndef CTX_I
#    error "CTX_I is not defined"
#endif
#ifndef CTX_W
#    error "CTX_W is not defined"
#endif

#include "ctx/enter.h"

/*==============================================================================
 * Per-type traverse functions (multi-include traverse_elem.inl.h)
 *============================================================================*/

// bool expands to _Bool in C, so pre-define the fn name to keep "bool" literal in it.
#define ENC_NDA_TRAVERSE_FN cat2(enc_nda_traverse_elem_bool, CTX_I_TAG)
#define NDARRAY_SUFFIX bool
#define NDARRAY_ELEM_T u8
#define NDARRAY_WRITE_ELEM enc_ucs_write_bool_np_u8
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX i8
#define NDARRAY_ELEM_T i8
#define NDARRAY_WRITE_ELEM enc_nda_write_i8
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX i16
#define NDARRAY_ELEM_T i16
#define NDARRAY_WRITE_ELEM enc_nda_write_i16
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX i32
#define NDARRAY_ELEM_T i32
#define NDARRAY_WRITE_ELEM enc_nda_write_i32
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX i64
#define NDARRAY_ELEM_T i64
#define NDARRAY_WRITE_ELEM enc_nda_write_i64
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX u8
#define NDARRAY_ELEM_T u8
#define NDARRAY_WRITE_ELEM enc_nda_write_u8
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX u16
#define NDARRAY_ELEM_T u16
#define NDARRAY_WRITE_ELEM enc_nda_write_u16
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX u32
#define NDARRAY_ELEM_T u32
#define NDARRAY_WRITE_ELEM enc_nda_write_u32
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX u64
#define NDARRAY_ELEM_T u64
#define NDARRAY_WRITE_ELEM enc_nda_write_u64
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX f16
#define NDARRAY_ELEM_T u16
#define NDARRAY_WRITE_ELEM enc_nda_write_f16
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX f32
#define NDARRAY_ELEM_T f32
#define NDARRAY_WRITE_ELEM enc_nda_write_f32
#include "traverse_elem.inl.h"

#define NDARRAY_SUFFIX f64
#define NDARRAY_ELEM_T f64
#define NDARRAY_WRITE_ELEM enc_nda_write_f64
#include "traverse_elem.inl.h"

finline bool i_fn(enc_nda_rsv_cnt)(const py_array_iface_t *array, ssize base_nested_depth, nda_type_t ndatype,
                                   bool is_in_obj, usize *out) {
    int nd = array->nd;
    ssize *shape = array->shape;
    usize ret = 0;
    // write \n and indent for list
    if (CTX_I > 0 && !is_in_obj) { ret += CTX_I * base_nested_depth + 1; }
    const usize padding = 10; // reserve some extra padding for safety
    assert(padding >= 3);     // for writing bool, we write 8 bytes at once
    assert(padding >= ssrjson_dtoa_write_length - ssrjson_dtoa_output_maxlen);
    assert(padding >= ssrjson_ftoa_write_length - ssrjson_ftoa_output_maxlen);
    usize cnt;
    if (unlikely(!i_fn(enc_nda_rsv_cnt_impl)(nd, shape, base_nested_depth + 1, ndatype, is_in_obj, &cnt))) return false;
    if (unlikely(size_add(cnt, ret + padding, out))) {
        PyErr_NoMemory();
        return false;
    }
    return true;
}

finline nofail u8 *i_fn(enc_nda_traverse)(u8 *writer, const py_array_iface_t *array, ssize base_nested_depth,
                                          nda_type_t ndatype) {
    switch (ndatype) {
        case NDA_TYPE_F64:
            return i_fn(enc_nda_traverse_elem_f64)(writer, array, base_nested_depth);
        case NDA_TYPE_F32:
            return i_fn(enc_nda_traverse_elem_f32)(writer, array, base_nested_depth);
        case NDA_TYPE_F16:
            return i_fn(enc_nda_traverse_elem_f16)(writer, array, base_nested_depth);
        case NDA_TYPE_I64:
            return i_fn(enc_nda_traverse_elem_i64)(writer, array, base_nested_depth);
        case NDA_TYPE_I32:
            return i_fn(enc_nda_traverse_elem_i32)(writer, array, base_nested_depth);
        case NDA_TYPE_I16:
            return i_fn(enc_nda_traverse_elem_i16)(writer, array, base_nested_depth);
        case NDA_TYPE_I8:
            return i_fn(enc_nda_traverse_elem_i8)(writer, array, base_nested_depth);
        case NDA_TYPE_U64:
            return i_fn(enc_nda_traverse_elem_u64)(writer, array, base_nested_depth);
        case NDA_TYPE_U32:
            return i_fn(enc_nda_traverse_elem_u32)(writer, array, base_nested_depth);
        case NDA_TYPE_U16:
            return i_fn(enc_nda_traverse_elem_u16)(writer, array, base_nested_depth);
        case NDA_TYPE_U8:
            return i_fn(enc_nda_traverse_elem_u8)(writer, array, base_nested_depth);
        case NDA_TYPE_BOOL:
            return i_fn(enc_nda_traverse_elem_bool)(writer, array, base_nested_depth);
        default:
            unreachable();
            return writer;
    }
}

/*==============================================================================
 * Public entry point
 *
 * Encodes a numpy ndarray (nd >= 1) into the u8 buffer as JSON.
 * Returns updated writer on success, NULL on error (PyErr set).
 *============================================================================*/

fnoinline u8 *i_fn(enc_nda_put)(u8 *writer, enc_buf_t *u_buf_info, ssize cur_nested_depth, PyObject *obj,
                                bool is_in_obj) {
    PyObject *capsule_obj = get_ndarray_array_struct(obj);
    if (unlikely(!capsule_obj)) { return NULL; }
    if (unlikely(!PyCapsule_IsValid(capsule_obj, NULL))) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "__array_struct__ is not a valid PyCapsule");
        return NULL;
    }

    py_array_iface_t *array = (py_array_iface_t *)PyCapsule_GetPointer(capsule_obj, NULL);
    if (unlikely(!array)) {
        Py_DECREF(capsule_obj);
        return NULL;
    }

    if (unlikely(array->two != 2)) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "Malformed __array_struct__");
        return NULL;
    }

    if (unlikely(!(array->flags & NPY_ARRAY_C_CONTIGUOUS))) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "numpy array must be C-contiguous");
        return NULL;
    }

    if (unlikely(!(array->flags & NPY_ARRAY_NOTSWAPPED))) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "numpy array must have native byte order");
        return NULL;
    }

    if (unlikely(array->nd < 1)) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "numpy 0-d array should not reach ndarray encoder");
        return NULL;
    }
    if (unlikely(array->nd > MAX_NDARRAY_DIMENSION)) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "numpy array has too many dimensions");
        return NULL;
    }

    nda_type_t ndatype = to_ndatype(array->typekind, array->itemsize); /* returns NDA_err if invalid */
    if (unlikely(ndatype == NDA_TYPE_ERR)) {
        Py_DECREF(capsule_obj);
        PyErr_SetString(JsonEncodeError, "unsupported numpy dtype");
        return NULL;
    }

    usize reserve_cnt;
    if (unlikely(!i_fn(enc_nda_rsv_cnt)(array, cur_nested_depth, ndatype, is_in_obj, &reserve_cnt))) {
        Py_DECREF(capsule_obj);
        return NULL;
    }
    writer = enc_ucs_rsv_u8(writer, u_buf_info, reserve_cnt);
    if (unlikely(!writer)) {
        Py_DECREF(capsule_obj);
        return NULL;
    }

#ifndef NDEBUG
    u8 *const writer_before_traverse = writer;
#endif

#if CTX_I > 0
    if (!is_in_obj) { writer = iw_fn(enc_ucs_write_indent)(writer, cur_nested_depth); }
#else
    (void)is_in_obj;
#endif

    writer = i_fn(enc_nda_traverse)(writer, array, cur_nested_depth, ndatype);
    assert(writer <= writer_before_traverse + reserve_cnt);
    Py_DECREF(capsule_obj);
    return writer;
}

#include "ctx/leave.h"
