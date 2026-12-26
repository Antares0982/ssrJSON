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

#include "dispatch.h"
#include "ssrjson.h"


#define IMPL_MULTILIB_FUNCTION_INTERFACE(_func_name_, _disp_var_) cat2(_func_name_, t) _disp_var_;

IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_dumps, DumpsDispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_loads, LoadsDispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_dumps_to_bytes, DumpsToBytesDispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_cvt_u16_u32, CvtU16ToU32Dispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_cvt_u8_u32, CvtU8ToU32Dispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_cvt_u8_u16, CvtU8ToU16Dispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_cvt_u32_u16, CvtU32ToU16Dispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_cvt_u32_u8, CvtU32ToU8Dispatch)
IMPL_MULTILIB_FUNCTION_INTERFACE(ssrjson_cvt_u16_u8, CvtU16ToU8Dispatch)

#if SSRJSON_IS_X64


int CurrentSimdLevel = -1;

const char *_update_simd_features(void) {
    const char *err = NULL;
    X86SIMDFeatureLevel simd_feature = get_simd_feature();
    switch (simd_feature) {
        case X86SIMDFeatureLevelScalar: {
            BATCH_SET_INTERFACE(scalar);
            break;
        }
        case X86SIMDFeatureLevelSSE4_2: {
            BATCH_SET_INTERFACE(sse4_2);
            break;
        }
        case X86SIMDFeatureLevelAVX2: {
            BATCH_SET_INTERFACE(avx2);
            break;
        }
        case X86SIMDFeatureLevelAVX512: {
            BATCH_SET_INTERFACE(avx512);
            break;
        }
        default: {
            assert(false);
        }
    }
    // mark as ready
    CurrentSimdLevel = (int)simd_feature;
    return err;
}

MAKE_FORWARD_PYFASTFUNCTION_IMPL(ssrjson_dumps, DumpsDispatch)
MAKE_FORWARD_PYFASTFUNCTION_IMPL(ssrjson_loads, LoadsDispatch)
MAKE_FORWARD_PYFASTFUNCTION_IMPL(ssrjson_dumps_to_bytes, DumpsToBytesDispatch)

PyObject *ssrjson_get_current_features(PyObject *self, PyObject *args) {
    int err;
    PyObject *ret = PyDict_New();
    if (!ret) return NULL;
    // Only x86-64 has multiple SIMD levels
    err = PyDict_SetItemString(ret, "multi_lib", Py_True);
    if (err) goto fail;
    PyObject *write_cache_bool = WriteUtf8Cache ? Py_True : Py_False;
    err = PyDict_SetItemString(ret, "write_utf8_cache", write_cache_bool);
    if (err) goto fail;
    PyObject *strict_argparse_bool = NonstrictArgparse ? Py_False : Py_True;
    err = PyDict_SetItemString(ret, "strict_arg_parse", strict_argparse_bool);
    if (err) goto fail;
    err = PyDict_SetItemString(ret, "free_threading", SSRJSON_GIL_ENABLED ? Py_False : Py_True);
    if (err) goto fail;
    err = PyDict_SetItemString(
            ret, "lockfree", (!SSRJSON_GIL_ENABLED && SSRJSON_FREE_THREADING_LOCKFREE) ? Py_True : Py_False);
    if (err) goto fail;
#    ifdef SSRJSON_PGO_USE
    err = PyDict_SetItemString(ret, "pgo", Py_True);
#    else
    err = PyDict_SetItemString(ret, "pgo", Py_False);
#    endif
    if (err) goto fail;

#    define DICT_SET_STRING_ITEM(_k_, _v_)               \
        do {                                             \
            PyObject *val = PyUnicode_FromString((_v_)); \
            if (!val) goto fail;                         \
            err = PyDict_SetItemString(ret, (_k_), val); \
            Py_DECREF(val);                              \
            if (err) goto fail;                          \
        } while (0)
    switch (CurrentSimdLevel) {
        case X86SIMDFeatureLevelScalar: {
            DICT_SET_STRING_ITEM("simd", "SCALAR");
            break;
        }
        case X86SIMDFeatureLevelSSE4_2: {
            DICT_SET_STRING_ITEM("simd", "SSE4.2");
            break;
        }
        case X86SIMDFeatureLevelAVX2: {
            DICT_SET_STRING_ITEM("simd", "AVX2");
            break;
        }
        case X86SIMDFeatureLevelAVX512: {
            DICT_SET_STRING_ITEM("simd", "AVX512");
            break;
        }
        default: {
            DICT_SET_STRING_ITEM("simd", "Unknown");
            break;
        }
    }
    return ret;
fail:;
    Py_DECREF(ret);
    return NULL;
}
#else // SSRJSON_IS_X64
static_assert(false, "multilib not supported on this platform");
#endif
