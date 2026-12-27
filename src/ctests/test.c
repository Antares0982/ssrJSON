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

#define COMPILE_CONTEXT_ENCODE
#define COMPILE_CONTEXT_DECODE
#include "test.h"
#include "simd/detect.h"
#include "simd/memcpy.h"
#include "simd/vec.h"
#include "tools.h"

#if BUILD_MULTI_LIB && SSRJSON_SIMD_X64
#    if SIMD_BITS == 512
#        define GUARDED_SIMD                        \
            do {                                    \
                if (!SupportAvx512) return SKIPPED; \
            } while (0)
#    elif SIMD_BITS == 256
#        define GUARDED_SIMD                      \
            do {                                  \
                if (!SupportAvx2) return SKIPPED; \
            } while (0)
#    else
#        define GUARDED_SIMD                      \
            do {                                  \
                if (!SupportSse4) return SKIPPED; \
            } while (0)
#    endif
#else
#    define GUARDED_SIMD ((void)0)
#endif


#if !SSRJSON_SCALAR
int simd_sym(test_fast_memcpy)(void) {
    GUARDED_SIMD;

    enum { block = SSRJSON_MEMCPY_SIMD_SIZE, max_len = 8 * block + 1 };

    ssr_align(64) u8 src[max_len + 3 * block];
    ssr_align(64) u8 dst[sizeof(src)];
    u8 ref[sizeof(src)];
    for (usize i = 0; i < sizeof(src); i++) src[i] = (u8)(i % 251);

    // Compare the entire buffer, including the guard bytes on both sides.
    for (usize d = block; d < 2 * block; d++) {
        const usize offsets[] = {block, block + 1, 2 * block - 1, d};
        for (usize i = 0; i < count_of(offsets); i++) {
            usize s = offsets[i];
            for (usize n = 0; n <= max_len; n++) {
                memset(ref, 0xff, sizeof(ref));
                memcpy(ref + d, src + s, n);
                memset(dst, 0xff, sizeof(dst));
                fast_memcpy(dst + d, src + s, n);
                CHECK(memcmp(dst, ref, sizeof(dst)) == 0);
                if (s == d) {
                    memset(dst, 0xff, sizeof(dst));
                    fast_memcpy_aligned(dst + d, src + s, n);
                    CHECK(memcmp(dst, ref, sizeof(dst)) == 0);
                }
            }
        }
    }
    return PASSED;
}

int simd_sym(test_cvt_u8_to_u16)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u8 input[16];
    u16 dst[8];
#    elif SSRJSON_SIMD_X64
#        if SIMD_BITS == 512
    GUARDED_SIMD;
    u8 input[32];
    u16 dst[32];
#        elif SIMD_BITS == 256
    GUARDED_SIMD;
    u8 input[16];
    u16 dst[16];
#        else
    u8 input[16];
    u16 dst[8];
#        endif
#    endif
    usize loop_count = 16;
    for (usize _ = 0; _ < loop_count; _++) {
        //
        RANDOM_FILL(input);
        GARBAGE_FILL(dst);
//
#    if SIMD_BITS == 512
        *(vec_u16_512_u *)dst = simd_cur(cvt_u8_to_u16)(*(vec_u8_256_u *)input);
#    elif SIMD_BITS == 256
        *(vec_u16_256_u *)dst = simd_cur(cvt_u8_to_u16)(*(vec_u8_128_u *)input);
#    else
        *(vec_u16_128_u *)dst = simd_cur(cvt_u8_to_u16)(*(vec_u8_128_u *)input);
#    endif
        for (usize i = 0; i < count_of(dst); i++) { CHECK(dst[i] == input[i]); }
    }
    return PASSED;
}

int simd_sym(test_cvt_u8_to_u32)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u8 input[16];
    u32 dst[4];
#    elif SSRJSON_SIMD_X64
#        if SIMD_BITS == 512
    GUARDED_SIMD;
    u8 input[16];
    u32 dst[16];
