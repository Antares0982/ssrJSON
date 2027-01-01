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
#    ifndef CTX_BITS
#        define COMPILE_CONTEXT_DECODE
#        include "root.h"
#        define CTX_BITS SIMD_BITS
#        define CTX_U 0
#        define CTX_R 1
#    endif
#endif

#ifndef CTX_BITS
#    error "CTX_BITS is not defined"
#endif
#ifndef CTX_U
#    error "CTX_U is not defined"
#endif
#ifndef CTX_R
#    error "CTX_R is not defined"
#endif

#include "ctx/enter.h"

finline bool u_fn(check_and_reserve_str_buffer)(dec_buf_t *decoder_context, ssize len, src_t **buffer_head_addr,
                                                bool *need_dealloc) {
    // consider the max length of the buffer we need
    // assume that each string has an escape of ucs4, we need buffer with size
    // sizeof(ucs4) * len == 4 * len
    // reserve additional _TailPadding bytes before and after the buffer for convenience,
    // i.e. additional 2 * _TailPadding bytes
    if (len > ((ssize)SSR_SSIZE_MAX - TAIL_PAD * 2) / 4) { return false; }
    static_assert(((ssize)SSRJSON_STRING_BUFFER_SIZE - TAIL_PAD * 2) > 4,
                  "((Py_ssize_t)SSRJSON_STRING_BUFFER_SIZE - 128) > 4");
    ssize new_buffer_size = 4 * len + 2 * TAIL_PAD;
    if (new_buffer_size > SSRJSON_STRING_BUFFER_SIZE) {
        u8 *new_buffer = (u8 *)SSRJSON_MALLOC(new_buffer_size);
        if (!new_buffer) return false;
        *buffer_head_addr = (src_t *)(new_buffer + TAIL_PAD);
        *need_dealloc = true;
    } else {
        *buffer_head_addr = (src_t *)(decoder_context->decoder_ctx_temp_buffer + TAIL_PAD);
        *need_dealloc = false;
    }
    return true;
}

/** Read single value JSON document. */
simd_noinline PyObject *u_fn(dec_ucs_root_single)(dec_buf_t *decoder_context, const src_t *dat, ssize len kc_param) {
#define return_err(_pos, _type, _msg)                                                            \
    do {                                                                                         \
        if (_type == JsonDecodeError) {                                                          \
            PyErr_Format(JsonDecodeError, "%s, at position %zu", _msg, (usize)((_pos) - (dat))); \
        } else {                                                                                 \
            PyErr_SetString(_type, _msg);                                                        \
        }                                                                                        \
        goto fail_cleanup;                                                                       \
    } while (0)

    assert(len > 0);
    //
    const src_t *cur = dat;
    const src_t *const end = cur + len;

    PyObject *ret = NULL;

    if (*cur <= U8MAX && char_is_number(*cur)) {
        ret = r_fn(dec_read_num)(&cur, end);
        if (likely(ret)) goto single_end;
        goto fail_number;
    }
    if (*cur == '"') {
        // u8 *write_buffer;
        src_t *string_buffer_head;
        bool need_dealloc = false;
        if (unlikely(!u_fn(check_and_reserve_str_buffer)(decoder_context, len, &string_buffer_head, &need_dealloc))) {
            goto fail_alloc;
        }
        cur++;
        ret = u_fn(dec_ucs_read_str)(&cur, end, string_buffer_head, false kc_arg);
        if (need_dealloc) { SSRJSON_FREE((void *)((u8 *)string_buffer_head - TAIL_PAD)); }
        if (likely(ret)) goto single_end;
        goto fail_string;
    }
    if (*cur == 't') {
        if (likely(r_fn(dec_read_true)(&cur, end))) {
            Py_Immortal_IncRef(Py_True);
            ret = Py_True;
            goto single_end;
        }
        goto fail_literal_true;
    }
    if (*cur == 'f') {
        if (likely(r_fn(dec_read_false)(&cur, end))) {
            Py_Immortal_IncRef(Py_False);
            ret = Py_False;
            goto single_end;
        }
        goto fail_literal_false;
    }
    if (*cur == 'n') {
        if (likely(r_fn(dec_read_null)(&cur, end))) {
            Py_Immortal_IncRef(Py_None);
            ret = Py_None;
            goto single_end;
        }
        if (r_fn(dec_read_nan)(&cur, end)) {
            ret = PyFloat_FromDouble(fabs(Py_NAN));
            if (likely(ret)) goto single_end;
        }
        goto fail_literal_null;
    }
    {
        ret = r_fn(dec_read_inf_nan)(false, &cur, end);
        if (likely(ret)) goto single_end;
    }
    goto fail_character;

single_end:
    assert(ret);
    if (unlikely(cur < end)) {
        if (*cur == ' ') sr_fn(fast_skip_spaces)(&cur, end);
        if (*cur <= U8MAX && char_is_space(*cur)) {
            do { cur++; } while (*cur <= U8MAX && char_is_space(*cur));
        }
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

finline bool u_fn(dec_ucs_is_pretty)(const src_t *buffer, const src_t *end) {
    if (end - buffer > 3) {
        // check if can use pretty read
        src_t second, third;
        second = buffer[1];
        third = buffer[2];
        if (second == '\n' || third == '\n') {
            // likely to hit
            return true;
        }
        if (second <= U8MAX && third <= U8MAX && char_is_space(second) && char_is_space(third)) { return true; }
    }
    return false;
}

simd_noinline PyObject *u_fn(dec_ucs_entry)(dec_buf_t *decoder_context, PyUnicodeObject *in_unicode,
                                            schema_node_t *schema kc_param) {
    // some checks
    assert(in_unicode);
    PyASCIIObject *ascii_head = py_ascii(in_unicode);
    assert((ascii_head->state.ascii ? 0 : ascii_head->state.kind) == CTX_U);
    if (unlikely(!ascii_head->length)) {
        PyErr_Format(JsonDecodeError, "input data is empty");
        return NULL;
    }
    assert(ascii_head->state.compact);
#if CTX_U > 0
    const src_t *buffer = cast(src_t *, py_compact(in_unicode) + 1);
#else
    const src_t *buffer = cast(src_t *, ascii_head + 1);
#endif
    assert(buffer);
    assert(ascii_head->length > 0);

    const src_t *const end = buffer + ascii_head->length;
    PyObject *ret;
    assert(*end == 0);

    /* skip empty contents before json document */
    if (unlikely(*buffer <= U8MAX && char_is_space_or_comment(*buffer))) {
        if (likely(*buffer <= U8MAX && char_is_space(*buffer))) {
            while ((*++buffer) <= U8MAX && char_is_space(*buffer));
        }
        if (unlikely(buffer >= end)) {
            PyErr_Format(JsonDecodeError, "input data is empty");
            return NULL;
        }
    }

    /* read json document */
    if (schema) {
        ret = u_fn(dec_ucs_typed)(decoder_context, buffer, end - buffer, schema kc_arg);
    } else if (likely(*buffer <= U8MAX && char_is_container(*buffer))) {
        if (u_fn(dec_ucs_is_pretty)(buffer, end)) {
            ret = u_fn(dec_ucs_root_pretty)(decoder_context, buffer, end - buffer kc_arg);
        } else {
            ret = u_fn(dec_ucs_root_minify)(decoder_context, buffer, end - buffer kc_arg);
        }
    } else {
        ret = u_fn(dec_ucs_root_single)(decoder_context, buffer, end - buffer kc_arg);
    }

    return ret;
}

#include "ctx/leave.h"
