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

force_inline void compile_lock(void) {}

force_inline void compile_unlock(void) {}
#else
#    define LOAD_PTR(_p_) __atomic_load_n(&(_p_), __ATOMIC_ACQUIRE)
#    define STORE_PTR(_p_, _v_) __atomic_store_n(&(_p_), (_v_), __ATOMIC_RELEASE)
/* Compiling copies class dicts (typing.get_type_hints does dict(vars(cls))) while publishing adds to them,
 * so compilations take turns. Reentrant: annotations, factories and hooks may call loads(type=...) again. */
static PyMutex CompileMutex;
static unsigned long CompileOwner;
static Py_ssize_t CompileDepth;

static void compile_lock(void) {
    unsigned long me = PyThread_get_thread_ident();
    if (__atomic_load_n(&CompileOwner, __ATOMIC_RELAXED) == me) {
        CompileDepth++;
        return;
    }
    PyMutex_Lock(&CompileMutex);
    __atomic_store_n(&CompileOwner, me, __ATOMIC_RELAXED);
    CompileDepth = 1;
}

static void compile_unlock(void) {
    if (--CompileDepth) return;
    __atomic_store_n(&CompileOwner, 0, __ATOMIC_RELAXED);
    PyMutex_Unlock(&CompileMutex);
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
static PyObject *StrMetadata = NULL;
static PyObject *StrDataclassFields = NULL;

/* Filled on first use by ensure_helper(); HelperFields is stored last and marks the set as ready. */
static PyObject *HelperName = NULL;
static PyObject *HelperMissing = NULL;
static PyObject *TypingAny = NULL;
static PyObject *TypingUnion = NULL;
static PyObject *HelperFields = NULL;

/*==============================================================================
 * Schema node type
 *============================================================================*/

static int schema_traverse(PyObject *op, visitproc visit, void *arg) {
    SchemaNode *self = (SchemaNode *)op;
    for (Py_ssize_t i = 0; i < Py_SIZE(self); i++) { Py_VISIT(self->children[i]); }
    Py_VISIT(self->cls);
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
    PyMem_Free(self->fields);
    PyMem_Free(self->table);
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

static SchemaNode *schema_node_new(SchemaKind kind, Py_ssize_t nchildren) {
    SchemaNode *node = PyObject_GC_NewVar(SchemaNode, &SchemaNode_Type, nchildren);
    if (!node) return NULL;
    node->kind = kind;
    node->has_post_init = false;
    node->cls = NULL;
    node->nfields = 0;
    node->fields = NULL;
    node->table_mask = 0;
    node->table = NULL;
    memset(node->children, 0, sizeof(SchemaNode *) * (usize)nchildren);
    PyObject_GC_Track(node);
    return node;
}

static SchemaNode *schema_node_with_child(SchemaKind kind, SchemaNode *child) {
    SchemaNode *node = schema_node_new(kind, 1);
    if (!node) {
        Py_DECREF(child);
        return NULL;
    }
    node->children[0] = child;
    return node;
}

const char *ssrjson_schema_name(SchemaNode *node) {
    switch (node->kind) {
        case SCHEMA_NONE:
            return "None";
        case SCHEMA_BOOL:
            return "bool";
        case SCHEMA_INT:
            return "int";
        case SCHEMA_FLOAT:
            return "float";
        case SCHEMA_STR:
            return "str";
        case SCHEMA_OPTIONAL:
            return ssrjson_schema_name(node->children[0]);
        case SCHEMA_LIST:
            return "list";
        case SCHEMA_TUPLE:
        case SCHEMA_FIXED_TUPLE:
            return "tuple";
        case SCHEMA_DICT:
            return "dict";
        case SCHEMA_DATACLASS:
            return node->cls->tp_name;
        default:
            // untyped values never fail a type check
            return "Any";
    }
}

/*==============================================================================
 * Compiler
 *============================================================================*/

typedef struct CompileCtx {
    /* {cls: node} compiled by this call and not yet published; created with the compile lock taken */
    PyObject *pending;
} CompileCtx;

static SchemaNode *compile_type(CompileCtx *ctx, PyObject *tp);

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
    Py_DECREF(mod);
    int ret = -1;
    if (fields && missing && any && typing_union) {
        compile_lock();
        if (!HelperFields) {
            HelperMissing = missing;
            TypingUnion = typing_union;
            STORE_PTR(TypingAny, any);
            STORE_PTR(HelperFields, fields);
            fields = missing = any = typing_union = NULL;
        }
        compile_unlock();
        ret = 0;
    }
    Py_XDECREF(fields);
    Py_XDECREF(missing);
    Py_XDECREF(any);
    Py_XDECREF(typing_union);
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
    while (cap < (usize)ninput * 2 + 1) cap <<= 1;
    node->table = PyMem_Calloc(cap, sizeof(SchemaFieldSlot));
    if (!node->table) {
        PyErr_NoMemory();
        return -1;
    }
    node->table_mask = cap - 1;
    for (Py_ssize_t i = 0; i < node->nfields; i++) {
        SchemaField *field = &node->fields[i];
        if (!field->init) continue;
        Py_hash_t hash = PyObject_Hash(field->name);
        if (hash == -1) return -1;
        usize j = (usize)hash & node->table_mask;
        while (node->table[j].name) j = (j + 1) & node->table_mask;
        node->table[j].name = field->name;
        node->table[j].hash = hash;
        node->table[j].index = i;
    }
    return 0;
}

static SchemaNode *compile_dataclass(CompileCtx *ctx, PyTypeObject *cls) {
    SchemaNode *node;
    int r;
    if (ctx->pending) {
        r = dict_get_ref(ctx->pending, (PyObject *)cls, (PyObject **)&node);
        if (r < 0) return NULL;
        if (r > 0) return node;
    } else {
        compile_lock();
        // resolve() unlocks once it sees pending, so it must exist even if this fails
        ctx->pending = PyDict_New();
        if (!ctx->pending) {
            compile_unlock();
            return NULL;
        }
    }
    // published while this thread waited for the lock, or by a nested loads()
    r = lookup_published(cls, &node);
    if (r != 0) return r < 0 ? NULL : node;
    if (check_layout(cls) < 0) return NULL;
    node = schema_node_new(SCHEMA_DATACLASS, 0);
    if (!node) return NULL;
    Py_INCREF(cls);
    node->cls = cls;
    // registered before the fields compile, so self and mutual references find it
    if (PyDict_SetItem(ctx->pending, (PyObject *)cls, (PyObject *)node) < 0) goto fail;
    if (ensure_helper() < 0) goto fail;

    PyObject *desc = PyObject_CallOneArg(HelperFields, (PyObject *)cls);
    if (!desc) goto fail;
    if (!PyTuple_Check(desc) || PyTuple_GET_SIZE(desc) != 2 || !PyTuple_Check(PyTuple_GET_ITEM(desc, 0))) {
        Py_DECREF(desc);
        PyErr_SetString(PyExc_SystemError, "invalid dataclass description");
        goto fail;
    }
    PyObject *fields = PyTuple_GET_ITEM(desc, 0);
    Py_ssize_t nfields = PyTuple_GET_SIZE(fields);
    if (nfields) {
        node->fields = PyMem_Calloc((usize)nfields, sizeof(SchemaField));
        if (!node->fields) {
            Py_DECREF(desc);
            PyErr_NoMemory();
            goto fail;
        }
        node->nfields = nfields;
    }
    for (Py_ssize_t i = 0; i < nfields; i++) {
        PyObject *item = PyTuple_GET_ITEM(fields, i);
        if (!PyTuple_Check(item) || PyTuple_GET_SIZE(item) != 5 || !PyUnicode_CheckExact(PyTuple_GET_ITEM(item, 0))) {
            Py_DECREF(desc);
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
        if (init < 0) {
            Py_DECREF(desc);
            goto fail;
        }
        field->init = init;
        PyObject *default_value = PyTuple_GET_ITEM(item, 3);
        PyObject *default_factory = PyTuple_GET_ITEM(item, 4);
        if (default_value != HelperMissing) field->default_value = Py_NewRef(default_value);
        if (default_factory != HelperMissing) field->default_factory = Py_NewRef(default_factory);
        field->node = compile_type(ctx, PyTuple_GET_ITEM(item, 1));
        if (!field->node) {
            Py_DECREF(desc);
            goto fail;
        }
        field->slot_offset = find_slot_offset(cls, field->name);
    }
    int has_post_init = PyObject_IsTrue(PyTuple_GET_ITEM(desc, 1));
    Py_DECREF(desc);
    if (has_post_init < 0) goto fail;
    node->has_post_init = has_post_init;
    if (build_field_table(node) < 0) goto fail;
    return node;
fail:
    Py_DECREF(node);
    return NULL;
}

static SchemaNode *unsupported(PyObject *tp) {
    PyErr_Format(PyExc_TypeError, "unsupported type for ssrjson.loads(): %R", tp);
    return NULL;
}

/* list[...], dict[...] and tuple[...], spelled with builtins or typing; bare typing.List etc. have no __args__. */
static SchemaNode *compile_container(CompileCtx *ctx, PyObject *tp, PyObject *origin) {
    PyObject *args;
    int r = get_optional_attr(tp, StrArgs, &args);
    if (r < 0) return NULL;
    if (r == 0) return compile_type(ctx, origin);
    SchemaNode *node = NULL;
    Py_ssize_t nargs = PyTuple_Check(args) ? PyTuple_GET_SIZE(args) : -1;
    if (origin == (PyObject *)&PyList_Type && nargs == 1) {
        SchemaNode *child = compile_type(ctx, PyTuple_GET_ITEM(args, 0));
        if (child) node = schema_node_with_child(SCHEMA_LIST, child);
    } else if (origin == (PyObject *)&PyDict_Type && nargs == 2) {
        if (PyTuple_GET_ITEM(args, 0) == (PyObject *)&PyUnicode_Type) {
            SchemaNode *child = compile_type(ctx, PyTuple_GET_ITEM(args, 1));
            if (child) node = schema_node_with_child(SCHEMA_DICT, child);
        } else {
            PyErr_Format(PyExc_TypeError, "dict keys must be str for ssrjson.loads(), got %R", tp);
        }
    } else if (origin == (PyObject *)&PyTuple_Type && nargs == 2 && PyTuple_GET_ITEM(args, 1) == Py_Ellipsis) {
        SchemaNode *child = compile_type(ctx, PyTuple_GET_ITEM(args, 0));
        if (child) node = schema_node_with_child(SCHEMA_TUPLE, child);
    } else if (origin == (PyObject *)&PyTuple_Type && nargs >= 0) {
        node = schema_node_new(SCHEMA_FIXED_TUPLE, nargs);
        for (Py_ssize_t i = 0; node && i < nargs; i++) {
            PyObject *arg = PyTuple_GET_ITEM(args, i);
            node->children[i] = arg == Py_Ellipsis ? unsupported(tp) : compile_type(ctx, arg);
            if (!node->children[i]) Py_CLEAR(node);
        }
    } else {
        unsupported(tp);
    }
    Py_DECREF(args);
    return node;
}

/* X | None, also spelled Optional[X] or Union[X, None] */
static SchemaNode *compile_union(CompileCtx *ctx, PyObject *tp) {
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
    SchemaNode *child = compile_type(ctx, other);
    Py_DECREF(args);
    if (!child || child->kind == SCHEMA_ANY) return child;
    return schema_node_with_child(SCHEMA_OPTIONAL, child);
}

/* typing.Any and typing-module aliases: List[...], Optional[...], Annotated[...], ... */
static SchemaNode *compile_typing(CompileCtx *ctx, PyObject *tp) {
    if (ensure_helper() < 0) return NULL;
    if (tp == TypingAny) return (SchemaNode *)Py_NewRef(SchemaAny);
    PyObject *origin, *metadata;
    int r = get_optional_attr(tp, StrOrigin, &origin);
    if (r <= 0) return r < 0 ? NULL : unsupported(tp);
    SchemaNode *node;
    r = get_optional_attr(tp, StrMetadata, &metadata);
    if (r < 0) {
        node = NULL;
    } else if (r > 0) {
        // Annotated[T, ...] keeps T in __origin__
        Py_DECREF(metadata);
        node = compile_type(ctx, origin);
    } else if (origin == TypingUnion) {
        node = compile_union(ctx, tp);
    } else if (origin == (PyObject *)&PyList_Type || origin == (PyObject *)&PyDict_Type ||
               origin == (PyObject *)&PyTuple_Type) {
        node = compile_container(ctx, tp, origin);
    } else {
        node = unsupported(tp);
    }
    Py_DECREF(origin);
    return node;
}

static SchemaNode *compile_type_impl(CompileCtx *ctx, PyObject *tp) {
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
        SchemaNode *node = compile_container(ctx, tp, origin);
        Py_DECREF(origin);
        return node;
    }
    if (Py_IS_TYPE(tp, UnionType)) return compile_union(ctx, tp);
    if (PyType_Check(tp)) {
        SchemaNode *node;
        int r = lookup_published((PyTypeObject *)tp, &node);
        if (r != 0) return r < 0 ? NULL : node;
        PyObject *dataclass_fields;
        r = get_optional_attr(tp, StrDataclassFields, &dataclass_fields);
        if (r < 0) return NULL;
        if (r > 0) {
            Py_DECREF(dataclass_fields);
            return compile_dataclass(ctx, (PyTypeObject *)tp);
        }
    }
    return compile_typing(ctx, tp);
}

static SchemaNode *compile_type(CompileCtx *ctx, PyObject *tp) {
    if (Py_EnterRecursiveCall(" while compiling a type for ssrjson.loads()")) return NULL;
    SchemaNode *node = compile_type_impl(ctx, tp);
    Py_LeaveRecursiveCall();
    return node;
}

/* Attach each new dataclass schema to its class; on failure none of this call's schemas stay attached. */
static int publish(CompileCtx *ctx) {
    PyObject *published = PyList_New(0);
    if (!published) return -1;
    int ret = 0;
    Py_ssize_t pos = 0;
    PyObject *cls, *node;
    while (PyDict_Next(ctx->pending, &pos, &cls, &node)) {
        SchemaNode *existing;
        int r = lookup_published((PyTypeObject *)cls, &existing);
        if (r < 0) goto fail;
        if (r > 0) {
            // published by a nested compilation; its graph is equivalent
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
    PyObject *type, *value, *tb;
    PyErr_Fetch(&type, &value, &tb);
    for (Py_ssize_t i = 0; i < PyList_GET_SIZE(published); i++) {
        if (PyType_Type.tp_setattro(PyList_GET_ITEM(published, i), StrSchemaAttr, NULL) < 0) PyErr_Clear();
    }
    PyErr_Restore(type, value, tb);
    ret = -1;
done:
    Py_DECREF(published);
    return ret;
}

int ssrjson_schema_resolve(PyObject *tp, SchemaNode **out) {
    CompileCtx ctx = {.pending = NULL};
    SchemaNode *node = compile_type(&ctx, tp);
    if (ctx.pending) {
        if (node && publish(&ctx) < 0) Py_CLEAR(node);
        Py_DECREF(ctx.pending);
        compile_unlock();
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
            PyObject **addr = (PyObject **)(ssrjson_cast(char *, obj) + fields[i].slot_offset);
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

#define SCHEMA_INTERN(_var_, _str_)                                    \
    do {                                                               \
        if (!((_var_) = PyUnicode_InternFromString(_str_))) goto fail; \
    } while (0)

#define SCHEMA_SINGLETON(_var_, _kind_)                           \
    do {                                                          \
        if (!((_var_) = schema_node_new((_kind_), 0))) goto fail; \
    } while (0)

#define SCHEMA_CONTAINER(_var_, _kind_, _child_)                                 \
    do {                                                                         \
        Py_INCREF(_child_);                                                      \
        if (!((_var_) = schema_node_with_child((_kind_), (_child_)))) goto fail; \
    } while (0)

int ssrjson_schema_init(PyObject *module) {
    if (SchemaAny) return 0;
    if (PyType_Ready(&SchemaNode_Type) < 0) return -1;
    if (!(HelperName = helper_module_name(module))) goto fail;
    SCHEMA_INTERN(StrSchemaAttr, "__ssrjson_schema__");
    SCHEMA_INTERN(StrPostInit, "__post_init__");
    SCHEMA_INTERN(StrOrigin, "__origin__");
    SCHEMA_INTERN(StrArgs, "__args__");
    SCHEMA_INTERN(StrMetadata, "__metadata__");
    SCHEMA_INTERN(StrDataclassFields, "__dataclass_fields__");
    {
        PyObject *u = PyNumber_Or((PyObject *)&PyLong_Type, Py_None);
        if (!u) goto fail;
        UnionType = (PyTypeObject *)Py_NewRef(Py_TYPE(u));
        Py_DECREF(u);
    }
    SCHEMA_SINGLETON(SchemaSkip, SCHEMA_SKIP);
    SCHEMA_SINGLETON(SchemaNone, SCHEMA_NONE);
    SCHEMA_SINGLETON(SchemaBool, SCHEMA_BOOL);
    SCHEMA_SINGLETON(SchemaInt, SCHEMA_INT);
    SCHEMA_SINGLETON(SchemaFloat, SCHEMA_FLOAT);
    SCHEMA_SINGLETON(SchemaStr, SCHEMA_STR);
    SCHEMA_SINGLETON(SchemaAny, SCHEMA_ANY);
    SCHEMA_CONTAINER(SchemaListOfAny, SCHEMA_LIST, SchemaAny);
    SCHEMA_CONTAINER(SchemaDictOfAny, SCHEMA_DICT, SchemaAny);
    SCHEMA_CONTAINER(SchemaTupleOfAny, SCHEMA_TUPLE, SchemaAny);
    SCHEMA_CONTAINER(SchemaSkipList, SCHEMA_SKIP_LIST, SchemaSkip);
    SCHEMA_CONTAINER(SchemaSkipDict, SCHEMA_SKIP_DICT, SchemaSkip);
    return 0;
fail:
    ssrjson_schema_free();
    return -1;
}

#undef SCHEMA_INTERN
#undef SCHEMA_SINGLETON
#undef SCHEMA_CONTAINER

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
    Py_CLEAR(StrMetadata);
    Py_CLEAR(StrDataclassFields);
    Py_CLEAR(HelperName);
    Py_CLEAR(HelperMissing);
    Py_CLEAR(TypingAny);
    Py_CLEAR(TypingUnion);
    Py_CLEAR(HelperFields);
}