#        elif SIMD_BITS == 256
    GUARDED_SIMD;
    u8 input[16];
    u32 dst[8];
#        else
    u8 input[16];
    u32 dst[4];
#        endif

#    endif
    usize loop_count = 16;
    for (usize _ = 0; _ < loop_count; _++) {
        //
        RANDOM_FILL(input);
        GARBAGE_FILL(dst);
        //
#    if SIMD_BITS == 512
        *(vec_u32_512_u *)dst = simd_cur(cvt_u8_to_u32)(*(vec_u8_128_u *)input);
#    elif SIMD_BITS == 256
        *(vec_u32_256_u *)dst = simd_cur(cvt_u8_to_u32)(*(vec_u8_128_u *)input);
#    else
        *(vec_u32_128_u *)dst = simd_cur(cvt_u8_to_u32)(*(vec_u8_128_u *)input);
#    endif
        for (usize i = 0; i < count_of(dst); i++) { CHECK(dst[i] == input[i]); }
    }
    return PASSED;
}

int simd_sym(test_cvt_u16_to_u32)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u16 input[8];
    u32 dst[4];
#    elif SSRJSON_SIMD_X64

#        if SIMD_BITS == 512
    GUARDED_SIMD;
    u16 input[16];
    u32 dst[16];
#        elif SIMD_BITS == 256
    GUARDED_SIMD;
    u16 input[8];
    u32 dst[8];
#        else
    u16 input[8];
    u32 dst[4];
#        endif

#    endif

    usize loop_count = 16;
    for (usize _ = 0; _ < loop_count; _++) {
        //
        RANDOM_FILL(input);
        GARBAGE_FILL(dst);
        //
#    if SIMD_BITS == 512
        *(vec_u32_512_u *)dst = simd_cur(cvt_u16_to_u32)(*(vec_u16_256_u *)input);
#    elif SIMD_BITS == 256
        *(vec_u32_256_u *)dst = simd_cur(cvt_u16_to_u32)(*(vec_u16_128_u *)input);
#    else
        *(vec_u32_128_u *)dst = simd_cur(cvt_u16_to_u32)(*(vec_u16_128_u *)input);
#    endif
        for (usize i = 0; i < count_of(dst); i++) { CHECK(dst[i] == input[i]); }
    }
    return PASSED;
}

#    if __SSSE3__
finline int test_ucs2_encode_ssse3_impl(void) {
    u16 input[8];
    u8 output[24];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
    ucs2_encode_3bytes_utf8_ssse3(output, (vec_u8_128_a) * (vec_u8_128_u *)input);
    return check_ucs2_3bytes(input, output, count_of(input));
}
#    endif

int simd_sym(test_ucs2_encode_3bytes_utf8)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u16 input[8];
    u8 output[24];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
    ucs2_encode_3bytes_utf8_neon(output, (vec_u8_128_a) * (vec_u8_128_u *)input);
    return check_ucs2_3bytes(input, output, count_of(input));
#    else
#        if __AVX512F__ && __AVX512CD__ && __AVX512BW__ && __AVX512VL__ && __AVX512DQ__
    GUARDED_SIMD;
    u16 input[32];
    u8 output[96];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
    ucs2_encode_3bytes_utf8_avx512(output, (vec_u16_512_a) * (vec_u16_512_u *)input);
    return check_ucs2_3bytes(input, output, count_of(input));
#        elif __AVX2__
    GUARDED_SIMD;
    {
        u16 input[16];
        u8 output[48];
        for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
        ucs2_encode_3bytes_utf8_avx2(output, (vec_u8_256_a) * (vec_u8_256_u *)input);
        CHECK(check_ucs2_3bytes(input, output, count_of(input)));
    }
    {
        // also check ssse3 encoder
        return test_ucs2_encode_ssse3_impl();
    }
#        elif __SSSE3__
    return test_ucs2_encode_ssse3_impl();
