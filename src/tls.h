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

#ifndef SSRJSON_TLS_H
#define SSRJSON_TLS_H

#include "config.h"
//
#include "decode/shared.h"
#if !SSRJSON_GIL_ENABLED
#    include "encode/types.h"
#endif

#if defined(_POSIX_THREADS)
#    include <pthread.h>
#    define TLS_KEY_TYPE pthread_key_t
#elif defined(NT_THREADS)
#    define WIN32_LEAN_AND_MEAN
#    include <windows.h>
#    define TLS_KEY_TYPE DWORD
#else
#    error "Unknown thread model"
#endif
// malloc, free. Default to standard library.
#ifndef SSRJSON_TLS_MALLOC
#    define SSRJSON_TLS_MALLOC(size) malloc((size))
#endif
#ifndef SSRJSON_TLS_CALLOC
#    define SSRJSON_TLS_CALLOC(count, size) calloc((count), (size))
#endif
#ifndef SSRJSON_TLS_FREE
#    define SSRJSON_TLS_FREE(ptr) free((ptr))
#endif

/*==============================================================================
 * TLS related macros
 *============================================================================*/
#if defined(_POSIX_THREADS)
#    define SSRJSON_DECLARE_TLS_GETTER(_key, TLS_GETTER_NAME) \
        finline void *TLS_GETTER_NAME(void) { return pthread_getspecific((_key)); }
#    define SSRJSON_DECLARE_TLS_SETTER(_key, TLS_SETTER_NAME) \
        finline bool TLS_SETTER_NAME(void *ptr) { return 0 == pthread_setspecific(_key, ptr); }
#else
#    define SSRJSON_DECLARE_TLS_GETTER(_key, TLS_GETTER_NAME) \
        finline void *TLS_GETTER_NAME(void) { return FlsGetValue((_key)); }
#    define SSRJSON_DECLARE_TLS_SETTER(_key, TLS_SETTER_NAME) \
        finline bool TLS_SETTER_NAME(void *ptr) { return FlsSetValue(_key, ptr); }
#endif

/*==============================================================================
 * TLS related API
 *============================================================================*/
bool tls_init(void);
bool tls_free(void);

/*==============================================================================
 * Thread local decode buffers
 *============================================================================*/
extern TLS_KEY_TYPE DecBufTlsKey;

SSRJSON_DECLARE_TLS_GETTER(DecBufTlsKey, tls_get_dec_buf_list)
SSRJSON_DECLARE_TLS_SETTER(DecBufTlsKey, tls_set_dec_buf_list)

finline dec_tls_t *tls_get_decoder_data(void) {
    void *value = tls_get_dec_buf_list();
    if (unlikely(value == NULL)) {
        value = SSRJSON_TLS_MALLOC(sizeof(dec_tls_t));
        if (unlikely(value == NULL)) return NULL;
        memset(value, 0, sizeof(dec_tls_t));
        bool succ = tls_set_dec_buf_list(value);
        if (unlikely(!succ)) {
            SSRJSON_TLS_FREE(value);
            return NULL;
        }
    }
    return (dec_tls_t *)value;
}

/*==============================================================================
 * Thread local encoder container buffer
 *============================================================================*/
#if !SSRJSON_GIL_ENABLED

extern TLS_KEY_TYPE EncStackTlsKey;

SSRJSON_DECLARE_TLS_GETTER(EncStackTlsKey, tls_get_enc_stack)
SSRJSON_DECLARE_TLS_SETTER(EncStackTlsKey, tls_set_enc_stack)

finline enc_ctn_t *get_encode_obj_stack_buffer(void) {
    void *value = tls_get_enc_stack();
    if (unlikely(value == NULL)) {
        value = SSRJSON_TLS_MALLOC(sizeof(enc_ctn_t) * SSRJSON_ENCODE_MAX_RECURSION);
        if (unlikely(value == NULL)) return NULL;
        // memset(value, 0, sizeof(DecoderTLSData));
        bool succ = tls_set_enc_stack(value);
        if (unlikely(!succ)) {
            SSRJSON_TLS_FREE(value);
            return NULL;
        }
    }
    return (enc_ctn_t *)value;
}
#endif

/*==============================================================================
 * Thread local decoder key cache
 *============================================================================*/
#if !SSRJSON_GIL_ENABLED
extern TLS_KEY_TYPE DecKeyCacheTlsKey;

SSRJSON_DECLARE_TLS_GETTER(DecKeyCacheTlsKey, tls_get_key_cache)
SSRJSON_DECLARE_TLS_SETTER(DecKeyCacheTlsKey, tls_set_key_cache)

finline dec_key_cache_t *get_tls_decoder_key_cache(void) {
    void *value = tls_get_key_cache();
    if (unlikely(value == NULL)) {
        value = SSRJSON_TLS_CALLOC(SSRJSON_KEY_CACHE_SIZE, sizeof(dec_key_cache_t));
        if (unlikely(value == NULL)) return NULL;
        bool succ = tls_set_key_cache(value);
        if (unlikely(!succ)) {
            SSRJSON_TLS_FREE(value);
            return NULL;
        }
    }
    return (dec_key_cache_t *)value;
}
#endif

#endif // SSRJSON_TLS_H
