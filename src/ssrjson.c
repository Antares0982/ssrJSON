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
#include "decode/decode_shared.h"
#include "encode/encode_typedefs.h"
#include "pythonlib.h"
#include "tls.h"
#include "version.h"

#pragma clang diagnostic ignored "-Wcast-function-type-mismatch"

#if SSRJSON_GIL_ENABLED
extern decode_cache_t _DecodeKeyCache[SSRJSON_KEY_CACHE_SIZE];
#endif

PyObject *ssrjson_Dumps(PyObject *self, PyObject *const *args, Py_ssize_t nargsf, PyObject *kwnames);
PyObject *ssrjson_DumpsToBytes(PyObject *self, PyObject *const *args, Py_ssize_t nargsf, PyObject *kwnames);
PyObject *ssrjson_Decode(PyObject *self, PyObject *const *args, Py_ssize_t nargsf, PyObject *kwnames);
PyObject *ssrjson_suppress_api_warning(PyObject *self, PyObject *args);
PyObject *ssrjson_strict_argparse(PyObject *self, PyObject *arg);
PyObject *ssrjson_write_utf8_cache(PyObject *self, PyObject *arg);
PyObject *ssrjson_setup_numpy_types(PyObject *self, PyObject *const *args, Py_ssize_t nargs);

PyObject *JSONDecodeError = NULL;
PyObject *JSONEncodeError = NULL;

int _InvalidArgChecked = !SSRJSON_SHOULD_WARN_API_USAGE;
int _NonstrictArgparse = SSRJSON_NONSTRICT_ARGPARSE;
int _WriteUTF8CacheValue = SSRJSON_WRITE_UTF8_CACHE;


static void module_free(void *m);

static int ssrjson_exec(PyObject *module);

typedef struct {
    bool counted;
} ssrjson_module_state;

// Module objects that share the process-wide state below (re-import after removal from sys.modules creates another).
static Py_ssize_t _ModuleInstanceCount = 0;
static bool _TLSInitialized = false;

static struct PyModuleDef_Slot ssrjson_slots[] = {
        {Py_mod_exec, (void *)ssrjson_exec}, // stage 2
#if PY_MINOR_VERSION >= 12
        {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_NOT_SUPPORTED}, // stage 3
#endif
#if !SSRJSON_GIL_ENABLED
        {Py_mod_gil, Py_MOD_GIL_NOT_USED}, // stage 4
#endif
        {0, NULL}};

static struct PyModuleDef moduledef = {
        PyModuleDef_HEAD_INIT,
        "ssrjson",
        0,                            /* m_doc */
        sizeof(ssrjson_module_state), /* m_size */
        NULL,                         /* m_methods */
        ssrjson_slots,                /* m_slots */
        NULL,                         /* m_traverse */
        NULL,                         /* m_clear */
        module_free                   /* m_free */
};

static void module_free(void *m) {
    ssrjson_module_state *state = PyModule_GetState((PyObject *)m);
    if (!state || !state->counted) return;
    state->counted = false;
    if (--_ModuleInstanceCount > 0) return;

#if SSRJSON_GIL_ENABLED
    for (size_t i = 0; i < SSRJSON_KEY_CACHE_SIZE; i++) {
        Py_XDECREF(_DecodeKeyCache[i].key);
        _DecodeKeyCache[i].key = NULL;
    }
#endif

    if (JSONDecodeError) {
        Py_DECREF(JSONDecodeError);
        JSONDecodeError = NULL;
    }

    if (JSONEncodeError) {
        Py_DECREF(JSONEncodeError);
        JSONEncodeError = NULL;
    }

    // Cleanup numpy types
    {
        PyTypeObject **np = (PyTypeObject **)&_NumpyTypes;
        for (int i = 0; i < NUMPY_TYPES_COUNT; i++) {
            Py_XDECREF(np[i]);
            np[i] = NULL;
        }
        Py_CLEAR(_NumpyGetters.array_struct);
        Py_CLEAR(_NumpyGetters.array_dtype);
        Py_CLEAR(_NumpyGetters.dtype_fields);
    }

    ssrjson_schema_free();

    if (unlikely(!_ssrjson_library_tls_free())) { printf("ssrjson: failed to free TLS\n"); }
    _TLSInitialized = false;
}

#if PY_MINOR_VERSION >= 13
PyTypeObject *PyNone_Type = NULL;
#endif

PyMethodDef dumps_func_def = {"dumps", (PyCFunction)ssrjson_Dumps, METH_FASTCALL | METH_KEYWORDS,
                              "dumps(obj, indent=None)\n--\n\nConverts arbitrary object recursively into JSON."};

