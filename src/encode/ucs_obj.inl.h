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
#        define COMPILE_CONTEXT_ENCODE
#        include "encode/ndarray/ndarray.h"
#        include "num.h"
#        include "shared.h"
#        include "states.h"
#        include "tls.h"
#        include "ucs_str.h"
#        include "writers.h"
#        define CTX_U 0
#        define CTX_R 1
#        define CTX_W 1
#        define CTX_I 0
#    endif
#endif

#ifndef CTX_U
#    error "CTX_U is not defined"
#endif
#ifndef CTX_R
#    error "CTX_R is not defined"
#endif
#ifndef CTX_W
#    error "CTX_W is not defined"
#endif
#ifndef CTX_I
#    error "CTX_I is not defined"
#endif

#include "ctx/enter.h"


#define write_indent_return_if_fail(                                                                    \
        _writer_, _u_buf_info_, _cur_nested_depth_, _is_in_obj_, _additional_reserve_count_)            \
    do {                                                                                                \
        (_writer_) = iw_fn(unicode_indent_writer)(                                                      \
                (_writer_), _u_buf_info_, _cur_nested_depth_, _is_in_obj_, _additional_reserve_count_); \
        if (unlikely(!(_writer_))) return NULL;                                                         \
    } while (0)

finline nofail EncodeUnicodeWriter iu_fn(prepare_unicode_write)(PyObject *obj, EncodeUnicodeWriter writer,
                                                                EncodeUBufInfo *u_buf_info,
                                                                EncodeUnicodeInfo *restrict unicode_info,
                                                                usize *out_len, unsigned int *read_pykind,
                                                                unsigned int *write_kind, const void **src_addr,
                                                                ct_arg bool is_compact) {
    usize out_len_val = (usize)PyUnicode_GET_LENGTH(obj);
    *out_len = out_len_val;
    unsigned int r_kind_val = PyUnicode_KIND(obj);
    *read_pykind = r_kind_val;
    bool is_ascii = PyUnicode_IS_ASCII(obj);
    *src_addr = get_src_voidp(obj, is_ascii, is_compact);

    // to eliminate redundant instructions when checking pykind
    assume(r_kind_val == 1 || r_kind_val == 2 || r_kind_val == 4);

#if CTX_U == 4
    *write_kind = 4;
#elif CTX_U == 2
    if (likely(r_kind_val & 3)) {
        assume(r_kind_val == 1 || r_kind_val == 2);
        *write_kind = 2;
    } else {
        assume(r_kind_val == 4);
        writer = memorize_ucs2_to_ucs4(writer, u_buf_info, unicode_info);
        *write_kind = 4;
    }
#elif CTX_U == 1
    if (likely(r_kind_val == 1)) {
        *write_kind = 1;
    } else if (r_kind_val == 2) {
        writer = memorize_ucs1_to_ucs2(writer, u_buf_info, unicode_info);
        *write_kind = 2;
    } else {
        assume(r_kind_val == 4);
        writer = memorize_ucs1_to_ucs4(writer, u_buf_info, unicode_info);
        *write_kind = 4;
    }
#elif CTX_U == 0
    if (likely(r_kind_val == 1 && is_ascii)) {
        *write_kind = 0;
    } else if (r_kind_val == 2) {
        writer = memorize_ascii_to_ucs2(writer, u_buf_info, unicode_info);
        *write_kind = 2;
    } else if (r_kind_val == 4) {
        writer = memorize_ascii_to_ucs4(writer, u_buf_info, unicode_info);
        *write_kind = 4;
    } else {
        assume(r_kind_val == 1 && !is_ascii);
        writer = memorize_ascii_to_ucs1(writer, u_buf_info, unicode_info);
        *write_kind = 1;
    }
#endif
    return writer;
}

#if CTX_U < 4
finline EncodeUnicodeWriter iu_fn(u_buf_apd_key_distribute2)(EncodeUnicodeWriter writer, EncodeUBufInfo *u_buf_info,
                                                             ssize cur_nested_depth, usize len, unsigned int pykind,
                                                             const void *src_voidp, ct_arg bool is_compact) {
#    if CTX_U == 2
    if (pykind == 1) {
        const u8 *src = src_voidp;
        return i_fn(u_buf_apd_key_u8_u16)(src, len, dst_u16(writer), u_buf_info, cur_nested_depth, is_compact);
    } else {
#    endif
        assert(pykind == 2);
        const u16 *src = src_voidp;
        return i_fn(u_buf_apd_key_u16_u16)(src, len, dst_u16(writer), u_buf_info, cur_nested_depth, is_compact);
#    if CTX_U == 2
    }
#    endif
    return writer;
}
#endif

finline EncodeUnicodeWriter iu_fn(u_buf_apd_key_distribute4)(EncodeUnicodeWriter writer, EncodeUBufInfo *u_buf_info,
                                                             ssize cur_nested_depth, usize len, unsigned int pykind,
                                                             const void *src_voidp, ct_arg bool is_compact) {
#if CTX_R == 4
    if (pykind == 1) {
        const u8 *src = src_voidp;
        return i_fn(u_buf_apd_key_u8_u32)(src, len, dst_u32(writer), u_buf_info, cur_nested_depth, is_compact);
    } else if (pykind == 2) {
        const u16 *src = src_voidp;
        return i_fn(u_buf_apd_key_u16_u32)(src, len, dst_u32(writer), u_buf_info, cur_nested_depth, is_compact);
    } else {
#endif
        assert(pykind == 4);
        const u32 *src = src_voidp;
        return i_fn(u_buf_apd_key_u32_u32)(src, len, dst_u32(writer), u_buf_info, cur_nested_depth, is_compact);
#if CTX_R == 4
    }
#endif
    return writer;
}