#        else
    return INVALID;
#        endif
#    endif
}

int simd_sym(test_ucs2_encode_2bytes_utf8)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u16 input[8];
    u8 output[16];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs2_encode_2bytes_utf8_neon(output, (vec_u8_128_a) * (vec_u8_128_u *)input);
    return check_ucs2_2bytes(input, output, count_of(input));
#    else
#        if __AVX512F__ && __AVX512CD__ && __AVX512BW__ && __AVX512VL__ && __AVX512DQ__
    GUARDED_SIMD;
    u16 input[32];
    u8 output[64];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs2_encode_2bytes_utf8_avx512(output, (vec_u16_512_a) * (vec_u16_512_u *)input);
    return check_ucs2_2bytes(input, output, count_of(input));
#        elif __AVX2__
    GUARDED_SIMD;
    u16 input[16];
    u8 output[32];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs2_encode_2bytes_utf8_avx2(output, (vec_u8_256_a) * (vec_u8_256_u *)input);
    return check_ucs2_2bytes(input, output, count_of(input));
#        else
    u16 input[8];
    u8 output[16];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs2_encode_2bytes_utf8_sse2(output, (vec_u8_128_a) * (vec_u8_128_u *)input);
    return check_ucs2_2bytes(input, output, count_of(input));
#        endif
#    endif
}

#    if __SSSE3__
finline int test_ucs4_encode_ssse3_impl(void) {
    u32 input[4];
    u8 output[12];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
    ucs4_encode_3bytes_utf8_ssse3(output, (vec_u32_128_a) * (vec_u32_128_u *)input);
    return check_ucs4_3bytes(input, output, count_of(input));
}
#    endif

int simd_sym(test_ucs4_encode_3bytes_utf8)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u32 input[4];
    u8 output[12];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
    ucs4_encode_3bytes_utf8_neon(output, (vec_u32_128_a) * (vec_u32_128_u *)input);
    return check_ucs4_3bytes(input, output, count_of(input));
#    else
#        if __AVX512F__ && __AVX512CD__ && __AVX512BW__ && __AVX512VL__ && __AVX512DQ__
    GUARDED_SIMD;
    u32 input[16];
    u8 output[48];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
    ucs4_encode_3bytes_utf8_avx512(output, (vec_u32_512_a) * (vec_u32_512_u *)input);
    return check_ucs4_3bytes(input, output, count_of(input));
#        elif __AVX2__
    GUARDED_SIMD;
    {
        u32 input[8];
        u8 output[24];
        for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_3bytes_u16(); }
        ucs4_encode_3bytes_utf8_avx2(output, (vec_u8_256_a) * (vec_u8_256_u *)input);
        CHECK(check_ucs4_3bytes(input, output, count_of(input)));
    }
    return test_ucs4_encode_ssse3_impl();
#        elif __SSSE3__
    return test_ucs4_encode_ssse3_impl();
#        else
    return INVALID;
#        endif
#    endif
}

int simd_sym(test_ucs4_encode_2bytes_utf8)(void) {
    GUARDED_SIMD;
#    if (SSRJSON_SIMD_NEON)
    u32 input[4];
    u8 output[8];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs4_encode_2bytes_utf8_neon(output, (vec_u8_128_a) * (vec_u8_128_u *)input);
    return check_ucs4_2bytes(input, output, count_of(input));
#    else
#        if __AVX512F__ && __AVX512CD__ && __AVX512BW__ && __AVX512VL__ && __AVX512DQ__
    GUARDED_SIMD;
    u32 input[16];
    u8 output[32];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs4_encode_2bytes_utf8_avx512(output, (vec_u16_512_a) * (vec_u16_512_u *)input);
    return check_ucs4_2bytes(input, output, count_of(input));
#        elif __AVX2__
    GUARDED_SIMD;
    u32 input[8];
    u8 output[16];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs4_encode_2bytes_utf8_avx2(output, (vec_u8_256_a) * (vec_u8_256_u *)input);
    return check_ucs4_2bytes(input, output, count_of(input));
#        else
    u32 input[4];
    u8 output[8];
    for (usize i = 0; i < count_of(input); ++i) { input[i] = get_random_2bytes_u16(); }
    ucs4_encode_2bytes_utf8_sse2(output, (vec_u8_128_a) * (vec_u8_128_u *)input);
    return check_ucs4_2bytes(input, output, count_of(input));
#        endif
#    endif
}

