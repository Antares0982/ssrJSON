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

/*
 * Single-pass decoder for `loads(s, type=...)`, shared by the str and bytes readers.
 * Required macros:
 *   TYPED_IMPL                                 function name
 *   src_t                                      input unit, also the string buffer unit
 *   TD_RESERVE_BUFFER(len, head_addr, dealloc_addr), TD_FREE_BUFFER(head, dealloc)
 *   TD_FN(f)                                   the reader `f` for this input unit
 *   TD_IS_SPACE(ptr)                           whitespace at ptr
 *   TD_READ_KEY(), TD_READ_STR()               new str, cur at the opening quote
 *   TD_SKIP_STR()                              validate a string without building it
 */

/* Deeper documents move the frames to one allocation of the full recursion limit. */
#define TD_INLINE_FRAMES 32

#define TD_SKIP_WS()                                             \
    do {                                                         \
        while (TD_IS_SPACE(cur)) {                               \
            if (*cur == ' ') TD_FN(fast_skip_spaces)(&cur, end); \
            else                                                 \
                cur++;                                           \
        }                                                        \
    } while (0)

#define TD_UNTYPED(_node_) schema_kind_is_untyped((_node_)->kind)
#define TD_SKIP_NUMBER ssrjson_concat2(TYPED_IMPL, skip_number)
#define TD_DIGIT(_c_) ((_c_) >= '0' && (_c_) <= '9')

#define TD_KEY_IS ssrjson_concat2(TYPED_IMPL, key_is)

/* Whether the key at `p` (after its opening quote) is exactly `name`, escapes aside. */
force_inline bool TD_KEY_IS(const src_t *p, const char *name, Py_ssize_t len) {
    // stops at the first difference, so the terminator ends the comparison in time
    for (Py_ssize_t i = 0; i < len; i++) {
        if (p[i] != (u8)name[i]) return false;
    }
    return p[len] == '"';
}

#define TD_FIELD_BY_RAW_KEY ssrjson_concat2(TYPED_IMPL, field_by_raw_key)

/* Look up the key at `p` (after its opening quote) without building a str: *index is the field or -1, *key_end
 * the closing quote. False leaves keys with escapes or non-ASCII characters, and malformed ones, to the str path. */
force_inline bool TD_FIELD_BY_RAW_KEY(SchemaNode *node, const src_t *p, const src_t **key_end, Py_ssize_t *index) {
    u64 hash = SCHEMA_KEY_HASH_SEED;
    const src_t *q = p;
    // the input ends with a NUL, which stops the scan like any other control character
    for (; *q != '"'; q++) {
        if (*q == '\\' || *q < 0x20 || *q >= 0x80) return false;
        hash = schema_key_hash_step(hash, *q);
    }
    Py_ssize_t len = q - p;
    usize mask = node->table_mask;
    *index = -1;
    for (usize i = schema_key_slot(hash, mask); node->table[i].name; i = (i + 1) & mask) {
        SchemaFieldSlot *slot = &node->table[i];
        SchemaField *field = &node->fields[slot->index];
        if (slot->hash == hash && field->name_len == len && field->ascii_name && TD_KEY_IS(p, field->ascii_name, len)) {
            *index = slot->index;
            break;
        }
    }
    *key_end = q;
    return true;
}

/* Scan a plain JSON number; false leaves everything else (errors, -Infinity) to the real reader. */
force_inline bool TD_SKIP_NUMBER(const src_t **cur_addr) {
    const src_t *p = *cur_addr;
    p += *p == '-';
    if (*p == '0') {
        p++;
        if (TD_DIGIT(*p)) return false;
    } else if (TD_DIGIT(*p)) {
        do { p++; } while (TD_DIGIT(*p));
    } else {
        return false;
    }
    if (*p == '.') {
        p++;
        if (!TD_DIGIT(*p)) return false;
        do { p++; } while (TD_DIGIT(*p));
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        p += *p == '+' || *p == '-';
        if (!TD_DIGIT(*p)) return false;
        do { p++; } while (TD_DIGIT(*p));
    }
    *cur_addr = p;
    return true;
}