finline EncodeUnicodeWriter iu_fn(u_buf_apd_key_wrapped)(PyObject *key, EncodeUnicodeWriter writer,
                                                         EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info,
                                                         ssize cur_nested_depth, ct_arg bool is_compact) {
    usize len;
    unsigned int pykind, write_kind;
    const void *src_voidp;
    writer = iu_fn(prepare_unicode_write)(
            key, writer, u_buf_info, unicode_info, &len, &pykind, &write_kind, &src_voidp, is_compact);

    // compile-time optimized
    switch (ct_if(write_kind)) {
#if CTX_U < 1
        case 0:
#endif
#if CTX_U < 2
        case 1: {
            return i_fn(u_buf_apd_key_u8_u8)(src_voidp, len, dst_u8(writer), u_buf_info, cur_nested_depth, is_compact);
        }
#endif
#if CTX_U < 4
        case 2: {
            return iu_fn(u_buf_apd_key_distribute2)(
                    writer, u_buf_info, cur_nested_depth, len, pykind, src_voidp, is_compact);
        }
#endif
        case 4: {
            return iu_fn(u_buf_apd_key_distribute4)(
                    writer, u_buf_info, cur_nested_depth, len, pykind, src_voidp, is_compact);
        }
        default: {
            unreachable();
            return NULL;
        }
    }
}

#if CTX_U < 4
finline EncodeUnicodeWriter iu_fn(u_buf_apd_str_distribute2)(EncodeUnicodeWriter writer, EncodeUBufInfo *u_buf_info,
                                                             ssize cur_nested_depth, usize len, unsigned int pykind,
                                                             bool is_in_obj, const void *src_voidp,
                                                             ct_arg bool is_compact) {
#    if CTX_U == 2
    if (pykind == 1) {
        const u8 *src = src_voidp;
        return i_fn(u_buf_apd_str_u8_u16)(
                dst_u16(writer), src, len, u_buf_info, cur_nested_depth, is_in_obj, is_compact);
    } else {
#    endif
        assert(pykind == 2);
        const u16 *src = src_voidp;
        return i_fn(u_buf_apd_str_u16_u16)(
                dst_u16(writer), src, len, u_buf_info, cur_nested_depth, is_in_obj, is_compact);
#    if CTX_U == 2
    }
#    endif
    return writer;
}
#endif

finline EncodeUnicodeWriter iu_fn(u_buf_apd_str_distribute4)(EncodeUnicodeWriter writer, EncodeUBufInfo *u_buf_info,
                                                             ssize cur_nested_depth, usize len, unsigned int pykind,
                                                             bool is_in_obj, const void *src_voidp,
                                                             ct_arg bool is_compact) {
#if CTX_U == 4
    if (pykind == 1) {
        const u8 *src = src_voidp;
        return i_fn(u_buf_apd_str_u8_u32)(
                dst_u32(writer), src, len, u_buf_info, cur_nested_depth, is_in_obj, is_compact);
    } else if (pykind == 2) {
        const u16 *src = src_voidp;
        return i_fn(u_buf_apd_str_u16_u32)(
                dst_u32(writer), src, len, u_buf_info, cur_nested_depth, is_in_obj, is_compact);
    } else {
#endif
        assert(pykind == 4);
        const u32 *src = src_voidp;
        return i_fn(u_buf_apd_str_u32_u32)(
                dst_u32(writer), src, len, u_buf_info, cur_nested_depth, is_in_obj, is_compact);
#if CTX_U == 4
    }
#endif
    return writer;
}

finline EncodeUnicodeWriter iu_fn(u_buf_apd_str_wrapped)(EncodeUnicodeWriter writer, PyObject *val,
                                                         EncodeUBufInfo *u_buf_info, EncodeUnicodeInfo *unicode_info,
                                                         ssize cur_nested_depth, ct_arg bool is_in_obj,
                                                         ct_arg bool is_compact) {
    usize len;
    unsigned int kind, write_kind;
    const void *src_voidp;
    writer = iu_fn(prepare_unicode_write)(
            val, writer, u_buf_info, unicode_info, &len, &kind, &write_kind, &src_voidp, is_compact);

    // compile-time optimized
    switch (ct_if(write_kind)) {
#if CTX_U < 1
        case 0:
#endif
#if CTX_U < 2
        case 1: {
            return i_fn(u_buf_apd_str_u8_u8)(
                    dst_u8(writer), src_voidp, len, u_buf_info, cur_nested_depth, is_in_obj, is_compact);
        }
#endif
#if CTX_U < 4
        case 2: {
            return iu_fn(u_buf_apd_str_distribute2)(
                    writer, u_buf_info, cur_nested_depth, len, kind, is_in_obj, src_voidp, is_compact);
        }
#endif
        case 4: {
            return iu_fn(u_buf_apd_str_distribute4)(
                    writer, u_buf_info, cur_nested_depth, len, kind, is_in_obj, src_voidp, is_compact);
        }
        default: {
            unreachable();
            return NULL;
        }
    }
}