#endif

int simd_sym(test_long_back_cvt)(void) {
    GUARDED_SIMD;
    for (usize _ = 0; _ < 10; _++) {
#define BUFFER_LEN (1 << 11)
        static const usize buffer_len = BUFFER_LEN;
        ssr_align(64) u8 buffer[BUFFER_LEN];
        ssr_align(64) u8 buffer_reference[BUFFER_LEN];
#undef BUFFER_LEN
        GARBAGE_FILL(buffer);
        usize random_u8_start_index = (rand() % buffer_len) & (~(usize)1);
        usize out_u16_length = (usize)rand() % ((buffer_len - random_u8_start_index) / 2);
        // initialize random content
        fill_random_buffer(buffer + random_u8_start_index, out_u16_length);
        // find target func
        uptr _func = find_extension_symbol(TEST_STRINGIZE(simd_sym(ssrjson_cvt_back_u8_u16)));
        if (!_func) return FAILED;
        typedef void (*TestFuncType)(u16 *, u8 *, ssize);
        TestFuncType func = (TestFuncType)_func;
        // backup memory for reference
        memcpy(buffer_reference, buffer, sizeof(buffer));
        // call target func
        func((u16 *)(buffer + random_u8_start_index), buffer + random_u8_start_index, out_u16_length);
        // check garbage content
        u8 *ref_start = buffer_reference + random_u8_start_index;
        u16 *start = (u16 *)(buffer + random_u8_start_index);
        for (usize i = 0; i < random_u8_start_index; ++i) {
            CHECK(buffer[i] == 0xfa);
            CHECK(buffer_reference[i] == 0xfa);
        }
        for (usize i = (random_u8_start_index / 2) + out_u16_length; i < buffer_len / 2; i++) {
            CHECK(((u16 *)buffer)[i] == 0xfafa);
        }
        for (usize i = random_u8_start_index + out_u16_length; i < buffer_len; ++i) {
            CHECK(buffer_reference[i] == 0xfa);
        }
        // check content
        for (usize i = 0; i < out_u16_length; ++i) { CHECK(ref_start[i] == start[i]); }
    }
    uptr symbol = find_extension_symbol(TEST_STRINGIZE(simd_sym(ssrjson_cvt_back_u16_u32)));
    if (!symbol) return FAILED;
    typedef void (*BackFunc)(u32 *, const u16 *, usize);
    BackFunc convert = (BackFunc)symbol;
    for (usize offset = 0; offset < 8; ++offset) {
        for (usize delta = 0; delta < 8; ++delta) {
            for (usize len = 0; len < 128; ++len) {
                ssr_align(64) u32 buffer[256];
                u16 *src = (u16 *)(buffer + offset);
                u32 *dst = buffer + offset + delta;
                for (usize i = 0; i < len; ++i) src[i] = (u16)(i + 1);
                convert(dst, src, len);
                for (usize i = 0; i < len; ++i) CHECK(dst[i] == i + 1);
            }
        }
    }
    return PASSED;
}

