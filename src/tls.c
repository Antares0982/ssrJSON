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

#include "tls.h"
#include <assert.h>

/*==============================================================================
 * Thread local macros
 *============================================================================*/
#if defined(_POSIX_THREADS)
#    define TLS_CALLBACK
#    define DO_TLS_INIT(_key_, _destructor_) success = success && (0 == pthread_key_create(&_key_, _destructor_))
#    define DO_TLS_FREE(_key_) success = success && (0 == pthread_key_delete(_key_))
#else
#    define TLS_CALLBACK NTAPI
#    define DO_TLS_INIT(_key_, _destructor_)         \
        if (success) _key_ = FlsAlloc(_destructor_); \
        if (_key_ == FLS_OUT_OF_INDEXES) success = false
#    define DO_TLS_FREE(_key_) success = success && FlsFree(_key_)
#endif

/*==============================================================================
 * Thread local key definition
 *============================================================================*/
TLS_KEY_TYPE DecBufTlsKey;
#if !SSRJSON_GIL_ENABLED
TLS_KEY_TYPE EncStackTlsKey;
TLS_KEY_TYPE DecKeyCacheTlsKey;
#endif

/*==============================================================================
 * Thread local destructors
 *============================================================================*/
static void TLS_CALLBACK tls_simple_dtor(void *ptr) { SSRJSON_TLS_FREE(ptr); }

static void TLS_CALLBACK tls_dec_buf_dtor(void *ptr) {
    if (ptr) {
#if !SSRJSON_GIL_ENABLED
        dec_tls_t *tls_data_ptr = (dec_tls_t *)ptr;
        if (tls_data_ptr->cur_buffer) {
            if (tls_data_ptr->cur_buffer->next) {
                aligned_free(tls_data_ptr->cur_buffer->next);
                tls_data_ptr->cur_buffer->next = NULL;
            }
            aligned_free(tls_data_ptr->cur_buffer);
            tls_data_ptr->cur_buffer = NULL;
        }
#endif
        SSRJSON_TLS_FREE(ptr);
    }
}

#if !SSRJSON_GIL_ENABLED
static void TLS_CALLBACK tls_key_cache_dtor(void *ptr) {
    if (ptr) {
        PyThreadState *tstate = PyThreadState_GetUnchecked();
        if (unlikely(tstate) && Py_IsInitialized()) {
            dec_key_cache_t *key_cache_arr = ptr;
            for (usize i = 0; i < SSRJSON_KEY_CACHE_SIZE; ++i) { Py_XDECREF(key_cache_arr[i].key); }
        }
        SSRJSON_TLS_FREE(ptr);
    }
}
#endif

/*==============================================================================
 * Thread local init/free
 *============================================================================*/
bool tls_init(void) {
    bool success = true;
    DO_TLS_INIT(DecBufTlsKey, tls_dec_buf_dtor);
#if !SSRJSON_GIL_ENABLED
    DO_TLS_INIT(EncStackTlsKey, tls_simple_dtor);
    DO_TLS_INIT(DecKeyCacheTlsKey, tls_key_cache_dtor);
#endif
    return success;
}

bool tls_free(void) {
    bool success = true;
    DO_TLS_FREE(DecBufTlsKey);
#if !SSRJSON_GIL_ENABLED
    DO_TLS_FREE(EncStackTlsKey);
    DO_TLS_FREE(DecKeyCacheTlsKey);
#endif
    return success;
}
