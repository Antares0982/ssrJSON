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

#ifndef SSRJSON_DECODE_SCHEMA_H
#define SSRJSON_DECODE_SCHEMA_H

#include "ssrjson.h"

/* Node kinds for `loads(s, type=...)`. The order matters: see the range checks below. */
typedef enum SchemaKind {
    SCHEMA_ANY,
    SCHEMA_SKIP, /* unknown dataclass field: validated, then dropped */
    SCHEMA_NONE,
    SCHEMA_BOOL,
    SCHEMA_INT,
    SCHEMA_FLOAT,
    SCHEMA_STR,
    SCHEMA_OPTIONAL,
    /* arrays */
    SCHEMA_LIST,
    SCHEMA_TUPLE,       /* tuple[T, ...] */
    SCHEMA_FIXED_TUPLE, /* tuple[A, B, ...] */
    SCHEMA_SKIP_LIST,
    /* objects */
    SCHEMA_DICT,
    SCHEMA_DATACLASS,
    SCHEMA_SKIP_DICT,
} SchemaKind;

force_inline bool schema_kind_is_untyped(SchemaKind kind) { return kind <= SCHEMA_SKIP; }

force_inline bool schema_kind_is_array(SchemaKind kind) { return kind >= SCHEMA_LIST && kind <= SCHEMA_SKIP_LIST; }

force_inline bool schema_kind_is_object(SchemaKind kind) { return kind >= SCHEMA_DICT; }

typedef struct SchemaNode SchemaNode;

#define SCHEMA_WRAPPER_KINDS 4

typedef struct SchemaField {
    PyObject *name;
    const char *ascii_name; /* data of `name` when it is ASCII, else NULL */
    Py_ssize_t name_len;
    Py_ssize_t next_guess; /* the field a key after this one most likely names, see first_guess */
    SchemaNode *node;
    PyObject *default_value;   /* NULL: no default */
    PyObject *default_factory; /* NULL: no default factory */
    Py_ssize_t slot_offset;    /* > 0: stored straight into this __slots__ member */
    bool init;
} SchemaField;

typedef struct SchemaFieldSlot {
    PyObject *name; /* NULL marks an empty slot */
    u64 hash;       /* schema_str_hash(name) */
    Py_ssize_t index;
} SchemaFieldSlot;

struct SchemaNode {
    PyVarObject ob_base; /* ob_size: number of children */
    SchemaKind kind;
    bool has_post_init;
    bool shared;                                /* outlives the loads() call that made it, so it can keep wrappers */
    SchemaNode *wrappers[SCHEMA_WRAPPER_KINDS]; /* list, tuple, dict and optional of this node, made on first use */
    /* SCHEMA_DATACLASS */
    PyTypeObject *cls;
    Py_ssize_t nfields;
    /* the field the first key most likely names: the first that takes input and has an ASCII name, or nfields */
    Py_ssize_t first_guess;
    SchemaField *fields;
    usize table_mask;
    SchemaFieldSlot *table; /* fields that take input (init=True), open addressing */
    SchemaNode *children[];
};

/* One open container of the typed decoder. */
typedef struct TypedFrame {
    SchemaNode *node;
    Py_ssize_t base;       /* object stack index of the first value (dataclass: of the field slots) */
    Py_ssize_t count;      /* values read so far */
    Py_ssize_t field;      /* dataclass: field of the value being read, -1 when it is skipped */
    Py_ssize_t next_field; /* dataclass: field the next key most likely names */
} TypedFrame;

extern SchemaNode *SchemaSkip;
extern SchemaNode *SchemaListOfAny;
extern SchemaNode *SchemaDictOfAny;
extern SchemaNode *SchemaSkipList;
extern SchemaNode *SchemaSkipDict;

int ssrjson_schema_init(PyObject *module);
void ssrjson_schema_free(void);

/* Compile `tp`; *out is a new reference, or NULL when `tp` is Any (decode untyped). */
int ssrjson_schema_resolve(PyObject *tp, SchemaNode **out);

/* Build a dataclass instance from slots[0..nfields), consuming and clearing the slots even on failure.
 * Returns NULL with an exception, or NULL with *missing set to a required field's index. */
PyObject *ssrjson_schema_build_dataclass(SchemaNode *node, PyObject **slots, Py_ssize_t *missing);

/* Raise JSONDecodeError "<fmt> at <path>, at position <pos>" for the value being read in frames[0..depth). */
void ssrjson_typed_error(const TypedFrame *frames, Py_ssize_t depth, PyObject *const *stack, usize pos, const char *fmt,
                         ...);

const char *ssrjson_schema_name(SchemaNode *node);

force_inline bool schema_unicode_eq(PyObject *a, PyObject *b) {
    Py_ssize_t len = PyUnicode_GET_LENGTH(a);
    int kind = PyUnicode_KIND(a);
    return len == PyUnicode_GET_LENGTH(b) && kind == PyUnicode_KIND(b) &&
           memcmp(PyUnicode_DATA(a), PyUnicode_DATA(b), ssrjson_cast(usize, len) * ssrjson_cast(usize, kind)) == 0;
}

/* FNV-1a over code points, so a key hashes the same read raw from the input or as a str. */
#define SCHEMA_KEY_HASH_SEED 0xcbf29ce484222325ULL

force_inline u64 schema_key_hash_step(u64 hash, u32 c) { return (hash ^ c) * 0x100000001b3ULL; }

force_inline u64 schema_str_hash(PyObject *s) {
    int kind = PyUnicode_KIND(s);
    const void *data = PyUnicode_DATA(s);
    u64 hash = SCHEMA_KEY_HASH_SEED;
    for (Py_ssize_t i = 0; i < PyUnicode_GET_LENGTH(s); i++)
        hash = schema_key_hash_step(hash, PyUnicode_READ(kind, data, i));
    return hash;
}

/* The low bits of an FNV product only depend on the low bits of the input, so fold in the high half. */
force_inline usize schema_key_slot(u64 hash, usize mask) { return ssrjson_cast(usize, hash ^ (hash >> 32)) & mask; }

/* Field index of `key`, or -1 when it takes no input. */
force_inline Py_ssize_t schema_field_lookup(SchemaNode *node, PyObject *key) {
    u64 hash = schema_str_hash(key);
    usize mask = node->table_mask;
    for (usize i = schema_key_slot(hash, mask); node->table[i].name; i = (i + 1) & mask) {
        SchemaFieldSlot *slot = &node->table[i];
        if (slot->hash == hash && schema_unicode_eq(slot->name, key)) return slot->index;
    }
    return -1;
}

#endif // SSRJSON_DECODE_SCHEMA_H