internal_simd_noinline PyObject *TYPED_IMPL(DecoderBuffers *decoder_context, const src_t *dat, Py_ssize_t len,
                                            SchemaNode *root DECODER_TLS_KEYCACHE_ADDITIONAL_ARGDEF) {
    const src_t *cur = dat;
    const src_t *const end = dat + len;
    const src_t *val_start = dat;
    decode_obj_stack_ptr_t decode_obj_writer = NULL;
    decode_obj_stack_ptr_t decode_obj_stack = NULL;
    decode_obj_stack_ptr_t decode_obj_stack_end = NULL;
    TypedFrame frames_inline[TD_INLINE_FRAMES];
    TypedFrame *frames = frames_inline;
    Py_ssize_t depth = 0;
    TypedFrame *top = NULL;
    SchemaNode *expect = root;
    bool nullable = false;
    const char *got = NULL;
    PyObject *value = NULL;
    src_t *string_buffer_head = NULL;
    bool need_dealloc = false;

    if (!init_decode_obj_stack_info(decoder_context, &decode_obj_writer, &decode_obj_stack, &decode_obj_stack_end))
        return NULL;
    if (unlikely(!TD_RESERVE_BUFFER(len, &string_buffer_head, &need_dealloc))) goto fail_alloc;

value_begin:
    TD_SKIP_WS();
    val_start = cur;
    nullable = expect->kind == SCHEMA_OPTIONAL;
    if (nullable) expect = expect->children[0];
    switch (*cur) {
        case '{':
            goto open_obj;
        case '[':
            goto open_arr;
        case '"':
            goto read_str;
        case '-':
        case '0':
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            goto read_number;
        case 't':
        case 'f':
            goto read_bool;
        case 'n':
            goto read_null;
        case 'I':
        case 'i':
        case 'N':
            goto read_inf_or_nan;
        case ']':
            if (depth && schema_kind_is_array(top->node->kind)) goto fail_trailing_comma;
            goto fail_character_val;
        default:
            goto fail_character_val;
    }

read_str:
    if (expect->kind == SCHEMA_SKIP) {
        if (unlikely(!TD_SKIP_STR())) goto fail_string;
        goto skip_done;
    }
    if (unlikely(expect->kind != SCHEMA_STR && !TD_UNTYPED(expect))) {
        got = "str";
        goto type_error;
    }
    value = TD_READ_STR();
    if (unlikely(!value)) goto fail_string;
    goto value_done;

read_number:
    if (expect->kind == SCHEMA_SKIP && TD_SKIP_NUMBER(&cur)) goto skip_done;
    value = TD_FN(loads_number)(&cur, end);
    if (unlikely(!value)) goto fail_number;
    if (expect->kind == SCHEMA_INT) {
        if (likely(PyLong_CheckExact(value))) goto value_done;
        Py_CLEAR(value);
        // the reader only turns integer literals outside [-2**63, 2**64-1] into float
        for (const src_t *p = val_start + (*val_start == '-'); p < cur; p++) {
            if (unlikely(!TD_DIGIT(*p))) {
                got = "float";
                goto type_error;
            }
        }
        ssrjson_typed_error(
                frames, depth, decode_obj_stack, ssrjson_cast(usize, val_start - dat), "integer out of range for int");
        goto failed_cleanup;
    }
    if (expect->kind == SCHEMA_FLOAT) {
        if (PyLong_CheckExact(value)) {
            double d = PyLong_AsDouble(value);
            Py_SETREF(value, PyFloat_FromDouble(d));
            if (unlikely(!value)) goto failed_cleanup;
        }
        goto value_done;
    }
    if (likely(TD_UNTYPED(expect))) goto value_done;
    got = Py_TYPE(value)->tp_name;
    Py_CLEAR(value);
    goto type_error;

read_bool:;
    bool is_true = *cur == 't';
    if (unlikely(is_true ? !TD_FN(_read_true)(&cur, end) : !TD_FN(_read_false)(&cur, end))) {
        if (is_true) goto fail_literal_true;
        goto fail_literal_false;
    }
    if (unlikely(expect->kind != SCHEMA_BOOL && !TD_UNTYPED(expect))) {
        got = "bool";
        goto type_error;
    }
    value = is_true ? Py_True : Py_False;
    Py_Immortal_IncRef(value);
    goto value_done;

read_null:
    if (!TD_FN(_read_null)(&cur, end)) goto read_inf_or_nan;
    if (unlikely(!nullable && expect->kind != SCHEMA_NONE && !TD_UNTYPED(expect))) {
        got = "None";
        goto type_error;
    }
    Py_Immortal_IncRef(Py_None);
    value = Py_None;
    goto value_done;

read_inf_or_nan:
    value = TD_FN(loads_inf_or_nan)(false, &cur, end);
    if (unlikely(!value)) {
        if (PyErr_Occurred()) goto failed_cleanup;
        if (*cur == 'n') goto fail_literal_null;
        goto fail_character_val;
    }
    if (likely(expect->kind == SCHEMA_FLOAT || TD_UNTYPED(expect))) goto value_done;
    Py_CLEAR(value);
    got = "float";
    goto type_error;

open_arr:
    // SKIP_LIST and SKIP_DICT only ever label frames, never an expected value
    if (expect->kind == SCHEMA_ANY) {
        expect = SchemaListOfAny;
    } else if (expect->kind == SCHEMA_SKIP) {
        expect = SchemaSkipList;
    } else if (unlikely(!schema_kind_is_array(expect->kind))) {
        got = "list";
        goto type_error;
    }
    goto push_frame;

open_obj:
    if (expect->kind == SCHEMA_ANY) {
        expect = SchemaDictOfAny;
    } else if (expect->kind == SCHEMA_SKIP) {
        expect = SchemaSkipDict;
    } else if (unlikely(!schema_kind_is_object(expect->kind))) {
        got = "dict";
        goto type_error;
    }

push_frame:
    if (unlikely(depth >= SSRJSON_DECODE_MAX_RECURSION)) goto fail_ctn_grow;
    if (unlikely(depth == TD_INLINE_FRAMES && frames == frames_inline)) {
        frames = SSRJSON_MALLOC(sizeof(TypedFrame) * SSRJSON_DECODE_MAX_RECURSION);
        if (unlikely(!frames)) {
            frames = frames_inline;
            goto fail_alloc;
        }
        memcpy(frames, frames_inline, sizeof(frames_inline));
    }
    top = &frames[depth++];
    top->node = expect;
    top->base = decode_obj_writer - decode_obj_stack;
    top->count = 0;
    top->field = -1;
    top->next_field = 0;
    cur++;
    if (schema_kind_is_object(expect->kind)) {
        if (expect->kind == SCHEMA_DATACLASS) {
            top->next_field = expect->first_guess;
            for (Py_ssize_t i = 0; i < expect->nfields; i++) {
                if (unlikely(!_decoder_push_obj(&decode_obj_writer, &decode_obj_stack, &decode_obj_stack_end, NULL)))
                    goto failed_cleanup;
            }
        }
        TD_SKIP_WS();
        if (*cur == '}') {
            cur++;
            goto close_obj;
        }
        goto obj_key;
    }
    TD_SKIP_WS();
    if (*cur == ']') {
        cur++;
        goto close_arr;
    }

arr_value:
    if (top->node->kind == SCHEMA_FIXED_TUPLE) {
        if (unlikely(top->count >= Py_SIZE(top->node))) {
            ssrjson_typed_error(frames, depth - 1, decode_obj_stack, ssrjson_cast(usize, cur - dat),
                                "expected tuple of length %zd, got more items", Py_SIZE(top->node));
            goto failed_cleanup;
        }
        expect = top->node->children[top->count];
    } else {
        expect = top->node->children[0];
    }
    goto value_begin;

arr_next:
    TD_SKIP_WS();
    if (likely(*cur == ',')) {
        cur++;
        goto arr_value;
    }
    if (likely(*cur == ']')) {
        cur++;
        goto close_arr;
    }
    goto fail_character_arr_end;

close_arr:;
    if (top->node->kind == SCHEMA_SKIP_LIST) {
        // a skipped value always has a parent
        top = &frames[--depth - 1];
        goto skip_done;
    }
    Py_ssize_t nitems = top->count;
    PyObject **items = decode_obj_stack + top->base;
    if (unlikely(top->node->kind == SCHEMA_FIXED_TUPLE && nitems != Py_SIZE(top->node))) {
        ssrjson_typed_error(frames, depth - 1, decode_obj_stack, ssrjson_cast(usize, cur - 1 - dat),
                            "expected tuple of length %zd, got %zd", Py_SIZE(top->node), nitems);
        goto failed_cleanup;
    }
    value = top->node->kind == SCHEMA_LIST ? decode_build_list(items, (usize)nitems)
                                           : decode_build_tuple(items, (usize)nitems);
    decode_obj_writer = items;
    if (unlikely(!value)) goto failed_cleanup;
    top = --depth ? &frames[depth - 1] : NULL;
    goto value_done;

obj_key:
    if (likely(*cur == '"')) {
        if (top->node->kind == SCHEMA_SKIP_DICT) {
            if (unlikely(!TD_SKIP_STR())) goto fail_string;
            expect = SchemaSkip;
        } else if (top->node->kind == SCHEMA_DATACLASS) {
            SchemaField *fields = top->node->fields;
            const src_t *key_end;
            // keys usually follow declaration order, so try the likely field before hashing
            if (top->next_field < top->node->nfields &&
                TD_KEY_IS(cur + 1, fields[top->next_field].ascii_name, fields[top->next_field].name_len)) {
                cur += fields[top->next_field].name_len + 2;
                top->field = top->next_field;
            } else if (TD_FIELD_BY_RAW_KEY(top->node, cur + 1, &key_end, &top->field)) {
                cur = key_end + 1;
            } else {
                PyObject *key = TD_READ_STR();
                if (unlikely(!key)) goto fail_string;
                top->field = schema_field_lookup(top->node, key);
                Py_DECREF(key);
            }
            if (top->field >= 0) {
                top->next_field = fields[top->field].next_guess;
                expect = fields[top->field].node;
            } else {
                expect = SchemaSkip;
            }
        } else {
            PyObject *key = TD_READ_KEY();
            if (unlikely(!key)) goto fail_string;
            if (unlikely(!_decoder_push_obj(&decode_obj_writer, &decode_obj_stack, &decode_obj_stack_end, key))) {
                Py_DECREF(key);
                goto failed_cleanup;
            }
            expect = top->node->children[0];
        }
        TD_SKIP_WS();
        if (likely(*cur == ':')) {
            cur++;
            goto value_begin;
        }
        goto fail_character_obj_sep;
    }
    if (*cur == '}') goto fail_trailing_comma;
    goto fail_character_obj_key;

obj_next:
    TD_SKIP_WS();
    if (likely(*cur == ',')) {
        cur++;
        TD_SKIP_WS();
        goto obj_key;
    }
    if (likely(*cur == '}')) {
        cur++;
        goto close_obj;
    }
    goto fail_character_obj_end;

close_obj:
    if (top->node->kind == SCHEMA_SKIP_DICT) {
        top = &frames[--depth - 1];
        goto skip_done;
    }
    PyObject **slots = decode_obj_stack + top->base;
    Py_ssize_t missing = -1;
    value = top->node->kind == SCHEMA_DICT ? decode_build_dict(slots, (usize)top->count)
                                           : ssrjson_schema_build_dataclass(top->node, slots, &missing);
    decode_obj_writer = slots;
    if (unlikely(!value)) {
        if (missing >= 0) {
            ssrjson_typed_error(frames, depth - 1, decode_obj_stack, ssrjson_cast(usize, cur - 1 - dat),
                                "missing required field '%U'", top->node->fields[missing].name);
        }
        goto failed_cleanup;
    }
    top = --depth ? &frames[depth - 1] : NULL;

value_done:
    if (unlikely(!depth)) goto doc_end;
    switch (top->node->kind) {
        case SCHEMA_LIST:
        case SCHEMA_TUPLE:
        case SCHEMA_FIXED_TUPLE:
        case SCHEMA_DICT:
            if (unlikely(!_decoder_push_obj(&decode_obj_writer, &decode_obj_stack, &decode_obj_stack_end, value)))
                goto failed_cleanup;
            break;
        case SCHEMA_DATACLASS:
            if (top->field >= 0) {
                Py_XSETREF(decode_obj_stack[top->base + top->field], value);
            } else {
                Py_DECREF(value);
            }
            break;
        default:
            Py_DECREF(value);
            break;
    }
    value = NULL;
skip_done:
    top->count++;
    if (schema_kind_is_array(top->node->kind)) goto arr_next;
    goto obj_next;

doc_end:
    TD_SKIP_WS();
    if (unlikely(cur < end)) goto fail_garbage;
    assert(decode_obj_writer == decode_obj_stack && !PyErr_Occurred());
    goto cleanup;

#define TD_RETURN_ERR(_pos, _msg)                                                                         \
    do {                                                                                                  \
        PyErr_Format(JSONDecodeError, "%s, at position %zu", _msg, ssrjson_cast(size_t, (_pos) - (dat))); \
        goto failed_cleanup;                                                                              \
    } while (0)

type_error:
    ssrjson_typed_error(frames, depth, decode_obj_stack, ssrjson_cast(usize, val_start - dat), "expected %s%s, got %s",
                        ssrjson_schema_name(expect), nullable ? " | None" : "", got);
    goto failed_cleanup;
fail_string:
    TD_RETURN_ERR(cur, "invalid string");
fail_number:
    TD_RETURN_ERR(cur, "invalid number");
fail_alloc:
    PyErr_NoMemory();
    goto failed_cleanup;
fail_trailing_comma:
    TD_RETURN_ERR(cur, "trailing comma is not allowed");
fail_literal_true:
    TD_RETURN_ERR(cur, "invalid literal, expected a valid literal such as 'true'");
fail_literal_false:
    TD_RETURN_ERR(cur, "invalid literal, expected a valid literal such as 'false'");
fail_literal_null:
    TD_RETURN_ERR(cur, "invalid literal, expected a valid literal such as 'null'");
fail_character_val:
    TD_RETURN_ERR(cur, "unexpected character, expected a valid JSON value");
fail_character_arr_end:
    TD_RETURN_ERR(cur, "unexpected character, expected a comma or a closing bracket");
fail_character_obj_key:
    TD_RETURN_ERR(cur, "unexpected character, expected a string for object key");
fail_character_obj_sep:
    TD_RETURN_ERR(cur, "unexpected character, expected a colon after object key");
fail_character_obj_end:
    TD_RETURN_ERR(cur, "unexpected character, expected a comma or a closing brace");
fail_garbage:
    TD_RETURN_ERR(cur, "unexpected content after document");
fail_ctn_grow:
    TD_RETURN_ERR(cur, "max recursion exceeded");

failed_cleanup:
    Py_CLEAR(value);
    for (decode_obj_stack_ptr_t obj_ptr = decode_obj_stack; obj_ptr < decode_obj_writer; obj_ptr++) {
        Py_XDECREF(*obj_ptr);
    }
cleanup:
    TD_FREE_BUFFER(string_buffer_head, need_dealloc);
    if (unlikely(decode_obj_stack_end - decode_obj_stack > SSRJSON_DECODE_OBJ_BUFFER_INIT_SIZE)) {
        SSRJSON_FREE(decode_obj_stack);
    }
    if (frames != frames_inline) SSRJSON_FREE(frames);
    return value;
#undef TD_RETURN_ERR
}

#undef TD_INLINE_FRAMES
#undef TD_UNTYPED
#undef TD_SKIP_NUMBER
#undef TD_KEY_IS
#undef TD_FIELD_BY_RAW_KEY
#undef TD_DIGIT
#undef TD_SKIP_WS