static inline int test_long_cvt_impl(usize from_size, usize to_size) {
    u8 *buffer_from, *buffer_to, *buffer_ref;

    static const usize buffer_len = (1 << 9);

    usize random_start_index = rand() % buffer_len;
    usize length = (usize)rand() % (buffer_len - random_start_index);

#define TEST_LONG_CVT_ALLOC_BUFFER_FROM(_from_type_)                                                                \
    buffer_from = (u8 *)malloc(buffer_len * sizeof(_from_type_));                                                   \
    GARBAGE_FILLPTR_WITH_SIZE(buffer_from, random_start_index * sizeof(_from_type_));                               \
    RANDOM_FILLPTR_WITH_SIZE(buffer_from + random_start_index * sizeof(_from_type_), length * sizeof(_from_type_)); \
    GARBAGE_FILLPTR_WITH_SIZE(buffer_from + (random_start_index + length) * sizeof(_from_type_),                    \
                              (buffer_len - (random_start_index + length)) * sizeof(_from_type_));
    if (from_size == 1) {
        TEST_LONG_CVT_ALLOC_BUFFER_FROM(u8);
    } else if (from_size == 2) {
        TEST_LONG_CVT_ALLOC_BUFFER_FROM(u16);
    } else if (from_size == 4) {
        TEST_LONG_CVT_ALLOC_BUFFER_FROM(u32);
    } else {
        return FAILED;
    }
#undef TEST_LONG_CVT_ALLOC_BUFFER_FROM

#define TEST_LONG_CVT_ALLOC_BUFFER_TO_AND_REF(_to_type_)                  \
    buffer_to = (u8 *)malloc(buffer_len * sizeof(_to_type_));             \
    buffer_ref = (u8 *)malloc(buffer_len * sizeof(_to_type_));            \
    GARBAGE_FILLPTR_WITH_SIZE(buffer_to, buffer_len * sizeof(_to_type_)); \
    GARBAGE_FILLPTR_WITH_SIZE(buffer_ref, buffer_len * sizeof(_to_type_));
    if (to_size == 1) {
        TEST_LONG_CVT_ALLOC_BUFFER_TO_AND_REF(u8);
    } else if (to_size == 2) {
        TEST_LONG_CVT_ALLOC_BUFFER_TO_AND_REF(u16);
    } else if (to_size == 4) {
        TEST_LONG_CVT_ALLOC_BUFFER_TO_AND_REF(u32);
    } else {
        free(buffer_from);
        return FAILED;
    }
#undef TEST_LONG_CVT_ALLOC_BUFFER_TO_AND_REF

    if (from_size == 4 && to_size == 1) {
        u32 *from_ptr = cast(u32 *, buffer_from + random_start_index * sizeof(u32));
        for (usize i = 0; i < length; ++i) { from_ptr[i] = from_ptr[i] & 0xFF; }
    } else if (from_size == 4 && to_size == 2) {
        u32 *from_ptr = cast(u32 *, buffer_from + random_start_index * sizeof(u32));
        for (usize i = 0; i < length; ++i) { from_ptr[i] = from_ptr[i] & 0xFFFF; }
    } else if (from_size == 2 && to_size == 1) {
        u16 *from_ptr = cast(u16 *, buffer_from + random_start_index * sizeof(u16));
        for (usize i = 0; i < length; ++i) { from_ptr[i] = from_ptr[i] & 0xFF; }
    }

#define TEST_LONG_CVT_IMPL(_from_type_, _to_type_)                                                      \
    _func = find_extension_symbol(TEST_STRINGIZE(simd_sym(cat3(ssrjson_cvt, _from_type_, _to_type_)))); \
    if (!_func) {                                                                                       \
        free(buffer_from);                                                                              \
        free(buffer_to);                                                                                \
        free(buffer_ref);                                                                               \
        return FAILED;                                                                                  \
    }                                                                                                   \
    cast(void (*)(_to_type_ *, _from_type_ *, usize), _func)(                                           \
            cast(_to_type_ *, buffer_to + random_start_index * sizeof(_to_type_)),                      \
            cast(_from_type_ *, buffer_from + random_start_index * sizeof(_from_type_)), length);       \
    _to_type_ *ref_target = cast(_to_type_ *, buffer_ref + random_start_index * sizeof(_to_type_));     \
    _from_type_ *from = cast(_from_type_ *, buffer_from + random_start_index * sizeof(_from_type_));    \
    for (usize i = 0; i < length; ++i) { ref_target[i] = cast(_to_type_, from[i]); }                    \
    bool suc = (memcmp(buffer_to, buffer_ref, buffer_len * sizeof(_to_type_)) == 0);                    \
    free(buffer_from);                                                                                  \
    free(buffer_to);                                                                                    \
    free(buffer_ref);                                                                                   \
    return suc ? PASSED : FAILED;

    uptr _func;
    if (from_size == 1 && to_size == 2) {
        TEST_LONG_CVT_IMPL(u8, u16);
    } else if (from_size == 1 && to_size == 4) {
        TEST_LONG_CVT_IMPL(u8, u32);
    } else if (from_size == 2 && to_size == 1) {
        TEST_LONG_CVT_IMPL(u16, u8);
    } else if (from_size == 2 && to_size == 4) {
        TEST_LONG_CVT_IMPL(u16, u32);
    } else if (from_size == 4 && to_size == 1) {
        TEST_LONG_CVT_IMPL(u32, u8);
    } else if (from_size == 4 && to_size == 2) {
        TEST_LONG_CVT_IMPL(u32, u16);
    } else {
        free(buffer_from);
        free(buffer_to);
        free(buffer_ref);
        return FAILED;
    }
#undef TEST_LONG_CVT_IMPL
}