fnoinline EncodeUnicodeWriter iu_fn(encode_noncompact_val)(EncodeUnicodeWriter writer, EncodeValJumpFlag *jump_flag_out,
                                                           EncodeUBufInfo *u_buf_info, PyObject *val,
                                                           EncodeUnicodeInfo *unicode_info, ssize cur_nested_depth,
                                                           bool is_in_obj) {
    writer = iu_fn(u_buf_apd_str_wrapped)(writer, val, u_buf_info, unicode_info, cur_nested_depth, is_in_obj, false);
    if (unlikely(!writer)) {
        *jump_flag_out = JumpFlag_Fail;
        return NULL;
    }
    if (ct_if(CTX_U < 4) && unlikely(unicode_info->cur_ucs_type > CTX_U)) {
#if CTX_U < 1
        if (unicode_info->cur_ucs_type == 1) {
            *jump_flag_out = is_in_obj ? JumpFlag_Elevate1_ObjVal : JumpFlag_Elevate1_ArrVal;
            return writer;
        }
#endif
#if CTX_U < 2
        if (unicode_info->cur_ucs_type == 2) {
            *jump_flag_out = is_in_obj ? JumpFlag_Elevate2_ObjVal : JumpFlag_Elevate2_ArrVal;
            return writer;
        }
#endif
#if CTX_U < 4
        assume(unicode_info->cur_ucs_type == 4);
        *jump_flag_out = is_in_obj ? JumpFlag_Elevate4_ObjVal : JumpFlag_Elevate4_ArrVal;
        return writer;
#endif
    }
    assert(check_unicode_writer_valid(dst_view(writer), u_buf_info));
    *jump_flag_out = JumpFlag_Default;
    return writer;
}

fnoinline EncodeUnicodeWriter iu_fn(encode_ndarray_val)(EncodeUnicodeWriter writer, EncodeValJumpFlag *jump_flag_out,
                                                        EncodeUBufInfo *u_buf_info, PyObject *val,
                                                        ssize cur_nested_depth, bool is_in_obj) {
#if CTX_W > 1
    const usize original_u8_offset = cast(u8 *, writer) - cast(u8 *, u_buf_info->head);
#endif
    u8 *new_writer = i_fn(u8_buffer_append_ndarray)(cast(u8 *, writer), u_buf_info, cur_nested_depth, val, is_in_obj);
#if CTX_W > 1
    if (unlikely(!new_writer)) goto fail;
    const usize after_write_new_u8_offset = new_writer - cast(u8 *, u_buf_info->head);
    const usize written_cnt = after_write_new_u8_offset - original_u8_offset;
    usize target_u8_size;
    if (unlikely(size_mul_add_overflow(written_cnt, CTX_W, original_u8_offset, &target_u8_size))) {
        PyErr_NoMemory();
        goto fail;
    }
    if (unlikely(target_u8_size > SSR_SSIZE_MAX)) {
        PyErr_NoMemory();
        goto fail;
    }
    if (unlikely(target_u8_size > (usize)((u8 *)u_buf_info->end - (u8 *)u_buf_info->head))) {
        EncodeUBufInfo new_u_buf_info = _u_buf_reserve(*u_buf_info, target_u8_size);
        if (unlikely(!new_u_buf_info.head)) goto fail;
        *u_buf_info = new_u_buf_info;
    }
    dst_view(writer) = cast(dst_t *, cast(u8 *, u_buf_info->head) + original_u8_offset);
    simd_sym(cat2(ssrjson_cvt_back_u8, dst_t))(dst_view(writer), cast(u8 *, writer), written_cnt);
    dst_view(writer) += written_cnt;
#else
    dst_view(writer) = new_writer;
    if (unlikely(!writer)) goto fail;
#endif
    assert(check_unicode_writer_valid(dst_view(writer), u_buf_info));
    *jump_flag_out = JumpFlag_Default;
    return writer;
fail:;
    *jump_flag_out = JumpFlag_Fail;
    return NULL;
}

finline dst_t *iu_fn(u_buf_apd_bool)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth, bool is_in_obj,
                                     bool is_false) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, _WriteBoolCopyCnt);
    return w_fn(write_unicode_bool)(writer, is_false);
}

finline dst_t *iu_fn(u_buf_apd_null)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth,
                                     bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, 8);
    return w_fn(write_unicode_null)(writer);
}

finline dst_t *iu_fn(u_buf_apd_float)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth, f64 v,
                                      bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, ssrjson_dtoa_allocate_length);
    if (!ssrjson_dtoa_handle_inf_nan && unlikely(isinf(v) || isnan(v))) {
        writer = w_fn(inf_nan_to_unicode)(writer, v);
    } else {
        writer = w_fn(f64_to_unicode)(writer, v);
    }
    *writer++ = ',';
    return writer;
}

finline dst_t *iu_fn(u_buf_apd_f32)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth, f32 v,
                                    bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, ssrjson_ftoa_allocate_length);
    if (!ssrjson_ftoa_handle_inf_nan && unlikely(isinf(v) || isnan(v))) {
        writer = w_fn(inf_nan_to_unicode)(writer, v);
    } else {
        writer = w_fn(f32_to_unicode)(writer, v);
    }
    *writer++ = ',';
    return writer;
}

finline dst_t *iu_fn(u_buf_apd_empty_arr)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth,
                                          bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, 4);
    return w_fn(write_unicode_empty_arr)(writer);
}

finline dst_t *iu_fn(u_buf_apd_arr_begin)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth,
                                          bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, 1);
    return w_fn(write_unicode_arr_begin)(writer);
}

finline dst_t *iu_fn(u_buf_apd_empty_obj)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth,
                                          bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, 4);
    return w_fn(write_unicode_empty_obj)(writer);
}

finline dst_t *iu_fn(u_buf_apd_obj_begin)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth,
                                          bool is_in_obj) {
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, is_in_obj, 1);
    return w_fn(write_unicode_obj_begin)(writer);
}

finline dst_t *iu_fn(u_buf_apd_obj_end)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth) {
    // remove last comma
    writer--;
    // this is not a *value*, the indent is always needed. i.e. `is_in_obj` should always pass false
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, false, 2);
    return w_fn(write_unicode_obj_end)(writer);
}

finline dst_t *iu_fn(u_buf_apd_arr_end)(dst_t *writer, EncodeUBufInfo *u_buf_info, ssize cur_nested_depth) {
    // remove last comma
    writer--;
    // this is not a *value*, the indent is always needed. i.e. `is_in_obj` should always pass false
    write_indent_return_if_fail(writer, u_buf_info, cur_nested_depth, false, 2);
    return w_fn(write_unicode_arr_end)(writer);
}

