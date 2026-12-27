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


#include "ssrjson.h"
#include "test.h"
#include "test_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#if SSRJSON_IS_X64
bool SupportAvx512 = false;
bool SupportAvx2 = false;
bool SupportSse4 = false;

void check_avx512(void) {
    int info[4];
    cpuid_count(info, 7, 0);
    int ebx = info[1];
    SupportAvx512 = (ebx & (1 << 16)) && (ebx & (1 << 30));
}

void check_avx2(void) {
    int info[4];
    cpuid_count(info, 7, 0);
    int ebx = info[1];
    SupportAvx2 = ebx & (1 << 5);
}
#endif

#define ANSI_RED "\033[31m"
#define ANSI_GREEN "\033[32m"
#define ANSI_YELLOW "\033[33m"
#define ANSI_CLEAR "\033[0m"

typedef struct test_counter {
    int total_count;
    int skipped_count;
    int passed_count;
} test_counter_t;

bool wrap_run_test(int (*func)(void), const char *name, test_counter_t *counter) {
    int ret = func();
    if (ret == INVALID) return true;
    printf("RUNNING TEST: %-50s", name);
    counter->total_count++;
    if (ret == PASSED) {
        printf(" " ANSI_GREEN "PASSED" ANSI_CLEAR "\n");
        counter->passed_count++;
    } else if (ret == SKIPPED) {
        printf(" " ANSI_YELLOW "SKIPPED" ANSI_CLEAR "\n");
        counter->skipped_count++;
    } else {
        printf(" " ANSI_RED "!!!!!FAILED" ANSI_CLEAR "\n");
    }
    return ret;
}

