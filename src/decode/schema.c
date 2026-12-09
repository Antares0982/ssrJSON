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

#include "schema.h"
#include "decode_shared.h"
#if PY_MINOR_VERSION < 12
#    include "structmember.h"
#    define Py_T_OBJECT_EX T_OBJECT_EX
#    define Py_READONLY READONLY
#endif

#if SSRJSON_GIL_ENABLED
#    define LOAD_PTR(_p_) (_p_)
#    define STORE_PTR(_p_, _v_) ((_p_) = (_v_))

force_inline void helper_lock(void) {}

force_inline void helper_unlock(void) {}

force_inline void publish_begin(void) {}

force_inline void publish_end(void) {}

force_inline u64 publish_count(void) { return 0; }

force_inline bool publish_overlapped(u64 count) { return false; }
#else
#    define LOAD_PTR(_p_) __atomic_load_n(&(_p_), __ATOMIC_ACQUIRE)
#    define STORE_PTR(_p_, _v_) __atomic_store_n(&(_p_), (_v_), __ATOMIC_RELEASE)

static PyMutex HelperMutex;

static void helper_lock(void) { PyMutex_Lock(&HelperMutex); }

static void helper_unlock(void) { PyMutex_Unlock(&HelperMutex); }

/* typing.get_type_hints copies class dicts with dict(vars(cls)), which fails when publish() adds to one meanwhile.
 * No lock may be held around either: annotations and metaclass setters may import a module whose importer is
 * waiting in loads(type=...). So publishes are only counted, and a copy that overlapped one is retried. */
static Py_ssize_t PublishActive;
static u64 PublishCount;

static void publish_begin(void) { __atomic_fetch_add(&PublishActive, 1, __ATOMIC_SEQ_CST); }

static void publish_end(void) {
    // counted before it stops being active, so a publish is always visible in one of the two
    __atomic_fetch_add(&PublishCount, 1, __ATOMIC_SEQ_CST);
    __atomic_fetch_sub(&PublishActive, 1, __ATOMIC_SEQ_CST);
}

static u64 publish_count(void) { return __atomic_load_n(&PublishCount, __ATOMIC_SEQ_CST); }

/* whether a publish() ran since publish_count() returned count */
static bool publish_overlapped(u64 count) {
    return __atomic_load_n(&PublishActive, __ATOMIC_SEQ_CST) || publish_count() != count;
}
#endif

SchemaNode *SchemaSkip = NULL;
SchemaNode *SchemaListOfAny = NULL;
SchemaNode *SchemaDictOfAny = NULL;
SchemaNode *SchemaSkipList = NULL;
SchemaNode *SchemaSkipDict = NULL;
static SchemaNode *SchemaAny = NULL;
static SchemaNode *SchemaNone = NULL;
static SchemaNode *SchemaBool = NULL;
static SchemaNode *SchemaInt = NULL;
static SchemaNode *SchemaFloat = NULL;
static SchemaNode *SchemaStr = NULL;
static SchemaNode *SchemaTupleOfAny = NULL;

static PyTypeObject *UnionType = NULL;
static PyObject *StrSchemaAttr = NULL;
static PyObject *StrPostInit = NULL;
static PyObject *StrOrigin = NULL;
static PyObject *StrArgs = NULL;
static PyObject *StrDataclassFields = NULL;

/* Filled on first use by ensure_helper(); HelperFields is stored last and marks the set as ready. */
static PyObject *HelperName = NULL;
static PyObject *HelperMissing = NULL;
static PyObject *TypingAny = NULL;
static PyObject *TypingUnion = NULL;
static PyObject *AnnotatedAlias = NULL;
static PyObject *HelperFields = NULL;

/*==============================================================================
 * Schema node type
 *============================================================================*/

static int schema_traverse(PyObject *op, visitproc visit, void *arg) {
    SchemaNode *self = (SchemaNode *)op;
    for (Py_ssize_t i = 0; i < Py_SIZE(self); i++) { Py_VISIT(self->children[i]); }
    Py_VISIT(self->cls);
    for (int i = 0; i < SCHEMA_WRAPPER_KINDS; i++) { Py_VISIT(self->wrappers[i]); }
    for (Py_ssize_t i = 0; i < self->nfields; i++) {
        SchemaField *field = &self->fields[i];
        Py_VISIT(field->name);
        Py_VISIT(field->node);
        Py_VISIT(field->default_value);
        Py_VISIT(field->default_factory);
    }
    return 0;
}