finline EncodeUnicodeWriter iu_fn(encode_process_val)(EncodeUnicodeWriter writer, EncodeValJumpFlag *jump_flag_out,
                                                      EncodeUBufInfo *u_buf_info, PyObject *val,
                                                      PyObject **cur_obj_addr, ssize *cur_pos_addr,
                                                      ssize *cur_nested_depth_addr, ssize *cur_list_size_addr,
                                                      EncodeCtnWithIndex *ctn_stack,
                                                      EncodeUnicodeInfo *unicode_info_addr,
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
                                                      khash_t(ptr_set) * pyobj_set,
#endif
                                                      ct_arg bool is_in_obj, bool is_in_tuple) {
#define ctn_size_grow()                                                         \
    do {                                                                        \
        if (unlikely(*cur_nested_depth_addr == SSRJSON_ENCODE_MAX_RECURSION)) { \
            PyErr_SetString(JsonEncodeError, "Too many nested structures");     \
            *jump_flag_out = JumpFlag_Fail;                                     \
            return NULL;                                                        \
        }                                                                       \
    } while (0)
#define return_jump_fail_if_unlikely(_cond_) \
    do {                                     \
        if (unlikely((_cond_))) {            \
            *jump_flag_out = JumpFlag_Fail;  \
            return NULL;                     \
        }                                    \
    } while (0)

    EncodePyTypes obj_type = ssrjson_type_check(val);

    switch (obj_type) {
        case T_Unicode: {
            writer = iu_fn(u_buf_apd_str_wrapped)(
                    writer, val, u_buf_info, unicode_info_addr, *cur_nested_depth_addr, is_in_obj, true);
        t_unicode_after:;
            return_jump_fail_if_unlikely(!writer);
            if (ct_if(CTX_U < 4) && unlikely(unicode_info_addr->cur_ucs_type > CTX_U)) {
#if CTX_U < 1
                if (unicode_info_addr->cur_ucs_type == 1) {
                    *jump_flag_out = is_in_obj ? JumpFlag_Elevate1_ObjVal : JumpFlag_Elevate1_ArrVal;
                    return writer;
                }
#endif
#if CTX_U < 2
                if (unicode_info_addr->cur_ucs_type == 2) {
                    *jump_flag_out = is_in_obj ? JumpFlag_Elevate2_ObjVal : JumpFlag_Elevate2_ArrVal;
                    return writer;
                }
#endif
#if CTX_U < 4
                assume(unicode_info_addr->cur_ucs_type == 4);
                *jump_flag_out = is_in_obj ? JumpFlag_Elevate4_ObjVal : JumpFlag_Elevate4_ArrVal;
                return writer;
#endif
            }
            break;
        }

        t_long_zero:;
            write_indent_return_if_fail(writer, u_buf_info, *cur_nested_depth_addr, is_in_obj, 2);
            *dst_view(writer)++ = '0';
            *dst_view(writer)++ = ',';
            break;

            {
                u64 value;
                int sign;

                case T_Long: {
                    return_jump_fail_if_unlikely(!pylong_to_clong(val, &value, &sign));
                    if (ct_if(sign == -1)) goto t_long_zero;
                t_long_nonzero:;
                    write_indent_return_if_fail(writer, u_buf_info, *cur_nested_depth_addr, is_in_obj, 32);
                    dst_view(writer) = w_fn(u64_to_unicode)(dst_view(writer), value, sign);
                    *dst_view(writer)++ = ',';
                    break;
                }

                case T_NumpyInt64: {
                    i64 v = pyobj_scalar_value(i64, val);
                    if (v == 0) goto t_long_zero;
                    sign = v < 0;
                    value = sign ? -(u64)v : (u64)v;
                    goto t_long_nonzero;
                }
                case T_NumpyUint64: {
                    u64 v = pyobj_scalar_value(u64, val);
                    if (v == 0) goto t_long_zero;
                    value = v;
                    sign = 0;
                    goto t_long_nonzero;
                }
            }
        case T_Bool: {
            const bool is_false = (val == Py_False);
            dst_view(writer) = iu_fn(u_buf_apd_bool)(
                    dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj, is_false);
            return_jump_fail_if_unlikely(!writer);
            break;
        }
        case T_None: {
            dst_view(writer) = iu_fn(u_buf_apd_null)(dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
            return_jump_fail_if_unlikely(!writer);
            break;
        }
        case T_Float: {
            f64 v = PyFloat_AS_DOUBLE(val);
            dst_view(writer) = iu_fn(u_buf_apd_float)(
                    dst_view(writer), u_buf_info, *cur_nested_depth_addr, v, is_in_obj);
            return_jump_fail_if_unlikely(!writer);
            break;
        }
        case T_List: {
            ssize this_list_size;
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
            return_jump_fail_if_unlikely(!encode_lock_nested_list(pyobj_set, val, &this_list_size));
#else
            this_list_size = PyList_GET_SIZE(val);
#endif
            if (unlikely(this_list_size == 0)) {
                dst_view(writer) = iu_fn(u_buf_apd_empty_arr)(
                        dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
                return_jump_fail_if_unlikely(!writer);
            } else {
                dst_view(writer) = iu_fn(u_buf_apd_arr_begin)(
                        dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
                return_jump_fail_if_unlikely(!writer);
                ctn_size_grow();
                EncodeCtnWithIndex *cur_write_ctn = ctn_stack + ((*cur_nested_depth_addr)++);
                cur_write_ctn->ctn = *cur_obj_addr;
                set_index_and_type(cur_write_ctn, *cur_pos_addr, get_encode_ctn_type(is_in_obj, is_in_tuple));
                *cur_obj_addr = val;
                *cur_pos_addr = 0;
                *cur_list_size_addr = this_list_size;
                *jump_flag_out = JumpFlag_ArrValBegin;
                return writer;
            }
            break;
        }
        case T_Dict: {
            bool dict_empty;
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
            return_jump_fail_if_unlikely(!encode_lock_nested_dict(pyobj_set, val, &dict_empty));
#else
            dict_empty = PyDict_GET_SIZE(val) == 0;
#endif
            if (unlikely(dict_empty)) {
                dst_view(writer) = iu_fn(u_buf_apd_empty_obj)(
                        dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
                return_jump_fail_if_unlikely(!writer);
            } else {
                dst_view(writer) = iu_fn(u_buf_apd_obj_begin)(
                        dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
                return_jump_fail_if_unlikely(!writer);
                ctn_size_grow();
                EncodeCtnWithIndex *cur_write_ctn = ctn_stack + ((*cur_nested_depth_addr)++);
                cur_write_ctn->ctn = *cur_obj_addr;
                set_index_and_type(cur_write_ctn, *cur_pos_addr, get_encode_ctn_type(is_in_obj, is_in_tuple));
                *cur_obj_addr = val;
                *cur_pos_addr = 0;
                *jump_flag_out = JumpFlag_DictPairBegin;
                return writer;
            }
            break;
        }
        case T_Tuple: {
            ssize this_list_size = PyTuple_GET_SIZE(val);
            if (unlikely(this_list_size == 0)) {
                dst_view(writer) = iu_fn(u_buf_apd_empty_arr)(
                        dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
                return_jump_fail_if_unlikely(!writer);
            } else {
                dst_view(writer) = iu_fn(u_buf_apd_arr_begin)(
                        dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj);
                return_jump_fail_if_unlikely(!writer);
                ctn_size_grow();
                EncodeCtnWithIndex *cur_write_ctn = ctn_stack + ((*cur_nested_depth_addr)++);
                cur_write_ctn->ctn = *cur_obj_addr;
                set_index_and_type(cur_write_ctn, *cur_pos_addr, get_encode_ctn_type(is_in_obj, is_in_tuple));
                *cur_obj_addr = val;
                *cur_pos_addr = 0;
                *cur_list_size_addr = this_list_size;
                *jump_flag_out = JumpFlag_TupleValBegin;
                return writer;
            }
            break;
        }
        case T_UnicodeNonCompact: {
            return iu_fn(encode_noncompact_val)(
                    writer, jump_flag_out, u_buf_info, val, unicode_info_addr, *cur_nested_depth_addr, is_in_obj);
        }
        case T_NumpyArray: {
            return iu_fn(encode_ndarray_val)(writer, jump_flag_out, u_buf_info, val, *cur_nested_depth_addr, is_in_obj);
        }

            {
                f32 v;
                case T_NumpyFloat32: {
                    v = pyobj_scalar_value(f32, val);
                t_f32:;
                    dst_view(writer) = iu_fn(u_buf_apd_f32)(
                            dst_view(writer), u_buf_info, *cur_nested_depth_addr, v, is_in_obj);
                    return_jump_fail_if_unlikely(!writer);
                    break;
                }
                case T_NumpyFloat16: {
                    v = f16_to_f32(pyobj_scalar_value(u16, val));
                    goto t_f32;
                }
            }

            {
                u32 value;
                int sign;

                case T_NumpyUint32: {
                    u32 v = pyobj_scalar_value(u32, val);
                    if (v == 0) goto t_long_zero;
                    value = (u32)v;
                    sign = 0;
                    goto t_iu32_nonzero;
                }
                case T_NumpyInt32: {
                    i32 v = pyobj_scalar_value(i32, val);
                    if (v == 0) goto t_long_zero;
                    sign = v < 0;
                    value = sign ? -(u32)v : (u32)v;
                    goto t_iu32_nonzero;
                }

                t_iu32_nonzero:;
                    write_indent_return_if_fail(writer, u_buf_info, *cur_nested_depth_addr, is_in_obj, 16);
                    dst_view(writer) = w_fn(u32_to_unicode)(dst_view(writer), value, sign);
                    *dst_view(writer)++ = ',';
                    break;
            }

            {
                u16 value;
                int sign;

                case T_NumpyUint16: {
                    u16 v = pyobj_scalar_value(u16, val);
                    if (v == 0) goto t_long_zero;
                    value = (u16)v;
                    sign = 0;
                    goto t_iu16_nonzero;
                }
                case T_NumpyInt16: {
                    i16 v = pyobj_scalar_value(i16, val);
                    if (v == 0) goto t_long_zero;
                    sign = v < 0;
                    value = sign ? -(u16)v : (u16)v;
                    goto t_iu16_nonzero;
                }

                t_iu16_nonzero:;
                    write_indent_return_if_fail(writer, u_buf_info, *cur_nested_depth_addr, is_in_obj, 8);
                    dst_view(writer) = w_fn(u16_to_unicode)(dst_view(writer), value, sign);
                    *dst_view(writer)++ = ',';
                    break;
            }
            {
                u8 value;
                int sign;

                case T_NumpyUint8: {
                    u8 v = pyobj_scalar_value(u8, val);
                    if (v == 0) goto t_long_zero;
                    value = (u8)v;
                    sign = 0;
                    goto t_iu8_nonzero;
                }
                case T_NumpyInt8: {
                    i8 v = pyobj_scalar_value(i8, val);
                    if (v == 0) goto t_long_zero;
                    sign = v < 0;
                    value = sign ? -(u8)v : (u8)v;
                    goto t_iu8_nonzero;
                }

                t_iu8_nonzero:;
                    write_indent_return_if_fail(writer, u_buf_info, *cur_nested_depth_addr, is_in_obj, 5);
                    dst_view(writer) = w_fn(u8_to_unicode)(dst_view(writer), value, sign);
                    *dst_view(writer)++ = ',';
                    break;
            }

        case T_NumpyBool: {
            // Convert numpy bool to Python bool
            bool is_true = pyobj_scalar_value(u8, val);
            const bool is_false = !is_true;
            dst_view(writer) = iu_fn(u_buf_apd_bool)(
                    dst_view(writer), u_buf_info, *cur_nested_depth_addr, is_in_obj, is_false);
            return_jump_fail_if_unlikely(!writer);
            break;
        }
        default: {
            PyErr_SetString(JsonEncodeError, "Unsupported type to encode");
            *jump_flag_out = JumpFlag_Fail;
            return NULL;
        }
    }
    assert(check_unicode_writer_valid(dst_view(writer), u_buf_info));

    *jump_flag_out = JumpFlag_Default;
    return writer;
#undef return_jump_fail_if_unlikely
#undef ctn_size_grow
}

#define dumps_next(_u_) cat3(ssrjson_dumps_obj, _u_, CTX_I_TAG)
#if SSRJSON_GIL_ENABLED || SSRJSON_FREE_THREADING_LOCKFREE
#    define _DUMPS_PASS_ARGSDECL                                                                    \
        EncodeUnicodeWriter writer, PyObject *key, PyObject *val, PyObject *cur_obj, ssize cur_pos, \
                ssize cur_nested_depth, ssize cur_list_size, EncodeCtnWithIndex *ctn_stack,         \
                EncodeUnicodeInfo unicode_info, bool cur_is_tuple, EncodeUBufInfo _u_buf_info,      \
                EncodeCallFlag encode_call_flag
#    define _DUMPS_PASS_ARGS \
        writer, key, val, cur_obj, cur_pos, cur_nested_depth, cur_list_size, ctn_stack, unicode_info, cur_is_tuple
#else
#    define _DUMPS_PASS_ARGSDECL                                                                    \
        EncodeUnicodeWriter writer, PyObject *key, PyObject *val, PyObject *cur_obj, ssize cur_pos, \
                ssize cur_nested_depth, ssize cur_list_size, EncodeCtnWithIndex *ctn_stack,         \
                EncodeUnicodeInfo unicode_info, bool cur_is_tuple, khash_t(ptr_set) * pyobj_set,    \
                PyObject *toplevel_locked_obj, EncodeUBufInfo _u_buf_info, EncodeCallFlag encode_call_flag
#    define _DUMPS_PASS_ARGS                                                                                        \
        writer, key, val, cur_obj, cur_pos, cur_nested_depth, cur_list_size, ctn_stack, unicode_info, cur_is_tuple, \
                pyobj_set, toplevel_locked_obj
#endif

// forward declaration
simd_noinline PyObject *dumps_next(ucs1)(_DUMPS_PASS_ARGSDECL);
simd_noinline PyObject *dumps_next(ucs2)(_DUMPS_PASS_ARGSDECL);
simd_noinline PyObject *dumps_next(ucs4)(_DUMPS_PASS_ARGSDECL);

simd_noinline PyObject *iu_fn(ssrjson_dumps_obj)(
#if CTX_U > 0
        _DUMPS_PASS_ARGSDECL
#else
        PyObject *in_obj
#endif
) {
#define goto_fail_if_unlikely(_condition)    \
    do {                                     \
        if (unlikely(_condition)) goto fail; \
    } while (0)

#if CTX_U == 0
    EncodeUnicodeWriter writer;
    EncodeUBufInfo _u_buf_info;
    PyObject *key, *val;
    PyObject *cur_obj = in_obj;
    ssize cur_pos = 0;
    ssize cur_nested_depth = 0;
    ssize cur_list_size;
    // alias thread local buffer
    EncodeCtnWithIndex *ctn_stack;
    EncodeUnicodeInfo unicode_info;
#    if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
    khash_t(ptr_set) * pyobj_set;
    PyObject *toplevel_locked_obj = NULL;
#    endif
    bool cur_is_tuple;
    //
    memset(&unicode_info, 0, sizeof(unicode_info));
#    if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
    pyobj_set = kh_init(ptr_set);
    if (unlikely(kh_resize(ptr_set, pyobj_set, 512) != 0)) {
        PyErr_NoMemory();
        return NULL;
    }
#    endif
    writer = init_u_buf(&_u_buf_info);
    goto_fail_if_unlikely(!writer || !init_encode_ctn_stack(&ctn_stack));

    // this is the starting, we don't need an indent before container.
    // so is_in_obj always pass true
    if (PyDict_Check(cur_obj)) {
#    if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
        goto_fail_if_unlikely(!encode_lock_ctn(pyobj_set, cur_obj));
        toplevel_locked_obj = cur_obj;
#    endif
        if (unlikely(PyDict_GET_SIZE(cur_obj) == 0)) {
            dst_view(writer) = iu_fn(u_buf_apd_empty_obj)(dst_view(writer), &_u_buf_info, 0, true);
            assert(writer);
            goto success;
        }
        dst_view(writer) = iu_fn(u_buf_apd_obj_begin)(dst_view(writer), &_u_buf_info, 0, true);
        assert(writer && !cur_nested_depth);
        cur_nested_depth = 1;
        // NOTE: ctn_stack[0] is always invalid
        goto dict_pair_begin;
    } else if (PyList_Check(cur_obj)) {
#    if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
        goto_fail_if_unlikely(!encode_lock_ctn(pyobj_set, cur_obj));
        toplevel_locked_obj = cur_obj;
#    endif
        cur_list_size = PyList_GET_SIZE(cur_obj);
        if (unlikely(cur_list_size == 0)) {
            dst_view(writer) = iu_fn(u_buf_apd_empty_arr)(dst_view(writer), &_u_buf_info, 0, true);
            assert(writer);
            goto success;
        }
        dst_view(writer) = iu_fn(u_buf_apd_arr_begin)(dst_view(writer), &_u_buf_info, 0, true);
        assert(writer && !cur_nested_depth);
        cur_nested_depth = 1;
        // NOTE: ctn_stack[0] is always invalid
        cur_is_tuple = false;
        goto arr_val_begin;
    } else {
        if (unlikely(!PyTuple_Check(cur_obj))) { goto fail_ctntype; }
        cur_list_size = PyTuple_GET_SIZE(cur_obj);
        if (unlikely(cur_list_size == 0)) {
            dst_view(writer) = iu_fn(u_buf_apd_empty_arr)(dst_view(writer), &_u_buf_info, 0, true);
            assert(writer);
            goto success;
        }
        dst_view(writer) = iu_fn(u_buf_apd_arr_begin)(dst_view(writer), &_u_buf_info, 0, true);
        assert(writer && !cur_nested_depth);
        cur_nested_depth = 1;
        cur_is_tuple = true;
        goto arr_val_begin;
    }

    // ---unreachable here---
#else
    switch (encode_call_flag) {
        case CallFlag_ArrVal: {
            cur_is_tuple = !PyList_Check(cur_obj);
            goto arr_val_begin;
        }
        case CallFlag_ObjVal: {
            goto dict_pair_begin;
        }
        case CallFlag_Key: {
            goto dict_key_done;
        }
        default: {
            unreachable();
        }
    }
#endif

dict_pair_begin:;
    assert(PyDict_GET_SIZE(cur_obj) != 0);
    if (pydict_next(cur_obj, &cur_pos, &key, &val)) {

        EncodePyTypes k_type = ssrjson_fast_str_check(key);
        if (likely(k_type == T_Unicode)) {
            writer = iu_fn(u_buf_apd_key_wrapped)(key, writer, &_u_buf_info, &unicode_info, cur_nested_depth, true);
        } else if (k_type == T_UnicodeNonCompact) {
            writer = iu_fn(u_buf_apd_key_wrapped)(key, writer, &_u_buf_info, &unicode_info, cur_nested_depth, false);

        } else
            goto fail_keytype;

        goto_fail_if_unlikely(!writer);
        if (ct_if(CTX_U < 4) && unlikely(unicode_info.cur_ucs_type > CTX_U)) {
#if CTX_U < 1
            if (unicode_info.cur_ucs_type == 1) {
                return dumps_next(ucs1)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_Key);
            }
#endif
#if CTX_U < 2
            if (unicode_info.cur_ucs_type == 2) {
                return dumps_next(ucs2)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_Key);
            }
#endif
#if CTX_U < 4
            assume(unicode_info.cur_ucs_type == 4);
            // if (unlikely(unicode_info.cur_ucs_type == 4)) {
            return dumps_next(ucs4)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_Key);
            // }
#endif
        }
    dict_key_done:;
        //
        EncodeValJumpFlag jump_flag;
        writer = iu_fn(encode_process_val)(writer, &jump_flag, &_u_buf_info, val, &cur_obj, &cur_pos, &cur_nested_depth,
                                           &cur_list_size, ctn_stack, &unicode_info,
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
                                           pyobj_set,
#endif
                                           true, false);
        switch (ct_if(jump_flag)) {
            case JumpFlag_Default: {
                goto dict_pair_begin;
            }
            case JumpFlag_ArrValBegin: {
                cur_is_tuple = false;
                goto arr_val_begin;
            }
            case JumpFlag_DictPairBegin: {
                goto dict_pair_begin;
            }
            case JumpFlag_TupleValBegin: {
                cur_is_tuple = true;
                goto arr_val_begin;
            }
            case JumpFlag_Fail: {
                goto fail;
            }
#if CTX_U < 1
            case JumpFlag_Elevate1_ObjVal: {
                return dumps_next(ucs1)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_ObjVal);
            }
#endif
#if CTX_U < 2
            case JumpFlag_Elevate2_ObjVal: {
                return dumps_next(ucs2)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_ObjVal);
            }
#endif
#if CTX_U < 4
            case JumpFlag_Elevate4_ObjVal: {
                return dumps_next(ucs4)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_ObjVal);
            }
#endif
            default: {
                unreachable();
            }
        }
    } else {
        // dict end
        assert(cur_nested_depth);
        EncodeCtnWithIndex *last_pos = ctn_stack + (--cur_nested_depth);

        dst_view(writer) = iu_fn(u_buf_apd_obj_end)(dst_view(writer), &_u_buf_info, cur_nested_depth);
        goto_fail_if_unlikely(!writer);
        if (cur_nested_depth == 0) { goto success; }


#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
        {
            khiter_t k = kh_get(ptr_set, pyobj_set, (u64)cur_obj);
            assert(k != kh_end(pyobj_set));
            kh_del(ptr_set, pyobj_set, k);
            PyMutex_Unlock(&py_obj(cur_obj)->ob_mutex);
        }
#endif

        // update cur_obj and cur_pos
        cur_obj = last_pos->ctn;
        EncodeContainerType ctn_type;
        extract_index_and_type(last_pos, &cur_pos, &ctn_type);

        switch (ctn_type) {
            case EncodeContainerType_Dict: {
                goto dict_pair_begin;
            }
            case EncodeContainerType_List: {
                cur_list_size = PyList_GET_SIZE(cur_obj);
                cur_is_tuple = false;
                goto arr_val_begin;
            }
            case EncodeContainerType_Tuple: {
                cur_list_size = PyTuple_GET_SIZE(cur_obj);
                cur_is_tuple = true;
                goto arr_val_begin;
            }
            default: {
                unreachable();
            }
        }
    }

    // ---unreachable here---

arr_val_begin:;
    assert(cur_list_size != 0);

    if (cur_pos < cur_list_size) {
        if (likely(!cur_is_tuple)) {
            val = PyList_GET_ITEM(cur_obj, cur_pos);
        } else {
            val = PyTuple_GET_ITEM(cur_obj, cur_pos);
        }
        cur_pos++;
        //
        EncodeValJumpFlag jump_flag;
        writer = iu_fn(encode_process_val)(writer, &jump_flag, &_u_buf_info, val, &cur_obj, &cur_pos, &cur_nested_depth,
                                           &cur_list_size, ctn_stack, &unicode_info,
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
                                           pyobj_set,
#endif
                                           false, cur_is_tuple);
        switch (ct_if(jump_flag)) {
            case JumpFlag_Default: {
                goto arr_val_begin;
            }
            case JumpFlag_ArrValBegin: {
                cur_is_tuple = false;
                goto arr_val_begin;
            }
            case JumpFlag_DictPairBegin: {
                goto dict_pair_begin;
            }
            case JumpFlag_TupleValBegin: {
                cur_is_tuple = true;
                goto arr_val_begin;
            }
            case JumpFlag_Fail: {
                goto fail;
            }
#if CTX_U < 1
            case JumpFlag_Elevate1_ArrVal: {
                return dumps_next(ucs1)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_ArrVal);
            }
#endif
#if CTX_U < 2
            case JumpFlag_Elevate2_ArrVal: {
                return dumps_next(ucs2)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_ArrVal);
            }
#endif
#if CTX_U < 4
            case JumpFlag_Elevate4_ArrVal: {
                return dumps_next(ucs4)(_DUMPS_PASS_ARGS, _u_buf_info, CallFlag_ArrVal);
            }
#endif
            default: {
                unreachable();
            }
        }
    } else {
        // list end
        assert(cur_nested_depth);
        EncodeCtnWithIndex *last_pos = ctn_stack + (--cur_nested_depth);

        dst_view(writer) = iu_fn(u_buf_apd_arr_end)(dst_view(writer), &_u_buf_info, cur_nested_depth);
        goto_fail_if_unlikely(!writer);
        if (cur_nested_depth == 0) { goto success; }

#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
        if (!cur_is_tuple) {
            khiter_t k = kh_get(ptr_set, pyobj_set, (u64)cur_obj);
            assert(k != kh_end(pyobj_set));
            kh_del(ptr_set, pyobj_set, k);
            PyMutex_Unlock(&py_obj(cur_obj)->ob_mutex);
        }
#endif

        // update cur_obj and cur_pos
        cur_obj = last_pos->ctn;
        EncodeContainerType ctn_type;
        extract_index_and_type(last_pos, &cur_pos, &ctn_type);

        switch (ctn_type) {
            case EncodeContainerType_Dict: {
                goto dict_pair_begin;
            }
            case EncodeContainerType_List: {
                cur_list_size = PyList_GET_SIZE(cur_obj);
                cur_is_tuple = false;
                goto arr_val_begin;
            }
            case EncodeContainerType_Tuple: {
                cur_list_size = PyTuple_GET_SIZE(cur_obj);
                cur_is_tuple = true;
                goto arr_val_begin;
            }
            default: {
                unreachable();
            }
        }
    }

