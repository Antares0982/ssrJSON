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

#ifndef SSRJSON_DECODE_UTF8_ENTRY_H
#define SSRJSON_DECODE_UTF8_ENTRY_H

/* loads_bytes precedes root template instantiation. */
#include "str.h"
//
#include "decode/num/num.h"
#include "decode/shared.h"
#include "decode/ucs/tools.h"
#include "root.h"
#include "simd/memcpy.h"
#include "ssrjson.h"

/** Read single value JSON document. */
simd_noinline PyObject *dec_utf8_root_single(dec_buf_t *decoder_context, const u8 *dat, usize len kc_param) {
#define return_err(_pos, _type, _msg)                                                             \
    do {                                                                                          \
        if (_type == JsonDecodeError) {                                                           \
            PyErr_Format(JsonDecodeError, "%s, at position %zu", _msg, ((u8 *)_pos) - (u8 *)dat); \
        } else {                                                                                  \
            PyErr_SetString(_type, _msg);                                                         \
        }                                                                                         \
        goto fail_cleanup;                                                                        \
    } while (0)

    const u8 *cur = (const u8 *)dat;
    const u8 *const end = cur + len;

    PyObject *ret = NULL;

    if (char_is_number(*cur)) {
        ret = dec_read_num_u8(&cur, end);
        if (likely(ret)) goto single_end;
        goto fail_number;
    }
    if (*cur == '"') {
        u8 *write_buffer;
        bool need_dealloc = false;
        if (unlikely(!check_and_reserve_bytes_str_buffer(decoder_context, (ssize)len, &write_buffer, &need_dealloc))) {
            goto fail_alloc;
        }
        ret = dec_utf8_read_str_val(&cur, write_buffer, end kc_arg);
        free_bytes_str_buffer(write_buffer, need_dealloc);
        if (likely(ret)) goto single_end;
        goto fail_string;
    }
    if (*cur == 't') {
        if (likely(dec_read_true_u8(&cur, end))) {
            Py_Immortal_IncRef(Py_True);
            ret = Py_True;
            goto single_end;
        }
        goto fail_literal_true;
    }
    if (*cur == 'f') {
        if (likely(dec_read_false_u8(&cur, end))) {
            Py_Immortal_IncRef(Py_False);
            ret = Py_False;
            goto single_end;
        }
        goto fail_literal_false;
    }
    if (*cur == 'n') {
        if (likely(dec_read_null_u8(&cur, end))) {
            Py_Immortal_IncRef(Py_None);
            ret = Py_None;
            goto single_end;
        }
        if (dec_read_nan_u8(&cur, end)) {
            ret = PyFloat_FromDouble(fabs(Py_NAN));
            if (likely(ret)) goto single_end;
        }
        goto fail_literal_null;
    }
    {
        ret = dec_read_inf_nan_u8(false, &cur, end);
        if (likely(ret)) goto single_end;
    }
    goto fail_character;

single_end:
    assert(ret);
    if (unlikely(cur < end)) {
        while (char_is_space(*cur)) cur++;
        if (unlikely(cur < end)) goto fail_garbage;
    }
    return ret;

fail_string:
    return_err(cur, JsonDecodeError, "invalid string");
fail_number:
    return_err(cur, JsonDecodeError, "invalid number");
fail_alloc:
    return_err(cur, PyExc_MemoryError, "memory allocation failed");
fail_literal_true:
    return_err(cur, JsonDecodeError, "invalid literal, expected a valid literal such as 'true'");
fail_literal_false:
    return_err(cur, JsonDecodeError, "invalid literal, expected a valid literal such as 'false'");
fail_literal_null:
    return_err(cur, JsonDecodeError, "invalid literal, expected a valid literal such as 'null'");
fail_character:
    return_err(cur, JsonDecodeError, "unexpected character, expected a valid root value");
fail_garbage:
    return_err(cur, JsonDecodeError, "unexpected content after document");
fail_cleanup:
    Py_XDECREF(ret);
    return NULL;
#undef return_err
}

