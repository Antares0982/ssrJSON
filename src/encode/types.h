#ifndef SSRJSON_ENCODE_TYPES_H
#define SSRJSON_ENCODE_TYPES_H
#include "ssrjson.h"

/*==============================================================================
 * Enums
 *============================================================================*/
typedef enum enc_ctn_type {
    ENC_CTN_DICT = 0,
    ENC_CTN_LIST = 1,
    ENC_CTN_TUPLE = 2,
} enc_ctn_type_t;

typedef enum enc_py_type {
    ENC_TYPE_UNICODE,
    ENC_TYPE_LONG,
    ENC_TYPE_BOOL,
    ENC_TYPE_NONE,
    ENC_TYPE_FLOAT,
    ENC_TYPE_LIST,
    ENC_TYPE_DICT,
    ENC_TYPE_TUPLE,
    ENC_TYPE_UNICODE_NONCOMPACT,
    ENC_TYPE_NP_ARRAY,
    ENC_TYPE_NP_F32,
    ENC_TYPE_NP_I64,
    ENC_TYPE_NP_I32,
    ENC_TYPE_NP_U64,
    ENC_TYPE_NP_U32,
    ENC_TYPE_NP_BOOL,
    ENC_TYPE_NP_F16,
    ENC_TYPE_NP_I16,
    ENC_TYPE_NP_I8,
    ENC_TYPE_NP_U16,
    ENC_TYPE_NP_U8,
    ENC_TYPE_UNKNOWN,
} enc_py_type_t;

typedef enum enc_jump_flag {
    ENC_JUMP_DEFAULT,
    ENC_JUMP_ARR_VAL,
    ENC_JUMP_DICT_PAIR,
    ENC_JUMP_TUPLE_VAL,
    ENC_JUMP_ELEV1_ARR,
    ENC_JUMP_ELEV1_OBJ,
    ENC_JUMP_ELEV1_KEY,
    ENC_JUMP_ELEV2_ARR,
    ENC_JUMP_ELEV2_OBJ,
    ENC_JUMP_ELEV2_KEY,
    ENC_JUMP_ELEV4_ARR,
    ENC_JUMP_ELEV4_OBJ,
    ENC_JUMP_ELEV4_KEY,
    ENC_JUMP_FAIL,
} enc_jump_flag_t;

typedef enum enc_call_flag {
    ENC_CALL_OBJ_VAL,
    ENC_CALL_ARR_VAL,
    ENC_CALL_KEY,
} enc_call_flag_t;

/*==============================================================================
 * Typedefs
 *============================================================================*/

typedef struct enc_ctn {
    PyObject *ctn;
    usize index_and_type;
} enc_ctn_t;

typedef struct enc_ucs_info {
    ssize ascii_size;
    ssize u8_size;
    ssize u16_size;
    ssize u32_size;
    int cur_ucs_type;
} enc_ucs_info_t;

typedef struct enc_buf {
    void *head;
    void *end;
} enc_buf_t;

typedef void *enc_writer_t;

#endif // SSRJSON_ENCODE_TYPES_H
