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
#        include "encode/ndarray/common.h"
#        include "test.h"
#        define CTX_I 0
#        include "encode/ndarray/reserve_cnt.inl.h"
#    endif
#endif

#ifndef CTX_I
#    error "CTX_I is not defined"
#endif

#include "ctx/enter.h"

static usize i_fn(test_get_ndarray_reserve_cnt_reference)(int nd, ssize *shape, usize cur_nested_depth,
                                                          nda_type_t ndatype, bool is_in_obj) {
    if (nd == 1) {
#if CTX_I > 0
        usize length = shape[0];
        if (!length) { return 3; }
        // pre indent size (with '\n')
        usize cnt = (cur_nested_depth * CTX_I + 1) * (length + 1);
        // elements
        cnt += length * (get_elem_write_size(ndatype) + 1 + CTX_I); // comma and extra indent
        // brackets and last comma, also remove comma of last element
        cnt += 3 - 1;
        return cnt;
#else
        usize length = shape[0];
        if (!length) { return 3; }
        return length * (get_elem_write_size(ndatype) + 1) + 3 -
               1; // elements with comma, plus brackets and last comma, also remove comma of last element
#endif
    } else {
#if CTX_I > 0
        usize length = shape[0];
        if (!length) { return 3; }
        usize inner_cnt = i_fn(test_get_ndarray_reserve_cnt_reference)(
                nd - 1, shape + 1, cur_nested_depth + 1, ndatype, is_in_obj);
        usize cnt = inner_cnt * length; // inner arrays with comma
        // each indent between two inner arrays
        cnt += ((cur_nested_depth + 1) * CTX_I + 1) * (length - 1);
        // first bracket, the '\n' and indent after it
        cnt += ((cur_nested_depth + 1) * CTX_I + 1) + 1;
        // last bracket, last indent and comma, also remove comma of last inner array
        cnt += (cur_nested_depth * CTX_I + 1) + 2 - 1;
        return cnt;
#else
        usize length = shape[0];
        if (!length) { return 3; }
        usize inner_cnt = i_fn(test_get_ndarray_reserve_cnt_reference)(
                nd - 1, shape + 1, cur_nested_depth + 1, ndatype, is_in_obj);
        usize cnt = inner_cnt * length; // inner arrays with comma
        // first bracket
        cnt += 1;
        // last bracket and comma, also remove comma of last inner array
        cnt += 2 - 1;
        return cnt;
#endif
    }
}

#define TEST_NDARRAY_RESERVE_ROUNDS 1000
#ifdef SSRJSON_32BIT
#    define TEST_NDARRAY_RESERVE_MAX_ND 5
#else
#    define TEST_NDARRAY_RESERVE_MAX_ND 8
#endif
#define TEST_NDARRAY_RESERVE_MAX_DIM_SIZE 16