finline bool dec_utf8_skip_leading_ws(char **buffer_addr, ssize *len_addr) {
    /* skip empty contents before json document */
    if (unlikely(char_is_space_or_comment(**buffer_addr))) {
        if (likely(char_is_space(**buffer_addr))) {
            do {
                *buffer_addr = *buffer_addr + 1;
                *len_addr = (*len_addr) - 1;
            } while (char_is_space(**buffer_addr));
        }
        if (unlikely(*len_addr <= 0)) {
            PyErr_Format(JsonDecodeError, "input data is empty");
            return false;
        }
    }
    return true;
}

/* Preserve alignment and SIMD tail padding. */
finline void dec_utf8_alloc_src_buf(dec_buf_t *decoder_context, ssize len, bool *dynamic, u8 **buffer) {
    if (unlikely(len > (ssize)SSR_SSIZE_MAX - 3 * SSRJSON_MEMCPY_SIMD_SIZE - 4)) {
        PyErr_NoMemory();
        *buffer = NULL;
        return;
    }
    ssize required_size = size_align_up(len + 2 * SSRJSON_MEMCPY_SIMD_SIZE + 4, SSRJSON_MEMCPY_SIMD_SIZE);
    if (unlikely(required_size > SSRJSON_STRING_BUFFER_SIZE)) {
        *buffer = aligned_malloc(SSRJSON_MEMCPY_SIMD_SIZE, required_size);
        if (unlikely(!*buffer)) {
            PyErr_NoMemory();
            return;
        }
        *dynamic = true;
    } else {
        *buffer = decoder_context->decoder_ctx_bytes_src_buffer;
        *dynamic = false;
    }
}

finline bool dec_utf8_is_pretty(const u8 *buffer, ssize len) {
    if (len > 3) {
        // check if can use pretty read
        u8 second, third;
        second = buffer[1];
        third = buffer[2];
        if (second == '\n' || third == '\n') {
            // likely to hit
            return true;
        }
        if (char_is_space(second) && char_is_space(third)) { return true; }
    }
    return false;
}

simd_noinline PyObject *dec_utf8_entry(dec_buf_t *decoder_context, char *_buffer, ssize len,
                                       schema_node_t *schema kc_param) {
    if (unlikely(!len)) {
        PyErr_Format(JsonDecodeError, "input data is empty");
        return NULL;
    }

    assert(_buffer);
    assert(len > 0);

    if (!dec_utf8_skip_leading_ws(&_buffer, &len)) { return NULL; }

    u8 *_new_buffer;
    bool is_dynamic;
    dec_utf8_alloc_src_buf(decoder_context, len, &is_dynamic, &_new_buffer);
    if (!_new_buffer) {
        PyErr_NoMemory();
        return NULL;
    }
    u8 *buffer;
    {
        uptr _buffer_int = (uptr)_buffer;
        usize align_offset = (_buffer_int & (SSRJSON_MEMCPY_SIMD_SIZE - 1));
        buffer = _new_buffer + align_offset;
        fast_memcpy_aligned((void *)buffer, (const void *)_buffer, (usize)len);
    }

    u8 *const end = buffer + len;
    *end = 0;
    PyObject *ret;

    /* read json document */
    if (schema) {
        ret = dec_utf8_typed(decoder_context, buffer, len, schema kc_arg);
    } else if (likely(char_is_container(*buffer))) {
        if (dec_utf8_is_pretty(buffer, len)) {
            ret = dec_utf8_root_pretty(decoder_context, buffer, len kc_arg);
        } else {
            ret = dec_utf8_root_minify(decoder_context, buffer, len kc_arg);
        }
    } else {
        ret = dec_utf8_root_single(decoder_context, buffer, len kc_arg);
    }

    if (is_dynamic) aligned_free(_new_buffer);
    return ret;
}

#endif // SSRJSON_DECODE_UTF8_ENTRY_H