#define RUN_ONE_TEST(_name) wrap_run_test(_name, #_name, &counter)
#if BUILD_MULTI_LIB && SSRJSON_IS_X64
#    define RUN_TESTS(_name)                                 \
        do {                                                 \
            RUN_ONE_TEST(_name##_scalar);                    \
            if (SupportAvx512) RUN_ONE_TEST(_name##_avx512); \
            if (SupportAvx2) RUN_ONE_TEST(_name##_avx2);     \
            if (SupportSse4) RUN_ONE_TEST(_name##_sse4_2);   \
        } while (0)
#else
#    define RUN_TESTS(_name) RUN_ONE_TEST(_name);
#endif

#if BUILD_MULTI_LIB && SSRJSON_IS_X64
#    define RUN_VECTOR_TESTS(name)                          \
        do {                                                \
            if (SupportAvx512) RUN_ONE_TEST(name##_avx512); \
            if (SupportAvx2) RUN_ONE_TEST(name##_avx2);     \
            if (SupportSse4) RUN_ONE_TEST(name##_sse4_2);   \
        } while (0)
#elif SSRJSON_SCALAR
#    define RUN_VECTOR_TESTS(name) ((void)0)
#else
#    define RUN_VECTOR_TESTS(name) RUN_TESTS(name)
#endif

bool show_test_counter(test_counter_t *counter) {
    int failed = counter->total_count - (counter->passed_count + counter->skipped_count);
    bool success = !failed;
    printf("==================================================================================\n");
    if (success) {
        printf(ANSI_GREEN "Summary: ALL PASSED, %d tests in total, %d passed, %d skipped." ANSI_CLEAR "\n",
               counter->total_count, counter->passed_count, counter->skipped_count);
    } else {
        printf(ANSI_RED "Summary: %d tests in total, %d passed, %d skipped, %d failed." ANSI_CLEAR "\n",
               counter->total_count, counter->passed_count, counter->skipped_count, failed);
    }
    return success;
}

static PyMemAllocatorEx StringAllocator;
static usize StringAllocSize;
static bool StringAllocFailed;

static void *fail_string_alloc(void *ctx, usize size) {
    if (size == StringAllocSize) {
        StringAllocFailed = true;
        return NULL;
    }
    return StringAllocator.malloc(ctx, size);
}

static int test_string_alloc_failure(void) {
    PyObject *module = PyImport_ImportModule("ssrjson");
    CHECK(module);
    PyObject *loads = PyObject_GetAttrString(module, "loads");
    Py_DECREF(module);
    CHECK(loads);
    PyObject *result = PyObject_CallFunction(loads, "s", "null");
    CHECK(result);
    Py_DECREF(result);

    ssize len = SSRJSON_STRING_BUFFER_SIZE / 4 + 2;
    Py_UCS4 chars[] = {'a', 0xe9, 0x4e2d, 0x1f600};
    for (usize i = 0; i < count_of(chars); i++) {
        PyObject *input = PyUnicode_New(len, chars[i]);
        CHECK(input);
        CHECK(PyUnicode_Fill(input, 0, len, chars[i]) == len);
        CHECK(PyUnicode_WriteChar(input, 0, '"') == 0);
        CHECK(PyUnicode_WriteChar(input, 1, '\\') == 0);
        CHECK(PyUnicode_WriteChar(input, 2, 'n') == 0);
        CHECK(PyUnicode_WriteChar(input, len - 1, '"') == 0);

        PyMem_GetAllocator(PYMEM_DOMAIN_MEM, &StringAllocator);
        PyMemAllocatorEx failing = StringAllocator;
        failing.malloc = fail_string_alloc;
        StringAllocSize = 4 * len + 2 * TAIL_PAD;
        StringAllocFailed = false;
        PyMem_SetAllocator(PYMEM_DOMAIN_MEM, &failing);
        result = PyObject_CallOneArg(loads, input);
        PyMem_SetAllocator(PYMEM_DOMAIN_MEM, &StringAllocator);

        bool raised = !result && PyErr_ExceptionMatches(PyExc_MemoryError);
        PyErr_Clear();
        Py_XDECREF(result);
        result = PyObject_CallOneArg(loads, input);
        bool recovered = result && PyUnicode_GetLength(result) == len - 3 && PyUnicode_ReadChar(result, 0) == '\n';
        Py_XDECREF(result);
        Py_DECREF(input);
        CHECK(StringAllocFailed && raised && recovered);
    }
    Py_DECREF(loads);
    return PASSED;
}

bool run_c_tests(void) {
#if SSRJSON_IS_X64
    bool support_avx512 = SupportAvx512;
    bool support_avx2 = SupportAvx2;
#endif
    test_counter_t counter;
    ZERO_FILL(counter);

    RUN_ONE_TEST(test_string_alloc_failure);

    RUN_VECTOR_TESTS(test_fast_memcpy);
    RUN_VECTOR_TESTS(test_cvt_u8_to_u16);
    RUN_VECTOR_TESTS(test_cvt_u8_to_u32);
    RUN_VECTOR_TESTS(test_cvt_u16_to_u32);
    RUN_VECTOR_TESTS(test_ucs2_encode_3bytes_utf8);
    RUN_VECTOR_TESTS(test_ucs2_encode_2bytes_utf8);
    RUN_VECTOR_TESTS(test_ucs4_encode_3bytes_utf8);
    RUN_VECTOR_TESTS(test_ucs4_encode_2bytes_utf8);
    RUN_TESTS(test_long_back_cvt);
    RUN_TESTS(test_long_cvt);
    RUN_TESTS(test_utf8_shuffle_index_bound);

    RUN_ONE_TEST(test_ndarray_reserve_cnt_i0);
    RUN_ONE_TEST(test_ndarray_reserve_cnt_i2);
    RUN_ONE_TEST(test_ndarray_reserve_cnt_i4);

    return show_test_counter(&counter);
}

#if SSRJSON_TEST_MODULE
__attribute__((visibility("default"))) int ssrjson_run_tests(void) {
#else
int main(int argc, char **argv) {
#endif
    int ret = 0;
    PyObject *pModule = NULL;
#if !SSRJSON_TEST_MODULE
    if (!initialize_cpython()) {
        fprintf(stderr, "Fail to initialize");
        return 1;
    }
#endif
    pModule = import_ssrjson();
    if (!pModule) {
        fprintf(stderr, "Fail to import ssrjson");
        ret = 1;
        goto done;
    }
    srand((u32)time(NULL));
#if SSRJSON_IS_X64
    int info[4];
    cpuid(info, 1);
    SupportSse4 = (info[2] & (1 << 20)) != 0;
    check_avx2();
    check_avx512();
#endif
    //
    //
    bool run_test_result = run_c_tests();
    if (!run_test_result) ret = 1;

done:
    Py_XDECREF(pModule);
#if !SSRJSON_TEST_MODULE
    Py_Finalize();
#endif
    return ret;
}