PyMethodDef dumps_to_bytes_func_def = {"dumps_to_bytes", (PyCFunction)ssrjson_DumpsToBytes,
                                       METH_FASTCALL | METH_KEYWORDS,
                                       "dumps_to_bytes(obj, indent=None, is_write_cache=None)\n--\n\nConverts "
                                       "arbitrary object recursively into JSON."};

PyMethodDef loads_func_def = {"loads", (PyCFunction)ssrjson_Decode, METH_FASTCALL | METH_KEYWORDS,
                              "loads(s)\n--\n\nDeserializes JSON from str, bytes or bytearray.\n\n"
                              "loads(s, *, type=T) decodes straight into T, such as a dataclass or list[T]."};

PyMethodDef get_current_features_func_def = {"get_current_features", (PyCFunction)ssrjson_get_current_features,
                                             METH_NOARGS, "get_current_features()\n--\n\nGet current features."};

PyMethodDef suppress_api_warning_func_def = {
        "suppress_api_warning", (PyCFunction)ssrjson_suppress_api_warning, METH_NOARGS,
        "suppress_api_warning()\n--\n\nSuppress warning when invalid arguments received."};

PyMethodDef strict_argparse_func_def = {
        "strict_argparse", (PyCFunction)ssrjson_strict_argparse, METH_O,
        "strict_argparse(value)\n--\n\nSet strict argument parsing mode. Default is False."};

PyMethodDef write_utf8_cache_func_def = {"write_utf8_cache", (PyCFunction)ssrjson_write_utf8_cache, METH_O,
                                         "write_utf8_cache(value)\n--\n\nSet whether to write UTF-8 cache when calling "
                                         "dumps_to_bytes(). Default is True."};

PyMethodDef setup_numpy_types_func_def = {"setup_numpy_types", (PyCFunction)ssrjson_setup_numpy_types, METH_FASTCALL,
                                          "setup_numpy_types(numpy_module=None)\n--\n\nSetup numpy type support. Pass "
                                          "the numpy module or call without arguments to auto-import numpy."};

const char *_getenv_write_cache(long *out_value) {
    const char *env = getenv("SSRJSON_WRITE_UTF8_CACHE");
    if (env == NULL) {
        *out_value = SSRJSON_WRITE_UTF8_CACHE;
        return NULL;
    }
    if ((env[0] == '1' || env[0] == '0') && env[1] == 0) {
        *out_value = env[0] - '0';
        return NULL;
    }
    return "Invalid SSRJSON_WRITE_UTF8_CACHE environment variable value";
}