int i_fn(test_ndarray_reserve_cnt)(void) {
    usize result;
    usize unit_sizes[] = {1, 2, 4};
    for (usize i = 0; i < count_of(unit_sizes); i++) {
        usize max_len = ENCODE_STRING_LEN_MAX(unit_sizes[i]);
        CHECK(!size_mul_add_overflow(max_len, max_json_bytes_per_unicode, ENCODE_STRING_PADDING_MAX, &result));
        CHECK(!size_mul_add_overflow(result, unit_sizes[i], 0, &result) && result <= SSR_SSIZE_MAX);
        CHECK(max_len <= ENCODE_STRING_LEN_MAX_EXACT(unit_sizes[i]));
#if SSRJSON_IS_AARCH64 && defined(SSRJSON_64BIT)
        CHECK(max_len <= SSR_SSIZE_MAX / 8 / unit_sizes[i]);
#else
        CHECK(max_len == ENCODE_STRING_LEN_MAX_EXACT(unit_sizes[i]));
#endif
        max_len = ENCODE_STRING_LEN_MAX_EXACT(unit_sizes[i]);
        CHECK(!size_mul_add_overflow(max_len + 1, max_json_bytes_per_unicode, ENCODE_STRING_PADDING_MAX, &result));
        CHECK(size_mul_add_overflow(result, unit_sizes[i], 0, &result) || result > SSR_SSIZE_MAX);
    }
    int kinds[] = {0, 1, 2, 4};
    for (usize i = 0; i < count_of(kinds); i++) {
#if SSRJSON_IS_AARCH64 && defined(SSRJSON_64BIT)
        CHECK(create_empty_unicode((usize)SSR_SSIZE_MAX / 8 + 1, kinds[i]) == NULL);
        CHECK(PyErr_ExceptionMatches(PyExc_MemoryError));
        PyErr_Clear();
#endif
        CHECK(create_empty_unicode(SIZE_MAX / 8, kinds[i]) == NULL);
        CHECK(PyErr_ExceptionMatches(PyExc_MemoryError));
        PyErr_Clear();
    }
    CHECK(size_add(SIZE_MAX, 1, &result));
    CHECK(!size_add(SIZE_MAX - 1, 1, &result) && result == SIZE_MAX);
    CHECK(size_mul_add_overflow(SIZE_MAX, 2, 0, &result));
    CHECK(size_mul_add_overflow(SIZE_MAX / 2, 2, 2, &result));
    CHECK(!size_mul_add_overflow(SIZE_MAX / 2, 2, 1, &result) && result == SIZE_MAX);
    CHECK(!size_mul_add_overflow(SIZE_MAX, 0, 1, &result) && result == 1);
    CHECK(!size_mul_add_overflow(0, SIZE_MAX, SIZE_MAX, &result) && result == SIZE_MAX);
    result = 3;
    CHECK(!size_add(result, 2, &result) && result == 5);
    CHECK(!size_mul_add_overflow(result, 3, 2, &result) && result == 17);
    CHECK(pymem_malloc_wrapped(SIZE_MAX) == NULL);
    CHECK(PyErr_ExceptionMatches(PyExc_MemoryError));
    PyErr_Clear();
    ssize huge[] = {SSR_SSIZE_MAX, SSR_SSIZE_MAX};
    CHECK(!i_fn(enc_nda_rsv_cnt_impl)(2, huge, 1, NDA_TYPE_U64, false, &result));
    CHECK(PyErr_ExceptionMatches(PyExc_MemoryError));
    PyErr_Clear();
    huge[1] = 1;
    CHECK(!i_fn(enc_nda_rsv_cnt_impl)(2, huge, 1, NDA_TYPE_U64, false, &result));
    CHECK(PyErr_ExceptionMatches(PyExc_MemoryError));
    PyErr_Clear();
    CHECK(!i_fn(enc_nda_rsv_1d)(1, SSR_SSIZE_MAX, NDA_TYPE_U64, &result));
    CHECK(PyErr_ExceptionMatches(PyExc_MemoryError));
    PyErr_Clear();
    ssize deep_shape[MAX_NDARRAY_DIMENSION];
    for (int i = 0; i < MAX_NDARRAY_DIMENSION; i++) deep_shape[i] = 1;
    CHECK(i_fn(enc_nda_rsv_cnt_impl)(
            MAX_NDARRAY_DIMENSION, deep_shape, SSRJSON_ENCODE_MAX_RECURSION + 1, NDA_TYPE_U64, false, &result));
    CHECK(result == i_fn(test_get_ndarray_reserve_cnt_reference)(
                            MAX_NDARRAY_DIMENSION, deep_shape, SSRJSON_ENCODE_MAX_RECURSION + 1, NDA_TYPE_U64, false));
    nda_type_t all_types[] = {NDA_TYPE_F64, NDA_TYPE_F32, NDA_TYPE_F16, NDA_TYPE_I64, NDA_TYPE_I32, NDA_TYPE_I16,
                              NDA_TYPE_I8,  NDA_TYPE_U64, NDA_TYPE_U32, NDA_TYPE_U16, NDA_TYPE_U8,  NDA_TYPE_BOOL};
    int num_types = sizeof(all_types) / sizeof(all_types[0]);

    for (int round = 0; round < TEST_NDARRAY_RESERVE_ROUNDS; round++) {
        int nd = 1 + (rand() % TEST_NDARRAY_RESERVE_MAX_ND);
        ssize shape[TEST_NDARRAY_RESERVE_MAX_ND];
        for (int i = 0; i < nd; i++) {
            shape[i] = rand() % (TEST_NDARRAY_RESERVE_MAX_DIM_SIZE + 1); // 0 to MAX_DIM_SIZE
        }
        usize depth = rand() % 4;
        nda_type_t ndatype = all_types[rand() % num_types];
        bool is_in_obj = rand() & 1;

        usize expected = i_fn(test_get_ndarray_reserve_cnt_reference)(nd, shape, depth, ndatype, is_in_obj);
        usize actual;
        CHECK(i_fn(enc_nda_rsv_cnt_impl)(nd, shape, depth, ndatype, is_in_obj, &actual));

        if (expected != actual) {
            printf("\n  FAIL: indent=%d nd=%d depth=%zu ndatype=%d is_in_obj=%d shape=[", CTX_I, nd, depth,
                   (int)ndatype, is_in_obj);
            for (int i = 0; i < nd; i++) {
                if (i > 0) printf(",");
                printf("%zd", shape[i]);
            }
            printf("] expected=%zu actual=%zu\n", expected, actual);
            return FAILED;
        }
    }
    return PASSED;
}

#undef TEST_NDARRAY_RESERVE_ROUNDS
#undef TEST_NDARRAY_RESERVE_MAX_ND
#undef TEST_NDARRAY_RESERVE_MAX_DIM_SIZE

#include "ctx/leave.h"