static int schema_clear(PyObject *op) {
    SchemaNode *self = (SchemaNode *)op;
    for (Py_ssize_t i = 0; i < Py_SIZE(self); i++) { Py_CLEAR(self->children[i]); }
    Py_CLEAR(self->cls);
    for (int i = 0; i < SCHEMA_WRAPPER_KINDS; i++) { Py_CLEAR(self->wrappers[i]); }
    for (Py_ssize_t i = 0; i < self->nfields; i++) {
        SchemaField *field = &self->fields[i];
        Py_CLEAR(field->node);
        Py_CLEAR(field->default_value);
        Py_CLEAR(field->default_factory);
    }
    return 0;
}

static void schema_dealloc(PyObject *op) {
    SchemaNode *self = (SchemaNode *)op;
    PyObject_GC_UnTrack(op);
    schema_clear(op);
    // the lookup table borrows the names
    for (Py_ssize_t i = 0; i < self->nfields; i++) { Py_CLEAR(self->fields[i].name); }
    SSRJSON_FREE(self->fields);
    SSRJSON_FREE(self->table);
    PyObject_GC_Del(op);
}

static PyTypeObject SchemaNode_Type = {
        PyVarObject_HEAD_INIT(NULL, 0).tp_name = "ssrjson._Schema",
        .tp_basicsize = sizeof(SchemaNode),
        .tp_itemsize = sizeof(SchemaNode *),
        .tp_dealloc = schema_dealloc,
        .tp_flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC,
        .tp_traverse = schema_traverse,
        .tp_clear = schema_clear,
};