int simd_sym(test_long_cvt)(void) {
    GUARDED_SIMD;
    for (usize _ = 0; _ < 10; _++) {
        static const usize allow_sizes[3] = {1, 2, 4};
        for (usize i = 0; i < count_of(allow_sizes); ++i) {
            for (usize j = 0; j < count_of(allow_sizes); ++j) {
                if (i == j) continue;
                int subtest_ret = test_long_cvt_impl(allow_sizes[i], allow_sizes[j]);
                if (subtest_ret != PASSED) return subtest_ret;
            }
        }
    }
    return PASSED;
}

#if SSRJSON_SIMD_X64
#    include "decode/utf8/simd128.h"
#endif

#if SSRJSON_SIMD_X64
static int walk_eocp_masks(u8 *cont, int pos, u8 *seen, u32 *distinct) {
    if (pos < 13) {
        cont[pos] = 0;
        if (walk_eocp_masks(cont, pos + 1, seen, distinct) != PASSED) return FAILED;
        cont[pos + 1] = 1;
        if (walk_eocp_masks(cont, pos + 2, seen, distinct) != PASSED) return FAILED;
        return PASSED;
    }
    u32 mask = 0;
    for (int i = 0; i < 12; i++) {
        if (!cont[i + 1]) mask |= 1u << i;
    }
    if (!seen[mask]) {
        seen[mask] = 1;
        (*distinct)++;
    }
    CHECK(Utf8ToUcsIndex[mask][0] < count_of(Utf8ToUcsShuffle));
    int bytes = 0;
    for (int cp = 0; cp < 6; cp++) { bytes += cont[bytes + 1] ? 2 : 1; }
    CHECK(Utf8ToUcsIndex[mask][1] == bytes);
    return PASSED;
}
#endif

int simd_sym(test_utf8_shuffle_index_bound)(void) {
    GUARDED_SIMD;
#if !SSRJSON_SIMD_X64
    return SKIPPED;
#else
    GUARDED_SIMD;
    u8 cont[16];
    u8 *seen = (u8 *)calloc(4096, 1);
    if (!seen) return FAILED;
    ZERO_FILL(cont);
    u32 distinct = 0;
    int ret = walk_eocp_masks(cont, 0, seen, &distinct);
    free(seen);
    if (ret != PASSED) return ret;
    /* All 377 masks must remain reachable. */
    CHECK(distinct == 377);
    return PASSED;
#endif
}
