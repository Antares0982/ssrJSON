<div align="center">

# **ssrJSON**

[![PyPI - Version](https://img.shields.io/pypi/v/ssrjson)](https://pypi.org/project/ssrjson/) [![PyPI - Wheel](https://img.shields.io/pypi/wheel/ssrjson)](https://pypi.org/project/ssrjson/) [![Supported Python versions](https://img.shields.io/pypi/pyversions/ssrjson.svg?logo=python&logoColor=FFE873)](https://pypi.org/project/ssrjson) [![codecov](https://codecov.io/gh/Antares0982/ssrJSON/graph/badge.svg?token=A1T0XTPEXO)](https://codecov.io/gh/Antares0982/ssrJSON)

A SIMD boosted high-performance and correct Python JSON parsing library, faster than the fastest.

[中文](https://github.com/Antares0982/ssrJSON/blob/main/README.zh-CN.md)

</div>


## Introduction

ssrJSON is a Python JSON library that leverages modern hardware capabilities to achieve peak performance, implemented primarily in C. It offers a fully compatible interface to Python’s standard `json` module, making it a seamless drop-in replacement, while providing exceptional performance for JSON encoding and decoding.

If you prefer to skip the technical details below, please proceed directly to the [How To Install](#how-to-install) section.

### How Fast is ssrJSON?

TL;DR: ssrJSON is faster than or nearly as fast as [orjson](https://github.com/ijl/orjson) (which [announces](https://github.com/ijl/orjson/blob/3.11.4/README.md#:~:text=It%20benchmarks%20as%20the%20fastest) itself as the fastest Python library for JSON) on most benchmark cases.

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/ratio_distribution.v0.0.17.svg)

Below is an artificial benchmark case to demonstrate the speed of encoding non-ASCII JSON ([simple_object_zh.json](https://github.com/Nambers/ssrJSON-benchmark/blob/9207eb70c972200cec44ea3538773590b59b01ad/src/ssrjson_benchmark/_files/simple_object_zh.json)). Upon seeing the diagram below, you might wonder: why do the performance results from other libraries appear so poor? If you are interested, please refer to the section [UTF-8 Cache of str Objects](#utf-8-cache-of-str-objects).

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/simple_object_zh.json_dumps_to_bytes.v0.0.17.svg)
![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/simple_object_zh.json_load&dump.v0.0.17.svg)

Real-world case ([twitter.json](https://github.com/Nambers/ssrJSON-benchmark/blob/9207eb70c972200cec44ea3538773590b59b01ad/src/ssrjson_benchmark/_files/twitter.json)):

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/twitter.json_dumps_to_bytes.v0.0.17.svg)
![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/twitter.json_load&dump.v0.0.17.svg)

Real-world case II ([github.json](https://github.com/Nambers/ssrJSON-benchmark/blob/9207eb70c972200cec44ea3538773590b59b01ad/src/ssrjson_benchmark/_files/github.json)):

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/github.json_dumps_to_bytes.v0.0.17.svg)
![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/github.json_load&dump.v0.0.17.svg)

Floats ([canada.json](https://github.com/Nambers/ssrJSON-benchmark/blob/9207eb70c972200cec44ea3538773590b59b01ad/src/ssrjson_benchmark/_files/canada.json)):

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/canada.json_dumps_to_bytes.v0.0.17.svg)
![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/canada.json_load&dump.v0.0.17.svg)

Numbers ([mesh.json](https://github.com/Nambers/ssrJSON-benchmark/blob/9207eb70c972200cec44ea3538773590b59b01ad/src/ssrjson_benchmark/_files/mesh.json)):

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/mesh.json_dumps_to_bytes.v0.0.17.svg)
![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/mesh.json_load&dump.v0.0.17.svg)

`ssrjson.dumps()` is about 4x-31x as fast as `json.dumps()` (Python3.14, x86-64, AVX2). `ssrjson.loads()` is about 2x-8x as fast as `json.loads()` for `str` input and is about 2x-8x as fast as `json.loads()` for `bytes` input (Python3.14, x86-64, AVX2). ssrJSON also provides `ssrjson.dumps_to_bytes()`, which encode Python objects directly to UTF-8 encoded `bytes` object using SIMD instructions.

Details of benchmarking can be found in the [ssrjson-benchmark](https://github.com/Nambers/ssrJSON-benchmark) project. If you wish to run the benchmark tests yourself, you can execute the following commands:

```bash
pip install ssrjson-benchmark
python -m ssrjson_benchmark
```

This will generate a PDF report of the results. If you choose to, you may submit this report to the benchmark repository, allowing others to view the performance metrics of ssrJSON on your device.

### Typed decoding vs. msgspec

Across 14 documents, the median speedup of [`ssrjson.loads(data, type=T)`](#decoding-into-dataclasses) over msgspec was **1.40× with a hot cache** and **1.38× with a cold cache**. Both libraries decoded into the same dataclasses and typed containers. The benchmark reused a `msgspec.json.Decoder(type=T)` as the 1× baseline.

![Distribution of typed decoding throughput relative to msgspec across 14 documents, with hot and cold caches](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/typed_loads_summary.v0.0.27.svg)

**Decoding all fields for 1,000 users.** With a hot cache, ssrJSON achieved nearly the same speedup for `str` (1.41×) and `bytes` (1.42×).

![Hot cache, all fields of users.json decoded into a list of User dataclasses](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/users.json_typed_loads_hot.v0.0.27.svg)

**Reading selected fields from a Twitter search response.** With a cold cache, ssrJSON reached 2.33× the throughput of msgspec for `str`. The two were nearly tied for `bytes` (1.01×).

![Cold cache, selected fields of twitter.min.json decoded into a Search dataclass](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/twitter.min.json_typed_loads_cold.v0.0.27.svg)

The [benchmark](https://github.com/Nambers/ssrJSON-benchmark#typed-loads) ran ssrJSON 0.0.27 and msgspec 0.21.1 on CPython 3.14.10, pinned to one Intel Core i7-13700K performance core. To reproduce the charts, run the following with a version of `ssrjson-benchmark` that supports typed loads.

```bash
python -m ssrjson_benchmark full --only typed_loads --runs 3 --locality both --gen-markdown
```

### SIMD Acceleration

ssrJSON is designed for modern hardware and extensively leverages SIMD instruction sets to accelerate encoding and decoding processes. This includes operations such as memory copying, integer type conversions, JSON encoding, and UTF-8 encoding. ssrJSON supports x86-64 and AArch64, Windows x86 (32-bit), Linux i686, and little-endian Linux ARMv7 hard-float. The 32-bit targets use the scalar backend; x86-64 automatically falls back to scalar when SSE4.2 is unavailable. ARMv7 does not require NEON.

On the x86-64 platform, ssrJSON provides a scalar backend and three SIMD libraries optimized for SSE4.2, AVX2, and AVX512, automatically selecting the most appropriate library based on the device’s capabilities. For aarch64 architectures, it utilizes the NEON instruction set. Combined with Clang’s powerful vector extensions and compiler optimizations, ssrJSON can almost fully exploit CPU performance during encoding operations.

### UTF-8 Cache of `str` Objects

> The author has a detailed tech blog about this topic: [Beware of Performance Pitfalls in Third-Party Python JSON Libraries](https://en.chr.fan/2026/01/07/python-json/).

Non-ASCII `str` objects may store a cached representation of their UTF-8 encoding (within the corresponding C structure `PyUnicodeObject`, represented as a `const char *` and a length with type `Py_ssize_t`) to minimize the overhead of subsequent UTF-8 encoding operations. When `PyUnicode_AsUTF8AndSize` (or other similar functions) is invoked, the CPython implementation utilizes it to store the C string along with its length. This mechanism ensures that the caller does not need to manage the lifetime of the returned C string. The `str.encode("utf-8")` operation does not write to the cache; however, if the cache is already present, it utilizes the cached data to create the `bytes` object.

Some third-party Python JSON libraries typically use certain CPython APIs to indirectly write UTF-8 results to the cache when performing `dumps` on non-ASCII `str` objects whose cache has not yet been populated. This makes benchmarks look better than real-world performance: the same object is repeatedly dumped during measurement, allowing the populated cache to be reused. In reality, UTF-8 encoding is CPU-intensive and is often the main performance bottleneck; writing the cache also increases memory usage.

`ssrjson.dumps_to_bytes` addresses this by leveraging SIMD instruction sets for UTF-8 encoding, achieving significantly better performance than conventional encoding algorithms implemented in CPython. Furthermore, ssrJSON lets users control whether to write this cache. Enabling it may make subsequent `dumps_to_bytes` calls on the same `str` object faster after the first call; the tradeoff is higher memory usage, as each visited non-ASCII `str` occupies additional memory corresponding to the length of its UTF-8 representation until the object is deallocated. Users should evaluate whether their projects repeatedly encode the same `str` objects before deciding whether to enable the cache.

Also, the [ssrjson-benchmark](https://github.com/Nambers/ssrJSON-benchmark) project takes this aspect into account by differentiating test scenarios based on the presence or absence of this cache. The results demonstrate that ssrJSON **maintains a substantial performance advantage over other third-party Python JSON libraries regardless of whether the cache exists**.

Writing the cache is enabled globally by default. You can control this behavior globally with `ssrjson.write_utf8_cache`, or specify it per call to `ssrjson.dumps_to_bytes` with the `is_write_cache` argument.

> `ssrjson.dumps` produces a `str` object and is unrelated to this section.

### xjb64

ssrJSON employs xjb64 as float-to-string algorithm. Tests and comparisons reveals that the [xjb64](https://github.com/xjb714/xjb) algorithm significantly outperforms other algorithms in terms of performance and is more compatible. ssrJSON project adopts a slightly modified version to fit the standard behavior of Python's json module.

Random double on Apple M1:

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/xjb_random_double_m1.svg)

Random double on AMD R7-7840H:

![](https://raw.githubusercontent.com/Antares0982/ssrJSON/main/pics/xjb_random_double_7840h.svg)

### JSON Module compatibility

The design goal of ssrJSON is to provide a straightforward and highly compatible approach to replace the inherently slower Python standard JSON encoding and decoding implementation with a significantly more efficient and high-performance alternative. If your module exclusively utilizes `dumps` and `loads`, you can replace the current JSON implementation by importing ssrJSON as `import ssrjson as json`. To facilitate this, ssrJSON maintains compatibility with the argument formats of `json.dumps` and `json.loads`; however, it does not guarantee identical results to the standard JSON module, as many features are either intentionally omitted or not yet supported. For further information, please refer to the [Behavior](#behavior) section.

### Other Implementation Details

#### Overview of Encoding

The encoding performance of JSON libraries is not significantly limited by CPython, resulting in a very high potential maximum. As mentioned above, during string encoding, ssrJSON extensively utilizes SIMD instructions to accelerate copying and conversion operations. The implementation of `dumps_to_bytes` also tackles challenges related to UTF-8 encoding. ssrJSON includes a comprehensive UTF-8 encoding algorithm optimized for all supported SIMD features as well as Python’s internal string representation format (PyCompactUnicodeObject).  When encoding integers, ssrJSON adapts the integer encoding approach from [yyjson](https://github.com/ibireme/yyjson), a highly optimized C-language JSON parsing library.

#### Overview of Decoding

The main performance bottleneck in JSON decoding is the speed of creating Python objects. To address this, ssrJSON adopts the short-key caching mechanism from orjson, which greatly reduces the overhead of creating Python string objects. For string handling, when the input is of `str` type, ssrJSON applies SIMD optimizations similar to those used in encoding, speeding up the decoding process. For `bytes` inputs, string decoding is vectorized as well: a block of source bytes is validated and transcoded to the destination's UCS width with SIMD, and the destination widens in place (ASCII → UCS1 → UCS2 → UCS4) as wider code points appear. This part adapts simdutf's UTF-8 transcoding shapes and Lemire's block validation; blocks whose sequence lengths are too mixed for a vector shape fall back to yyjson's per-sequence decoding. Beyond string handling, ssrJSON extensively leverages yyjson’s codebase, including its numeric decoding algorithms and core decoding logic.

## Limitations

Please note that ssrJSON is currently in its beta development stage, and some common features have yet to be implemented. We welcome your contributions to help build a highly performant Python JSON library.

To maintain stability, ssrJSON strives to minimize the addition of rarely used features for two reasons:

* ssrJSON aims to serve as a high-performance foundational library rather than one overloaded with elaborate features.
* Although C provides significant performance advantages, it also introduces considerable risks to stability. Software engineering experience shows that limiting rarely used features helps reduce critical vulnerabilities.

## How To Install

### Install from PyPI

Pre-built wheels are available on PyPI, you can install it using pip.

```
pip install ssrjson
```

Note: x86-64 wheels include scalar fallback in the same package. Linux 32-bit wheels target glibc 2.34+ (i686) and glibc 2.35+ (ARMv7 hard-float). The i686 wheels require SSE2 (Pentium 4 or newer); the scalar backend may still use instructions from the compiler's baseline target. Windows support follows the selected CPython version. ssrJSON does not work with Python implementations other than CPython. CPython 3.11 through 3.15 have release wheels. CPython 3.16 prereleases are supported from source, including free-threaded builds.

### Build From Source

Since ssrJSON utilizes Clang's vector extensions, it requires compilation with Clang and cannot be compiled in GCC or pure MSVC environments. On Windows, `clang-cl` can be used for this purpose. Build can be easily done by the following commands (make sure CMake >= 3.30, Clang and Python with development headers and libraries are already installed)

```bash
# On Linux:
# export CC=clang
# export CXX=clang++
mkdir build
cmake -S . -B build  # On Windows, configure with `cmake -T ClangCL`
cmake --build build
```

On Windows, use `cmake -S . -B build -T ClangCL -A x64` with 64-bit Python,
or `cmake -S . -B build -T ClangCL -A Win32` with 32-bit Python.
`pip install .` selects the platform automatically.

Or you like the `pip` way:

```
pip install .
```

## Usage

### Basic

```python
>>> import ssrjson
>>> ssrjson.dumps({"key": "value"})
'{"key":"value"}'
>>> ssrjson.loads('{"key":"value"}')
{'key': 'value'}
>>> ssrjson.dumps_to_bytes({"key": "value"})
b'{"key":"value"}'
>>> ssrjson.loads(b'{"key":"value"}')
{'key': 'value'}
```

### NumPy Support

ssrJSON can directly serialize NumPy scalar types and `ndarray` objects without converting them to Python types first. To avoid introducing NumPy as a hard dependency, you must explicitly enable this by calling `setup_numpy_types` once:

```python
>>> import numpy as np
>>> import ssrjson
>>> ssrjson.setup_numpy_types(np)
```

After setup, NumPy scalars and arrays are recognized in `dumps` and `dumps_to_bytes`:

```python
>>> ssrjson.dumps(np.int64(42))
'42'
>>> ssrjson.dumps(np.array([1, 2, 3]))
'[1,2,3]'
>>> ssrjson.dumps({"data": np.array([[1, 2], [3, 4]]), "score": np.float32(0.95)})
'{"data":[[1,2],[3,4]],"score":0.95}'
>>> ssrjson.dumps_to_bytes(np.arange(5))
b'[0,1,2,3,4]'
```

Supported NumPy types:

| Category | Types |
|---|---|
| Integers | `int8`, `int16`, `int32`, `int64`, `uint8`, `uint16`, `uint32`, `uint64` |
| Floats | `float16`, `float32`, `float64` |
| Boolean | `bool_` |
| Array | `ndarray` (C-contiguous, any supported element dtype, up to 32 dimensions) |

`np.float64` is a subclass of Python `float` and is always handled by the standard float path, regardless of whether `setup_numpy_types` has been called.

NumPy 1.21.2 or later is required. Subclasses of `ndarray` are encoded from their array data; an overridden `__array_struct__` is not called. Structured dtypes (dtypes with fields) are not supported.

When encoding an ndarray, ssrJSON reads element data directly from the array's memory buffer. Combined with the xjb64/xjb32 floating-point encoding algorithms and yyjson-derived integer encoding algorithms, this gives ssrJSON a significant performance advantage.

Simple benchmark shows ssrJSON outperforms orjson in encoding numpy arrays:

```
$ python dev_tools/numpy_benchmark.py --scale 10
numpy 2.4.2  |  scale=10  number=20  repeat=7  warmup=2
Python 3.14.3

[dumps_to_bytes: ssrjson vs orjson — numpy ndarray]

  int32_1d[1000000]  shape=1000000  dtype=int32  3906.2 KiB raw
    ssrjson  : median 1.83 ms  best 1.78 ms  out=4391695B  2.24 GiB/s
    orjson   : median 4.96 ms  best 4.88 ms  out=4391695B  843.99 MiB/s
    ssrjson is 2.72x faster than orjson (median); best 2.74x

  int64_1d[1000000]  shape=1000000  dtype=int64  7812.5 KiB raw
    ssrjson  : median 4.30 ms  best 4.13 ms  out=10982023B  2.38 GiB/s
    orjson   : median 8.79 ms  best 8.66 ms  out=10982023B  1.16 GiB/s
    ssrjson is 2.05x faster than orjson (median); best 2.10x

  float32_1d[1000000]  shape=1000000  dtype=float32  3906.2 KiB raw
    ssrjson  : median 9.15 ms  best 9.04 ms  out=10627011B  1.08 GiB/s
    orjson   : median 17.25 ms  best 17.18 ms  out=10627112B  587.55 MiB/s
    ssrjson is 1.88x faster than orjson (median); best 1.90x

  float64_1d[1000000]  shape=1000000  dtype=float64  7812.5 KiB raw
    ssrjson  : median 13.27 ms  best 12.94 ms  out=19269164B  1.35 GiB/s
    orjson   : median 19.12 ms  best 18.99 ms  out=19269255B  961.00 MiB/s
    ssrjson is 1.44x faster than orjson (median); best 1.47x

  float64_2d[1000x1000]  shape=1000x1000  dtype=float64  7812.5 KiB raw
    ssrjson  : median 13.50 ms  best 13.14 ms  out=19272764B  1.33 GiB/s
    orjson   : median 19.09 ms  best 19.04 ms  out=19272837B  962.88 MiB/s
    ssrjson is 1.41x faster than orjson (median); best 1.45x

  float64_3d[100x100x100]  shape=100x100x100  dtype=float64  7812.5 KiB raw
    ssrjson  : median 13.46 ms  best 13.13 ms  out=19291108B  1.33 GiB/s
    orjson   : median 19.48 ms  best 19.42 ms  out=19291190B  944.22 MiB/s
    ssrjson is 1.45x faster than orjson (median); best 1.48x

  int32_2d[1000x1000]  shape=1000x1000  dtype=int32  3906.2 KiB raw
    ssrjson  : median 1.17 ms  best 1.17 ms  out=5391602B  4.31 GiB/s
    orjson   : median 5.04 ms  best 5.00 ms  out=5391602B  1020.42 MiB/s
    ssrjson is 4.32x faster than orjson (median); best 4.29x

  bool_1d[1000000]  shape=1000000  dtype=bool  976.6 KiB raw
    ssrjson  : median 323.7 µs  best 323.1 µs  out=5500290B  15.83 GiB/s
    orjson   : median 3.24 ms  best 3.21 ms  out=5500290B  1.58 GiB/s
    ssrjson is 10.02x faster than orjson (median); best 9.92x
```

### Indent

ssrJSON only supports encoding with indent = 2, 4 or no indent (don't pass indent, or pass indent=None). When indent is used, a space is inserted between each key and value.

```python
>>> import ssrjson
>>> ssrjson.dumps({"a": "b", "c": {"d": True}, "e": [1, 2]})
'{"a":"b","c":{"d":true},"e":[1,2]}'
>>> print(ssrjson.dumps({"a": "b", "c": {"d": True}, "e": [1, 2]}, indent=2))
{
  "a": "b",
  "c": {
    "d": true
  },
  "e": [
    1,
    2
  ]
}
>>> print(ssrjson.dumps({"a": "b", "c": {"d": True}, "e": [1, 2]}, indent=4))
{
    "a": "b",
    "c": {
        "d": true
    },
    "e": [
        1,
        2
    ]
}
>>> ssrjson.dumps({"a": "b", "c": {"d": True}, "e": [1, 2]}, indent=3)
Traceback (most recent call last):
  File "<python-input>", line 1, in <module>
    ssrjson.dumps({"a": "b", "c": {"d": True}, "e": [1, 2]}, indent=3)
    ~~~~~~~~~~~~~^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
ValueError: integer indent must be 2 or 4
```

### Decoding into Dataclasses

Pass `type=` to `loads` to decode straight into standard-library dataclasses and typed containers in a single pass, without building intermediate dicts and lists. The input can be `str`, `bytes` or `bytearray`.

```python
>>> from dataclasses import dataclass
>>> import ssrjson
>>> @dataclass
... class User:
...     name: str
...     groups: list[str]
...     email: str | None = None
...
>>> ssrjson.loads(b'[{"name":"alice","groups":["admin"]}]', type=list[User])
[User(name='alice', groups=['admin'], email=None)]
>>> ssrjson.loads("[1,2]", type=tuple[int, ...])
(1, 2)
>>> ssrjson.loads('[{"name":"bob","groups":["x",1]}]', type=list[User])
Traceback (most recent call last):
  ...
ssrjson.JSONDecodeError: expected str, got int at $[0].groups[1], at position 29
```

Supported types, at the root and in fields: `Any`, `None`, `bool`, `int`, `float`, `str`, dataclasses, `list[T]`, `dict[str, T]`, fixed-length `tuple[A, B, ...]`, `tuple[T, ...]` and `T | None`. The `typing` spellings (`List[T]`, `Optional[T]`, ...) work too, and bare `list`, `dict` and `tuple` take any items. Omitting `type`, or passing `Any`, gives the same result as plain `loads`.

* A missing field takes its default or default factory; otherwise decoding fails. `email: str | None` accepts an explicit `null` but must be present, while `email: str | None = None` may be omitted.
* Unknown fields are skipped, but their whole value must still be valid JSON. A repeated field is checked against its annotation every time, and the last value wins.
* Inheritance, `slots=True` and `frozen=True` are supported. `ClassVar` and `init=False` fields ignore input of the same name; an `init=False` field gets its default or factory, or can be set in `__post_init__`.
* Instances are created without calling a custom `__new__`, `__init__` or `__setattr__`. When an object closes, defaults and factories fill in missing fields, then `__post_init__` runs; their exceptions propagate, and their side effects stay even if later input is invalid.
* Unsupported annotations, unions other than `T | None`, `InitVar` fields and base classes with an incompatible native layout raise `TypeError`. Invalid JSON and values of the wrong type raise `JSONDecodeError`.

The first decode into a dataclass resolves its annotations with `typing.get_type_hints` and caches the result on the class as `__ssrjson_schema__`, so finish defining the fields before decoding. Model classes are trusted: resolving annotations and setting fields through descriptors can run their Python code.

### Other Arguments Supported by Python's json

`loads` no longer accepts `object_hook` or `array_hook`, and raises `TypeError` even when they are `None`. Build objects with `type=SomeDataclass` instead of `object_hook`, and get tuples with `type=tuple[T, ...]` instead of `array_hook`.

Arguments like `ensure_ascii`, `parse_float` provided by `json` module can be recognized but *ignored by design*. To treat passing these arguments as an error, call `ssrjson.strict_argparse(True)` once and it will take effect globally.

### Inspect Features

Call `get_current_features` to get ssrJSON's current build configuration and settings.

```python
>>> ssrjson.get_current_features()
{'multi_lib': True, 'write_utf8_cache': True, 'strict_arg_parse': False, 'free_threading': False, 'lockfree': False, 'simd': 'AVX2'}
```

## Behavior

Generally, `ssrjson.dumps` behaves like `json.dumps` with `ensure_ascii=False`, and `ssrjson.loads` behaves like `json.loads`. Below we explain some behavior details of ssrJSON, which might differ from the standard `json` module or other third-party JSON libraries.

### Strings

Code points within the range `[0xd800, 0xdfff]` cannot be represented in UTF-8 encoding, and the standard JSON specification typically prohibits the presence of such characters. However, since Python's `str` type is not stored as UTF-8, `ssrjson.dumps` allows these characters to remain compatible with the Python `json` module, while other third-party Python JSON libraries may reject them. In contrast, `ssrjson.dumps_to_bytes` produces UTF-8 output and treats these characters in the input as invalid.

```python
>>> s = chr(0xd800)
>>> (json.dumps(s, ensure_ascii=False) == '"' + s + '"', json.dumps(s, ensure_ascii=False))
(True, '"\ud800"')
>>> (ssrjson.dumps(s) == '"' + s + '"', ssrjson.dumps(s))
(True, '"\ud800"')
>>> ssrjson.dumps_to_bytes(s)
Traceback (most recent call last):
  File "<python-input>", line 1, in <module>
    ssrjson.dumps_to_bytes(s)
    ~~~~~~~~~~~~~~~~~~~~~~^^^
ssrjson.JSONEncodeError: Cannot encode unicode character in range [0xd800, 0xdfff] to UTF-8
>>> json.loads(json.dumps(s, ensure_ascii=False)) == s
True
>>> ssrjson.loads(ssrjson.dumps(s)) == s
True
```

### Integers

`ssrjson.dumps` can only handle integers that can be expressed by either `uint64_t` or `int64_t` in C.

```python
>>> ssrjson.dumps(-(1<<63)-1)
Traceback (most recent call last):
  File "<python-input>", line 1, in <module>
    ssrjson.dumps(-(1<<63)-1)
    ~~~~~~~~~~~~~^^^^^^^^^^^^
ssrjson.JSONEncodeError: convert value to long long failed
>>> ssrjson.dumps(-(1<<63))
'-9223372036854775808'
>>> ssrjson.dumps((1<<64)-1)
'18446744073709551615'
>>> ssrjson.dumps(1<<64)
Traceback (most recent call last):
  File "<python-input>", line 1, in <module>
    ssrjson.dumps(1<<64)
    ~~~~~~~~~~~~~^^^^^^^
ssrjson.JSONEncodeError: convert value to unsigned long long failed
```

`ssrjson.loads` parses integers outside the ranges of `int64_t` and `uint64_t` as `float` objects.

```python
>>> ssrjson.loads('-9223372036854775809')  # -(1<<63)-1
-9.223372036854776e+18
>>> ssrjson.loads('-9223372036854775808')  # -(1<<63)
-9223372036854775808
>>> ssrjson.loads('18446744073709551615')  # (1<<64)-1
18446744073709551615
>>> ssrjson.loads('18446744073709551616')  # 1<<64
1.8446744073709552e+19
```

### Floats

For floating-point encoding, ssrJSON employs the [xjb64](https://github.com/xjb714/xjb) algorithm. xjb64 is a highly efficient algorithm for converting floating-point to strings.

Encoding and decoding `math.inf` are supported. `ssrjson.dumps` outputs the same result as `json.dumps`. The input of `ssrjson.loads` should be `"infinity"` with lower or upper cases (for each character), and cannot be `"inf"`.

```python
>>> json.dumps(math.inf)
'Infinity'
>>> ssrjson.dumps(math.inf)
'Infinity'
>>> json.dumps(-math.inf)
'-Infinity'
>>> ssrjson.dumps(-math.inf)
'-Infinity'
>>> ssrjson.loads("[infinity, Infinity, InFiNiTy, INFINITY]")  # allowed but not recommended to write `InFiNiTy` in JSON
[inf, inf, inf, inf]
```

The case of `math.nan` is similar, but NaN has no sign: both positive and negative NaN are encoded as `NaN`.

```python
>>> json.dumps(math.nan)
'NaN'
>>> ssrjson.dumps(math.nan)
'NaN'
>>> json.dumps(-math.nan)
'NaN'
>>> ssrjson.dumps(-math.nan)
'NaN'
>>> ssrjson.loads("[nan, Nan, NaN, NAN]")  # allowed but not recommended to write `Nan` in JSON
[nan, nan, nan, nan]
```

### Free Threading

ssrJSON experimentally supports free-threading (Python >= 3.14). You can find stable wheel releases on PyPI. When building from source, enable this feature by specifying `-DBUILD_FREE_THREADING=ON`. In that build, during encoding ssrJSON acquires locks on dict and list objects from outer to inner; if another thread attempts to lock those objects in a different order, a deadlock may occur — this is expected behavior. If you encounter unexpected crashes, please file an issue. Decoding is lock-free, except that the first decode into a dataclass compiles its schema under a process-wide lock.

If you require a lock-free encoding variant, build from source with `-DFREE_THREADING_LOCKFREE=ON`. Compared with the lock-based version, the lock-free version achieves approximately a 13% improvement in single-threaded encoding performance. In that configuration, multi-threaded modifications of the same dict/list can cause the program to crash; users are responsible for ensuring there are no race conditions. Lock-free builds are not distributed on PyPI.

## License

This project is licensed under the MIT License. Licenses of other repositories are under [licenses](licenses) directory.

## Acknowledgments

We would like to express our gratitude to the outstanding libraries and their authors:

- [CPython](https://github.com/python/cpython)
- [yyjson](https://github.com/ibireme/yyjson): ssrJSON draws extensively from yyjson’s highly optimized implementations, including the core decoding logic, the decoding of bytes objects, the integer encoding and number decoding routines.
- [orjson](https://github.com/ijl/orjson): ssrJSON references parts of orjson’s SIMD-based ASCII string encoding and decoding algorithms, as well as its short-key caching mechanism. Additionally, ssrJSON used orjson's pytest code as its initial test code.
- [xjb64](https://github.com/xjb714/xjb): ssrJSON employs the xjb32/64 algorithms for high-performance floating-point encoding.
- [xxHash](https://github.com/Cyan4973/xxHash): ssrJSON leverages xxHash to efficiently compute hash values for key caching.
- [klib](https://github.com/attractivechaos/klib): ssrJSON uses khash to implement circular detection in free-threading build.
- [simdutf](https://github.com/simdutf/simdutf): the vectorized UTF-8 decoder used for `bytes` input adapts simdutf's UTF-8 to UTF-16 transcoding shapes and its lookup tables, together with Lemire's `utf8_lookup4` block validation algorithm.