static int ssrjson_exec(PyObject *module) {
    int err;
    const char *err_s;
    PyObject *func;

#define RETURN_WHEN_ERR() \
    if (err < 0) { return -1; }

#define ADD_FUNC_CHECKED(_func_def_)                                   \
    {                                                                  \
        func = PyCFunction_NewEx(&_func_def_, module, module_string);  \
        if (!func) {                                                   \
            Py_DECREF(module_string);                                  \
            return -1;                                                 \
        }                                                              \
        err = PyModule_AddObjectRef(module, _func_def_.ml_name, func); \
        Py_DECREF(func);                                               \
        if (err < 0) {                                                 \
            Py_DECREF(module_string);                                  \
            return -1;                                                 \
        }                                                              \
    }

    err_s = _update_simd_features();
    if (err_s) {
        PyErr_SetString(PyExc_ImportError, err_s);
        return -1;
    }

    // Read environment variable SSRJSON_WRITE_UTF8_CACHE
    long _write_utf8_cache_value;
    err_s = _getenv_write_cache(&_write_utf8_cache_value);
    if (err_s) {
        PyErr_SetString(PyExc_ImportError, err_s);
        return -1;
    }
    _WriteUTF8CacheValue = (int)_write_utf8_cache_value;

    if (PyModule_AddStringConstant(module, "__version__", SSRJSON_VERSION) < 0) { return -1; }

    // Add: JSONDecodeError
    // The global owns the reference from PyErr_NewException; each module object adds its own.
    if (!JSONDecodeError) {
        JSONDecodeError = PyErr_NewException("ssrjson.JSONDecodeError", PyExc_ValueError, NULL);
        if (!JSONDecodeError) { return -1; }
    }

    err = PyModule_AddObjectRef(module, "JSONDecodeError", JSONDecodeError);
    RETURN_WHEN_ERR();

    // Add: JSONEncodeError
    if (!JSONEncodeError) {
        JSONEncodeError = PyErr_NewException("ssrjson.JSONEncodeError", PyExc_ValueError, NULL);
        if (!JSONEncodeError) { return -1; }
    }

    err = PyModule_AddObjectRef(module, "JSONEncodeError", JSONEncodeError);
    RETURN_WHEN_ERR();

    PyObject *module_string = PyUnicode_FromString("ssrjson");
    if (!module_string) return -1;

    ADD_FUNC_CHECKED(dumps_func_def);
    ADD_FUNC_CHECKED(dumps_to_bytes_func_def);
    ADD_FUNC_CHECKED(loads_func_def);
    ADD_FUNC_CHECKED(get_current_features_func_def);
    ADD_FUNC_CHECKED(suppress_api_warning_func_def);
    ADD_FUNC_CHECKED(strict_argparse_func_def);
    ADD_FUNC_CHECKED(write_utf8_cache_func_def);
    ADD_FUNC_CHECKED(setup_numpy_types_func_def);

    Py_DECREF(module_string);

    // TLS init.
    if (!_TLSInitialized) {
        if (unlikely(!_ssrjson_library_tls_init())) {
            PyErr_SetString(PyExc_ImportError, "Failed to initialize TLS");
            return -1;
        }
        _TLSInitialized = true;
    }

    if (ssrjson_schema_init(module) < 0) return -1;

    // codes below should not fail.
#if PY_MINOR_VERSION >= 13
    PyNone_Type = Py_TYPE(Py_None);
#endif

    _PyFastType[T_Unicode] = (u64)&PyUnicode_Type;
    _PyFastType[T_Long] = (u64)&PyLong_Type;
    _PyFastType[T_Bool] = (u64)&PyBool_Type;
    _PyFastType[T_None] = (u64)PyNone_Type;
    _PyFastType[T_Float] = (u64)&PyFloat_Type;
    _PyFastType[T_List] = (u64)&PyList_Type;
    _PyFastType[T_Dict] = (u64)&PyDict_Type;
    _PyFastType[T_Tuple] = (u64)&PyTuple_Type;

    // do ssrjson internal init.
#if SSRJSON_GIL_ENABLED
    if (_ModuleInstanceCount == 0) { memset(_DecodeKeyCache, 0, sizeof(_DecodeKeyCache)); }
#endif

    ssrjson_module_state *state = PyModule_GetState(module);
    state->counted = true;
    _ModuleInstanceCount++;
    return 0;
#undef ADD_FUNC_CHECKED
#undef RETURN_WHEN_ERR
}

PyMODINIT_FUNC PyInit_ssrjson(void) { return PyModuleDef_Init(&moduledef); }

PyObject *ssrjson_suppress_api_warning(PyObject *self, PyObject *args) {
    _InvalidArgChecked = 1;
    Py_RETURN_NONE;
}

PyObject *ssrjson_strict_argparse(PyObject *self, PyObject *arg) {
    bool value_is_true = arg == Py_True;
    bool value_is_false = arg == Py_False;
    if (unlikely(!value_is_true && !value_is_false)) {
        PyErr_SetString(PyExc_TypeError, "strict_argparse() argument must be True or False");
        return NULL;
    }
    _NonstrictArgparse = value_is_false ? 1 : 0;
    Py_RETURN_NONE;
}

PyObject *ssrjson_write_utf8_cache(PyObject *self, PyObject *arg) {
    bool value_is_true = arg == Py_True;
    bool value_is_false = arg == Py_False;
    if (unlikely(!value_is_true && !value_is_false)) {
        PyErr_SetString(PyExc_TypeError, "write_utf8_cache() argument must be True or False");
        return NULL;
    }
    _WriteUTF8CacheValue = value_is_true ? 1 : 0;
    Py_RETURN_NONE;
}

/* Store a new reference to `obj.name` in *out, or NULL if there is no such attribute.
 * Returns false with an exception set on any other error. */
static bool _get_attr_optional(PyObject *obj, const char *name, PyObject **out) {
    *out = PyObject_GetAttrString(obj, name);
    if (*out) return true;
    if (!PyErr_ExceptionMatches(PyExc_AttributeError)) return false;
    PyErr_Clear();
    return true;
}

static bool _is_getset_descr(PyObject *obj) { return obj && Py_IS_TYPE(obj, &PyGetSetDescr_Type); }

/* Fetch numpy type objects from `mod` and install them into _NumpyTypes.
 * `mod` must be a borrowed reference; this function does NOT decref it. */