success:;
    assert(cur_nested_depth == 0);
    // remove trailing comma
    (dst_view(writer))--;

#if CTX_U == 4
    ucs2_elevate4(&_u_buf_info, &unicode_info);
    ucs1_elevate4(&_u_buf_info, &unicode_info);
    ascii_elevate4(&_u_buf_info, &unicode_info);
#endif
#if CTX_U == 2
    ucs1_elevate2(&_u_buf_info, &unicode_info);
    ascii_elevate2(&_u_buf_info, &unicode_info);
#endif
#if CTX_U == 1
    ascii_elevate1(&_u_buf_info, &unicode_info);
#endif
    assert(unicode_info.cur_ucs_type == CTX_U);
    ssize final_len = u_fn(get_u_buf_final_len)(writer, &_u_buf_info);
    goto_fail_if_unlikely(!resize_to_fit_pyunicode(&_u_buf_info, final_len, CTX_U));
    init_pyunicode_noinline(_u_buf_info.head, final_len, CTX_U);
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
    {
#    ifndef NDEBUG
        int size = kh_size(pyobj_set);
        assert(size == (toplevel_locked_obj ? 1 : 0));
#    endif
        if (likely(toplevel_locked_obj)) { PyMutex_Unlock(&py_obj(toplevel_locked_obj)->ob_mutex); }
        kh_destroy(ptr_set, pyobj_set);
    }
#endif
    return (PyObject *)_u_buf_info.head;
fail:;
#if !SSRJSON_GIL_ENABLED && !SSRJSON_FREE_THREADING_LOCKFREE
    /* unwind: unlock all pyobj in pyobj_set*/

    for (khiter_t k = kh_begin(pyobj_set); k != kh_end(pyobj_set); ++k) {
        if (kh_exist(pyobj_set, k)) {
            PyObject *obj = (PyObject *)kh_key(pyobj_set, k);
            PyMutex_Unlock(&py_obj(obj)->ob_mutex);
        }
    }
    kh_destroy(ptr_set, pyobj_set);

#endif
    if (_u_buf_info.head) { PyObject_Free(_u_buf_info.head); }
    return NULL;
fail_ctntype:;
    PyErr_SetString(JsonEncodeError, "Unsupported type to encode");
    goto fail;
fail_keytype:;
    PyErr_SetString(JsonEncodeError, "Expected `str` as key");
    goto fail;
#undef goto_fail_if_unlikely
}

#undef _DUMPS_PASS_ARGS
#undef _DUMPS_PASS_ARGSDECL
#undef dumps_next

#include "ctx/leave.h"

#undef write_indent_return_if_fail