/* Store node into an empty *slot; returns what *slot holds afterwards. */
static SchemaNode *install_node(SchemaNode **slot, SchemaNode *node) {
    SchemaNode *expected = NULL;
    if (__atomic_compare_exchange_n(slot, &expected, node, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return node;
    return expected;
}

static SchemaNode *schema_node_new(SchemaKind kind, Py_ssize_t nchildren) {
    SchemaNode *node = PyObject_GC_NewVar(SchemaNode, &SchemaNode_Type, nchildren);
    if (!node) return NULL;
    node->kind = kind;
    node->has_post_init = false;
    // a fixed-length tuple is built again by every loads() that names it
    node->shared = kind != SCHEMA_FIXED_TUPLE;
    memset(node->wrappers, 0, sizeof(node->wrappers));
    node->cls = NULL;
    node->nfields = 0;
    node->first_guess = 0;
    node->fields = NULL;
    node->table_mask = 0;
    node->table = NULL;
    memset(node->children, 0, sizeof(SchemaNode *) * (usize)nchildren);
    PyObject_GC_Track(node);
    return node;
}

/* Slot of `kind` in SchemaNode.wrappers, or -1. */
static int wrapper_index(SchemaKind kind) {
    switch (kind) {
        case SCHEMA_LIST:
            return 0;
        case SCHEMA_TUPLE:
            return 1;
        case SCHEMA_DICT:
            return 2;
        case SCHEMA_OPTIONAL:
            return 3;
        default:
            return -1;
    }
}

/* Steals child. Kept on a shared child, so resolving e.g. list[User] again allocates nothing. */
static SchemaNode *schema_node_with_child(SchemaKind kind, SchemaNode *child) {
    int w = child->shared ? wrapper_index(kind) : -1;
    SchemaNode *node = w >= 0 ? LOAD_PTR(child->wrappers[w]) : NULL;
    if (node) {
        // child keeps node alive only while child itself is
        Py_INCREF(node);
        Py_DECREF(child);
        return node;
    }
    node = schema_node_new(kind, 1);
    if (!node) {
        Py_DECREF(child);
        return NULL;
    }
    node->children[0] = child;
    node->shared = child->shared;
    if (w >= 0) {
        SchemaNode *kept = install_node(&child->wrappers[w], node);
        Py_INCREF(kept);
        if (kept != node) Py_DECREF(node);
        node = kept;
    }
    return node;
}

const char *ssrjson_schema_name(SchemaNode *node) {
    static const char *const names[SCHEMA_SKIP_DICT + 1] = {
            [SCHEMA_NONE] = "None",   [SCHEMA_BOOL] = "bool",         [SCHEMA_INT] = "int",
            [SCHEMA_FLOAT] = "float", [SCHEMA_STR] = "str",           [SCHEMA_LIST] = "list",
            [SCHEMA_TUPLE] = "tuple", [SCHEMA_FIXED_TUPLE] = "tuple", [SCHEMA_DICT] = "dict",
    };
    if (node->kind == SCHEMA_DATACLASS) return node->cls->tp_name;
    // untyped values never fail a type check
    return names[node->kind] ? names[node->kind] : "Any";
}

/*==============================================================================
 * Compiler
 *============================================================================*/

/* *pending: {cls: node} compiled by this resolve() and not yet published; created on the first dataclass */
static SchemaNode *compile_type(PyObject **pending, PyObject *tp);

static int get_optional_attr(PyObject *obj, PyObject *name, PyObject **out) {
#if PY_MINOR_VERSION >= 13
    return PyObject_GetOptionalAttr(obj, name, out);
#else
    return _PyObject_LookupAttr(obj, name, out);
#endif
}

/* 1 with a new reference in *out, 0 if missing, -1 on error. */
static int dict_get_ref(PyObject *dict, PyObject *key, PyObject **out) {
#if PY_MINOR_VERSION >= 13
    return PyDict_GetItemRef(dict, key, out);
#else
    *out = PyDict_GetItemWithError(dict, key);
    if (*out) {
        Py_INCREF(*out);
        return 1;
    }
    return PyErr_Occurred() ? -1 : 0;
#endif
}

/* The schema `cls` published for itself; a subclass inherits its base's attribute but not its schema. */
static int lookup_published(PyTypeObject *cls, SchemaNode **out) {
    *out = NULL;
    if (!(cls->tp_flags & Py_TPFLAGS_HEAPTYPE) || !cls->tp_dict) return 0;
    PyObject *value;
    int r = dict_get_ref(cls->tp_dict, StrSchemaAttr, &value);
    if (r <= 0) return r;
    if (Py_IS_TYPE(value, &SchemaNode_Type) && ((SchemaNode *)value)->kind == SCHEMA_DATACLASS &&
        ((SchemaNode *)value)->cls == cls) {
        *out = (SchemaNode *)value;
        return 1;
    }
    Py_DECREF(value);
    return 0;
}

static int ensure_helper(void) {
    if (LOAD_PTR(HelperFields)) return 0;
    PyObject *mod = PyImport_Import(HelperName);
    if (!mod) return -1;
    PyObject *fields = PyObject_GetAttrString(mod, "dataclass_fields");
    PyObject *missing = PyObject_GetAttrString(mod, "MISSING");
    PyObject *any = PyObject_GetAttrString(mod, "Any");
    PyObject *typing_union = PyObject_GetAttrString(mod, "Union");
    PyObject *annotated = PyObject_GetAttrString(mod, "AnnotatedAlias");
    Py_DECREF(mod);
    int ret = -1;
    if (fields && missing && any && typing_union && annotated) {
        helper_lock();
        if (!HelperFields) {
            HelperMissing = missing;
            TypingUnion = typing_union;
            AnnotatedAlias = annotated;
            STORE_PTR(TypingAny, any);
            STORE_PTR(HelperFields, fields);
            fields = missing = any = typing_union = annotated = NULL;
        }
        helper_unlock();
        ret = 0;
    }
    Py_XDECREF(fields);
    Py_XDECREF(missing);
    Py_XDECREF(any);
    Py_XDECREF(typing_union);
    Py_XDECREF(annotated);
    return ret;
}

/* Instances are built with tp_alloc and filled in place, so nothing but object may give them a native layout. */
static int check_layout(PyTypeObject *cls) {
    if (cls->tp_flags & Py_TPFLAGS_IS_ABSTRACT) {
        PyErr_Format(PyExc_TypeError, "cannot decode into abstract dataclass %s", cls->tp_name);
        return -1;
    }
    for (PyTypeObject *base = cls->tp_base; base && base != &PyBaseObject_Type; base = base->tp_base) {
        // Classes from `class` statements share subtype_dealloc and only add __dict__, __weakref__ or __slots__.
        bool python_class = base->tp_dealloc == cls->tp_dealloc && base->tp_itemsize == 0;
        bool object_shaped = base->tp_basicsize == PyBaseObject_Type.tp_basicsize && base->tp_itemsize == 0;
        if (!python_class && !object_shaped) {
            PyErr_Format(PyExc_TypeError, "dataclass %s has a base class with an incompatible native layout: %s",
                         cls->tp_name, base->tp_name);
            return -1;
        }
    }
    return 0;
}

/* Offset of the writable object slot that stores `name`, or 0 when the field goes through setattr. */
static Py_ssize_t find_slot_offset(PyTypeObject *cls, PyObject *name) {
    PyObject *mro = cls->tp_mro;
    if (!mro || !PyTuple_Check(mro)) return 0;
    for (Py_ssize_t i = 0; i < PyTuple_GET_SIZE(mro); i++) {
        PyObject *base = PyTuple_GET_ITEM(mro, i);
        PyObject *dict = PyType_Check(base) ? ((PyTypeObject *)base)->tp_dict : NULL;
        if (!dict) continue;
        PyObject *descr;
        int r = dict_get_ref(dict, name, &descr);
        if (r < 0) {
            PyErr_Clear();
            return 0;
        }
        if (r == 0) continue;
        Py_ssize_t offset = 0;
        if (Py_IS_TYPE(descr, &PyMemberDescr_Type) && PyType_IsSubtype(cls, PyDescr_TYPE(descr))) {
            PyMemberDef *member = ((PyMemberDescrObject *)descr)->d_member;
            if (member->type == Py_T_OBJECT_EX && !(member->flags & Py_READONLY)) offset = member->offset;
        }
        Py_DECREF(descr);
        return offset;
    }
    return 0;
}

static int build_field_table(SchemaNode *node) {
    Py_ssize_t ninput = 0;
    for (Py_ssize_t i = 0; i < node->nfields; i++) ninput += node->fields[i].init;
    usize cap = 1;
    while (cap < ssrjson_cast(usize, ninput) * 2 + 1) cap <<= 1;
    node->table = ssrjson_calloc(cap, sizeof(SchemaFieldSlot));
    if (!node->table) {
        PyErr_NoMemory();
        return -1;
    }
    node->table_mask = cap - 1;
    for (Py_ssize_t i = 0; i < node->nfields; i++) {
        SchemaField *field = &node->fields[i];
        if (!field->init) continue;
        u64 hash = schema_str_hash(field->name);
        usize j = schema_key_slot(hash, node->table_mask);
        while (node->table[j].name) j = (j + 1) & node->table_mask;
        node->table[j].name = field->name;
        node->table[j].hash = hash;
        node->table[j].index = i;
    }
    return 0;
}

/* The helper's description of cls, retried when a concurrent publish() broke its copy of a class dict. */
static PyObject *describe_dataclass(PyTypeObject *cls) {
    for (;;) {
        u64 count = publish_count();
        PyObject *desc = PyObject_CallOneArg(HelperFields, (PyObject *)cls);
        if (desc || !(PyErr_ExceptionMatches(PyExc_RuntimeError) || PyErr_ExceptionMatches(PyExc_KeyError))) {
            return desc;
        }
        if (!publish_overlapped(count)) return NULL;
        PyErr_Clear();
    }
}

static SchemaNode *compile_dataclass(PyObject **pending, PyTypeObject *cls) {
    SchemaNode *node;
    PyObject *desc = NULL;
    int r;
    if (*pending) {
        r = dict_get_ref(*pending, (PyObject *)cls, (PyObject **)&node);
        if (r < 0) return NULL;
        if (r > 0) return node;
    } else {
        *pending = PyDict_New();
        if (!*pending) return NULL;
    }
    if (check_layout(cls) < 0) return NULL;
    node = schema_node_new(SCHEMA_DATACLASS, 0);
    if (!node) return NULL;
    Py_INCREF(cls);
    node->cls = cls;
    // registered before the fields compile, so self and mutual references find it
    if (PyDict_SetItem(*pending, (PyObject *)cls, (PyObject *)node) < 0) goto fail;
    if (ensure_helper() < 0) goto fail;

    desc = describe_dataclass(cls);
    if (!desc) goto fail;
    if (!PyTuple_Check(desc) || PyTuple_GET_SIZE(desc) != 2 || !PyTuple_Check(PyTuple_GET_ITEM(desc, 0))) {
        PyErr_SetString(PyExc_SystemError, "invalid dataclass description");
        goto fail;
    }
    PyObject *fields = PyTuple_GET_ITEM(desc, 0);
    Py_ssize_t nfields = PyTuple_GET_SIZE(fields);
    if (nfields) {
        node->fields = ssrjson_calloc((usize)nfields, sizeof(SchemaField));
        if (!node->fields) {
            PyErr_NoMemory();
            goto fail;
        }
        node->nfields = nfields;
    }
    for (Py_ssize_t i = 0; i < nfields; i++) {
        PyObject *item = PyTuple_GET_ITEM(fields, i);
        if (!PyTuple_Check(item) || PyTuple_GET_SIZE(item) != 5 || !PyUnicode_CheckExact(PyTuple_GET_ITEM(item, 0))) {
            PyErr_SetString(PyExc_SystemError, "invalid dataclass field description");
            goto fail;
        }
        SchemaField *field = &node->fields[i];
        field->name = Py_NewRef(PyTuple_GET_ITEM(item, 0));
        if (PyUnicode_IS_ASCII(field->name)) {
            field->ascii_name = PyUnicode_DATA(field->name);
            field->name_len = PyUnicode_GET_LENGTH(field->name);
        }
        int init = PyObject_IsTrue(PyTuple_GET_ITEM(item, 2));
        if (init < 0) goto fail;
        field->init = init;
        PyObject *default_value = PyTuple_GET_ITEM(item, 3);
        PyObject *default_factory = PyTuple_GET_ITEM(item, 4);
        if (default_value != HelperMissing) field->default_value = Py_NewRef(default_value);
        if (default_factory != HelperMissing) field->default_factory = Py_NewRef(default_factory);
        // init=False fields never take input, so their type may be anything (set, re.Pattern, Lock, ...)
        if (init) {
            field->node = compile_type(pending, PyTuple_GET_ITEM(item, 1));
            if (!field->node) goto fail;
        }
        field->slot_offset = find_slot_offset(cls, field->name);
    }
    // the guess is compared with the raw key, so it skips fields without input or without an ASCII name
    Py_ssize_t guess = nfields;
    for (Py_ssize_t i = nfields - 1; i >= 0; i--) {
        node->fields[i].next_guess = guess;
        if (node->fields[i].init && node->fields[i].ascii_name) guess = i;
    }
    node->first_guess = guess;
    int has_post_init = PyObject_IsTrue(PyTuple_GET_ITEM(desc, 1));
    Py_CLEAR(desc);
    if (has_post_init < 0) goto fail;
    node->has_post_init = has_post_init;
    if (build_field_table(node) < 0) goto fail;
    return node;
fail:
    Py_XDECREF(desc);
    Py_DECREF(node);
    return NULL;
}

static SchemaNode *unsupported(PyObject *tp) {
    PyErr_Format(PyExc_TypeError, "unsupported type for ssrjson.loads(): %R", tp);
    return NULL;
}

/* list[...], dict[...] and tuple[...], spelled with builtins or typing; bare typing.List etc. have no __args__. */
static SchemaNode *compile_container(PyObject **pending, PyObject *tp, PyObject *origin) {
    PyObject *args;
    int r = get_optional_attr(tp, StrArgs, &args);
    if (r < 0) return NULL;
    if (r == 0) return compile_type(pending, origin);
    SchemaNode *node = NULL;
    Py_ssize_t nargs = PyTuple_Check(args) ? PyTuple_GET_SIZE(args) : -1;
    if (origin == (PyObject *)&PyList_Type && nargs == 1) {
        SchemaNode *child = compile_type(pending, PyTuple_GET_ITEM(args, 0));
        if (child) node = schema_node_with_child(SCHEMA_LIST, child);
    } else if (origin == (PyObject *)&PyDict_Type && nargs == 2) {
        if (PyTuple_GET_ITEM(args, 0) == (PyObject *)&PyUnicode_Type) {
            SchemaNode *child = compile_type(pending, PyTuple_GET_ITEM(args, 1));
            if (child) node = schema_node_with_child(SCHEMA_DICT, child);
        } else {
            PyErr_Format(PyExc_TypeError, "dict keys must be str for ssrjson.loads(), got %R", tp);
        }
    } else if (origin == (PyObject *)&PyTuple_Type && nargs == 2 && PyTuple_GET_ITEM(args, 1) == Py_Ellipsis) {
        SchemaNode *child = compile_type(pending, PyTuple_GET_ITEM(args, 0));
        if (child) node = schema_node_with_child(SCHEMA_TUPLE, child);
    } else if (origin == (PyObject *)&PyTuple_Type && nargs >= 0) {
        node = schema_node_new(SCHEMA_FIXED_TUPLE, nargs);
        for (Py_ssize_t i = 0; node && i < nargs; i++) {
            PyObject *arg = PyTuple_GET_ITEM(args, i);
            node->children[i] = arg == Py_Ellipsis ? unsupported(tp) : compile_type(pending, arg);
            if (!node->children[i]) Py_CLEAR(node);
        }
    } else {
        unsupported(tp);
    }
    Py_DECREF(args);
    return node;
}

/* X | None, also spelled Optional[X] or Union[X, None] */
static SchemaNode *compile_union(PyObject **pending, PyObject *tp) {
    PyObject *args = PyObject_GetAttr(tp, StrArgs);
    if (!args) return NULL;
    PyObject *none_type = (PyObject *)Py_TYPE(Py_None);
    PyObject *other = NULL;
    if (PyTuple_Check(args) && PyTuple_GET_SIZE(args) == 2) {
        if (PyTuple_GET_ITEM(args, 0) == none_type) other = PyTuple_GET_ITEM(args, 1);
        else if (PyTuple_GET_ITEM(args, 1) == none_type)
            other = PyTuple_GET_ITEM(args, 0);
    }
    if (!other) {
        Py_DECREF(args);
        PyErr_Format(
                PyExc_TypeError, "unsupported union type for ssrjson.loads(): %R; only `T | None` is supported", tp);
        return NULL;
    }
    SchemaNode *child = compile_type(pending, other);
    Py_DECREF(args);
    // the decoder unwraps a single OPTIONAL layer
    if (!child || child->kind == SCHEMA_ANY || child->kind == SCHEMA_OPTIONAL) return child;
    return schema_node_with_child(SCHEMA_OPTIONAL, child);
}

/* typing.Any and typing-module aliases: List[...], Optional[...], Annotated[...], ... */
static SchemaNode *compile_typing(PyObject **pending, PyObject *tp) {
    if (ensure_helper() < 0) return NULL;
    if (tp == TypingAny) return (SchemaNode *)Py_NewRef(SchemaAny);
    PyObject *origin;
    int r = get_optional_attr(tp, StrOrigin, &origin);
    if (r <= 0) return r < 0 ? NULL : unsupported(tp);
    SchemaNode *node;
    if (Py_IS_TYPE(tp, (PyTypeObject *)AnnotatedAlias)) {
        // Annotated[T, ...] keeps T in __origin__
        node = compile_type(pending, origin);
    } else if (origin == TypingUnion) {
        node = compile_union(pending, tp);
    } else if (origin == (PyObject *)&PyList_Type || origin == (PyObject *)&PyDict_Type ||
               origin == (PyObject *)&PyTuple_Type) {
        node = compile_container(pending, tp, origin);
    } else {
        node = unsupported(tp);
    }
    Py_DECREF(origin);
    return node;
}

static SchemaNode *compile_type_impl(PyObject **pending, PyObject *tp) {
    if (tp == LOAD_PTR(TypingAny)) return (SchemaNode *)Py_NewRef(SchemaAny);
    if (tp == (PyObject *)&PyLong_Type) return (SchemaNode *)Py_NewRef(SchemaInt);
    if (tp == (PyObject *)&PyUnicode_Type) return (SchemaNode *)Py_NewRef(SchemaStr);
    if (tp == (PyObject *)&PyFloat_Type) return (SchemaNode *)Py_NewRef(SchemaFloat);
    if (tp == (PyObject *)&PyBool_Type) return (SchemaNode *)Py_NewRef(SchemaBool);
    if (tp == Py_None || tp == (PyObject *)Py_TYPE(Py_None)) return (SchemaNode *)Py_NewRef(SchemaNone);
    if (tp == (PyObject *)&PyList_Type) return (SchemaNode *)Py_NewRef(SchemaListOfAny);
    if (tp == (PyObject *)&PyDict_Type) return (SchemaNode *)Py_NewRef(SchemaDictOfAny);
    if (tp == (PyObject *)&PyTuple_Type) return (SchemaNode *)Py_NewRef(SchemaTupleOfAny);
    if (Py_IS_TYPE(tp, &Py_GenericAliasType)) {
        PyObject *origin = PyObject_GetAttr(tp, StrOrigin);
        if (!origin) return NULL;
        SchemaNode *node = compile_container(pending, tp, origin);
        Py_DECREF(origin);
        return node;
    }
    if (Py_IS_TYPE(tp, UnionType)) return compile_union(pending, tp);
    if (PyType_Check(tp)) {
        SchemaNode *node;
        int r = lookup_published((PyTypeObject *)tp, &node);
        if (r != 0) return r < 0 ? NULL : node;
        PyObject *dataclass_fields;
        r = get_optional_attr(tp, StrDataclassFields, &dataclass_fields);
        if (r < 0) return NULL;
        if (r > 0) {
            Py_DECREF(dataclass_fields);
            return compile_dataclass(pending, (PyTypeObject *)tp);
        }
    }
    return compile_typing(pending, tp);
}

static SchemaNode *compile_type(PyObject **pending, PyObject *tp) {
    if (Py_EnterRecursiveCall(" while compiling a type for ssrjson.loads()")) return NULL;
    SchemaNode *node = compile_type_impl(pending, tp);
    Py_LeaveRecursiveCall();
    return node;
}

/* Attach each new dataclass schema to its class; on failure none of this call's schemas stay attached. */
static int publish(PyObject *pending) {
    PyObject *published = PyList_New(0);
    if (!published) return -1;
    int ret = 0;
    publish_begin();
    Py_ssize_t pos = 0;
    PyObject *cls, *node;
    while (PyDict_Next(pending, &pos, &cls, &node)) {
        SchemaNode *existing;
        int r = lookup_published((PyTypeObject *)cls, &existing);
        if (r < 0) goto fail;
        if (r > 0) {
            // published meanwhile by another thread or a nested loads(); its graph is equivalent
            Py_DECREF(existing);
            continue;
        }
        // type.__setattr__ itself, skipping a metaclass __setattr__
        if (PyType_Type.tp_setattro(cls, StrSchemaAttr, node) < 0) goto fail;
        if (PyList_Append(published, cls) < 0) {
            PyType_Type.tp_setattro(cls, StrSchemaAttr, NULL);
            goto fail;
        }
    }
    goto done;
fail:;
#if PY_MINOR_VERSION >= 12
    PyObject *exc = PyErr_GetRaisedException();
#else
    PyObject *type, *value, *tb;
    PyErr_Fetch(&type, &value, &tb);
#endif
    for (Py_ssize_t i = 0; i < PyList_GET_SIZE(published); i++) {
        if (PyType_Type.tp_setattro(PyList_GET_ITEM(published, i), StrSchemaAttr, NULL) < 0) PyErr_Clear();
    }
#if PY_MINOR_VERSION >= 12
    PyErr_SetRaisedException(exc);
#else
    PyErr_Restore(type, value, tb);
#endif
    ret = -1;
done:
    publish_end();
    Py_DECREF(published);
    return ret;
}

int ssrjson_schema_resolve(PyObject *tp, SchemaNode **out) {
    PyObject *pending = NULL;
    SchemaNode *node = compile_type(&pending, tp);
    if (pending) {
        if (node && publish(pending) < 0) Py_CLEAR(node);
        Py_DECREF(pending);
    }
    *out = NULL;
    if (!node) return -1;
    if (node->kind == SCHEMA_ANY) {
        Py_DECREF(node);
        return 0;
    }
    *out = node;
    return 0;
}

/*==============================================================================
 * Decoding support
 *============================================================================*/

PyObject *ssrjson_schema_build_dataclass(SchemaNode *node, PyObject **slots, Py_ssize_t *missing) {
    SchemaField *fields = node->fields;
    Py_ssize_t nfields = node->nfields;
    PyObject *obj = NULL;
    *missing = -1;
    for (Py_ssize_t i = 0; i < nfields; i++) {
        if (!slots[i] && fields[i].init && !fields[i].default_value && !fields[i].default_factory) {
            *missing = i;
            goto fail;
        }
    }
    for (Py_ssize_t i = 0; i < nfields; i++) {
        if (slots[i]) continue;
        if (fields[i].default_factory) {
            slots[i] = PyObject_CallNoArgs(fields[i].default_factory);
            if (!slots[i]) goto fail;
        } else if (fields[i].default_value) {
            slots[i] = Py_NewRef(fields[i].default_value);
        }
    }
    PyTypeObject *cls = node->cls;
    obj = cls->tp_alloc(cls, 0);
    if (!obj) goto fail;
    // declaration order, so instance dicts share keys with ones built by __init__
    for (Py_ssize_t i = 0; i < nfields; i++) {
        PyObject *value = slots[i];
        if (!value) continue;
        slots[i] = NULL;
        if (fields[i].slot_offset) {
            PyObject **addr = ssrjson_cast(PyObject **, ssrjson_cast(char *, obj) + fields[i].slot_offset);
            Py_XSETREF(*addr, value);
        } else {
            int r = PyObject_GenericSetAttr(obj, fields[i].name, value);
            Py_DECREF(value);
            if (r < 0) goto fail;
        }
    }
    if (node->has_post_init) {
        PyObject *r = PyObject_CallMethodNoArgs(obj, StrPostInit);
        if (!r) goto fail;
        Py_DECREF(r);
    }
    return obj;
fail:
    Py_XDECREF(obj);
    for (Py_ssize_t i = 0; i < nfields; i++) { Py_CLEAR(slots[i]); }
    return NULL;
}

static PyObject *format_path(const TypedFrame *frames, Py_ssize_t depth, PyObject *const *stack) {
    PyObject *path = PyUnicode_FromString("$");
    for (Py_ssize_t i = 0; path && i < depth; i++) {
        const TypedFrame *frame = &frames[i];
        PyObject *part;
        switch (frame->node->kind) {
            case SCHEMA_DICT:
                part = PyUnicode_FromFormat("[%R]", stack[frame->base + 2 * frame->count]);
                break;
            case SCHEMA_DATACLASS:
                // values of skipped fields never fail a type check
                assert(frame->field >= 0);
                part = PyUnicode_FromFormat(".%U", frame->node->fields[frame->field].name);
                break;
            default:
                part = PyUnicode_FromFormat("[%zd]", frame->count);
                break;
        }
        PyUnicode_AppendAndDel(&path, part);
    }
    return path;
}

void ssrjson_typed_error(const TypedFrame *frames, Py_ssize_t depth, PyObject *const *stack, usize pos, const char *fmt,
                         ...) {
    va_list vargs;
    va_start(vargs, fmt);
    PyObject *msg = PyUnicode_FromFormatV(fmt, vargs);
    va_end(vargs);
    if (!msg) return;
    PyObject *path = format_path(frames, depth, stack);
    if (path) {
        PyErr_Format(JSONDecodeError, "%U at %U, at position %zu", msg, path, (size_t)pos);
        Py_DECREF(path);
    }
    Py_DECREF(msg);
}

/*==============================================================================
 * Module state
 *============================================================================*/

static PyObject *helper_module_name(PyObject *module) {
    PyObject *name = PyModule_GetNameObject(module);
    if (!name) return NULL;
    // "ssrjson.ssrjson" inside the package, plain "ssrjson" when the extension sits on sys.path itself
    Py_ssize_t dot = PyUnicode_FindChar(name, '.', 0, PyUnicode_GET_LENGTH(name), -1);
    PyObject *ret;
    if (dot == -2) {
        ret = NULL;
    } else if (dot < 0) {
        ret = PyUnicode_FromString("_ssrjson_schema");
    } else {
        PyObject *package = PyUnicode_Substring(name, 0, dot);
        ret = package ? PyUnicode_FromFormat("%U._ssrjson_schema", package) : NULL;
        Py_XDECREF(package);
    }
    Py_DECREF(name);
    return ret;
}

int ssrjson_schema_init(PyObject *module) {
    if (SchemaAny) return 0;
    if (PyType_Ready(&SchemaNode_Type) < 0) return -1;
    PyObject *u;
    if (!(HelperName = helper_module_name(module)) ||
        !(StrSchemaAttr = PyUnicode_InternFromString("__ssrjson_schema__")) ||
        !(StrPostInit = PyUnicode_InternFromString("__post_init__")) ||
        !(StrOrigin = PyUnicode_InternFromString("__origin__")) ||
        !(StrArgs = PyUnicode_InternFromString("__args__")) ||
        !(StrDataclassFields = PyUnicode_InternFromString("__dataclass_fields__")) ||
        !(u = PyNumber_Or((PyObject *)&PyLong_Type, Py_None)))
        goto fail;
    UnionType = (PyTypeObject *)Py_NewRef(Py_TYPE(u));
    Py_DECREF(u);
    if (!(SchemaSkip = schema_node_new(SCHEMA_SKIP, 0)) || !(SchemaNone = schema_node_new(SCHEMA_NONE, 0)) ||
        !(SchemaBool = schema_node_new(SCHEMA_BOOL, 0)) || !(SchemaInt = schema_node_new(SCHEMA_INT, 0)) ||
        !(SchemaFloat = schema_node_new(SCHEMA_FLOAT, 0)) || !(SchemaStr = schema_node_new(SCHEMA_STR, 0)) ||
        !(SchemaAny = schema_node_new(SCHEMA_ANY, 0)) ||
        !(SchemaListOfAny = schema_node_with_child(SCHEMA_LIST, (SchemaNode *)Py_NewRef(SchemaAny))) ||
        !(SchemaDictOfAny = schema_node_with_child(SCHEMA_DICT, (SchemaNode *)Py_NewRef(SchemaAny))) ||
        !(SchemaTupleOfAny = schema_node_with_child(SCHEMA_TUPLE, (SchemaNode *)Py_NewRef(SchemaAny))) ||
        !(SchemaSkipList = schema_node_with_child(SCHEMA_SKIP_LIST, (SchemaNode *)Py_NewRef(SchemaSkip))) ||
        !(SchemaSkipDict = schema_node_with_child(SCHEMA_SKIP_DICT, (SchemaNode *)Py_NewRef(SchemaSkip))))
        goto fail;
    return 0;
fail:
    ssrjson_schema_free();
    return -1;
}

void ssrjson_schema_free(void) {
    Py_CLEAR(SchemaSkip);
    Py_CLEAR(SchemaListOfAny);
    Py_CLEAR(SchemaDictOfAny);
    Py_CLEAR(SchemaSkipList);
    Py_CLEAR(SchemaSkipDict);
    Py_CLEAR(SchemaAny);
    Py_CLEAR(SchemaNone);
    Py_CLEAR(SchemaBool);
    Py_CLEAR(SchemaInt);
    Py_CLEAR(SchemaFloat);
    Py_CLEAR(SchemaStr);
    Py_CLEAR(SchemaTupleOfAny);
    Py_CLEAR(UnionType);
    Py_CLEAR(StrSchemaAttr);
    Py_CLEAR(StrPostInit);
    Py_CLEAR(StrOrigin);
    Py_CLEAR(StrArgs);
    Py_CLEAR(StrDataclassFields);
    Py_CLEAR(HelperName);
    Py_CLEAR(HelperMissing);
    Py_CLEAR(TypingAny);
    Py_CLEAR(TypingUnion);
    Py_CLEAR(AnnotatedAlias);
    Py_CLEAR(HelperFields);
}