force_inline PyObject *_setup_numpy_types_impl(PyObject *mod) {
    // Order matches NumpyTypes struct layout.
    // np.float64 is omitted: it is a subclass of Python float, handled by T_Float.
    static const char *attr_names[] = {
            "ndarray", "float32", "int64", "int32", "uint64", "uint32",
            "bool_",   "float16", "int16", "int8",  "uint16", "uint8",
    };

    static_assert(sizeof(attr_names) / sizeof(attr_names[0]) == NUMPY_TYPES_COUNT,
                  "attr_names count must match NumpyTypes fields");

    NumpyTypes tmp = {0};
    PyTypeObject **tp = (PyTypeObject **)&tmp;
    int filled = 0;

    for (int i = 0; i < NUMPY_TYPES_COUNT; i++) {
        PyObject *obj = PyObject_GetAttrString(mod, attr_names[i]);
        if (unlikely(!obj)) { goto fail; }
        if (unlikely(!PyType_Check(obj))) {
            PyErr_Format(PyExc_TypeError, "numpy.%s is not a type object", attr_names[i]);
            Py_DECREF(obj);
            goto fail;
        }
        tp[i] = (PyTypeObject *)obj;
        filled = i + 1;
    }

    // Keep only C-level getters, so encoding an ndarray never runs Python code.
    NumpyGetters getters = {0};
    {
        PyObject *dtype_type = NULL;
        if (unlikely(!_get_attr_optional(mod, "dtype", &dtype_type))) { goto fail; }
        if (dtype_type && !PyType_Check(dtype_type)) { Py_CLEAR(dtype_type); }
        if (unlikely(!_get_attr_optional((PyObject *)tmp.ndarray, "__array_struct__", &getters.array_struct) ||
                     !_get_attr_optional((PyObject *)tmp.ndarray, "dtype", &getters.array_dtype) ||
                     (dtype_type && !_get_attr_optional(dtype_type, "fields", &getters.dtype_fields)))) {
            Py_XDECREF(dtype_type);
            goto fail_getters;
        }
        Py_XDECREF(dtype_type);
        if (!_is_getset_descr(getters.array_struct) || !_is_getset_descr(getters.array_dtype) ||
            !_is_getset_descr(getters.dtype_fields)) {
            Py_CLEAR(getters.array_struct);
            Py_CLEAR(getters.array_dtype);
            Py_CLEAR(getters.dtype_fields);
        }
    }

    // Release old references then install new ones
    PyTypeObject **np = (PyTypeObject **)&_NumpyTypes;
    for (int i = 0; i < NUMPY_TYPES_COUNT; i++) { Py_XDECREF(np[i]); }
    _NumpyTypes = tmp;
    NumpyGetters old_getters = _NumpyGetters;
    _NumpyGetters = getters;
    Py_XDECREF(old_getters.array_struct);
    Py_XDECREF(old_getters.array_dtype);
    Py_XDECREF(old_getters.dtype_fields);

    Py_RETURN_NONE;

fail_getters:
    Py_XDECREF(getters.array_struct);
    Py_XDECREF(getters.array_dtype);
    Py_XDECREF(getters.dtype_fields);
fail:
    for (int j = 0; j < filled; j++) { Py_DECREF(tp[j]); }
    return NULL;
}

PyObject *ssrjson_setup_numpy_types(PyObject *self, PyObject *const *args, Py_ssize_t nargs) {
    if (nargs == 0) {
        PyObject *mod = PyImport_ImportModule("numpy");
        if (unlikely(!mod)) { return NULL; }
        PyObject *ret = _setup_numpy_types_impl(mod);
        Py_DECREF(mod);
        return ret;
    }
    if (nargs == 1) {
        if (unlikely(!PyModule_Check(args[0]))) {
            PyErr_SetString(PyExc_TypeError, "setup_numpy_types() argument must be a module");
            return NULL;
        }
        return _setup_numpy_types_impl(args[0]);
    }
    PyErr_SetString(PyExc_TypeError, "setup_numpy_types() takes at most 1 argument");
    return NULL;
}

void handle_unexpected_kw(const char *func_name, PyObject *kwname) {
    PyObject *ascii_repr = PyObject_ASCII(kwname);
    if (ascii_repr) {
        const char *ascii_repr_str = PyUnicode_AsUTF8(ascii_repr);
        if (ascii_repr_str) {
            PyErr_Format(PyExc_TypeError, "%s() got an unexpected keyword argument '%s'", func_name, ascii_repr_str);
        }
        Py_DECREF(ascii_repr);
    }
    assert(PyErr_Occurred());
}
