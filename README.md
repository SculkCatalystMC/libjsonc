# Header-Only JSONC Library for Modern C++

<p align="center">
	<a href="./README.md"><img alt="English" src="https://img.shields.io/badge/Language-English-1f6feb"></a>
	<a href="./README.zh.md"><img alt="Simplified Chinese" src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-0f766e"></a>
</p>

libjsonc is a C++23 JSON with Comments library.
The C++ API is header-only, while the repository also provides optional compiled static or shared libraries for the C API.
The repository uses CMake build system.

The library primarily targets configuration files and applications that read, edit, and save JSONC, balancing extensibility, ease of use, and performance. In addition to standard JSON, the JSONC variants can preserve and edit comments. Large integers and some high-precision floating-point values can be preserved as text, but this is not an arbitrary-precision arithmetic library. The header-only C++ API supports exceptions, `std::expected`, or no-exception parsing, and offers built-in and optional TSL ordered-object backends. A compiled C API is also available for C and mixed-language projects.

Alongside its features and ease of use, the library offers competitive performance and is a high-performance choice for specific workloads. See the benchmarks below for results and performance analysis.

In the pure JSON benchmark, parsing an ordered object with 512 entries and 8-byte keys took 101.94 µs with the built-in backend and 110.34 µs with TSL. The corresponding `nlohmann::ordered_json` measurements were 339.76 µs and 332.20 µs, yielding relative throughput of 333.3% and 301.1%, respectively.

## ✨ Features

- Header-only C++ API.
- JSON and JSONC document support.
- Ordered and unordered object models.
- Optional comment preservation for JSONC documents.
- Text preservation for large integers and some high-precision floating-point values.
- Optional compiled C API for embedding in C or mixed-language projects.
- Configurable error model: exceptions, std::expected, or no-exception parsing.
- CMake build support.
- Optional static and shared library outputs for the C API.
- Built-in insertion-ordered objects by default, with optional `tsl::ordered_map` support.

## 🧩 Project Model

The repository contains two layers:

- Header-only C++ library in `include/jsonc`.
- Optional compiled C API bridge in `src/jsonc.cpp` with headers in `include/sculk/cjsonc`.

If you only use the C++ API, you do not need to build the project.
Build output is only required when you want the exported C API library.

## 🧠 Type Aliases

The main C++ entry points are defined in `include/sculk/jsonc/jsonc.hpp`:

- `ordered_hash_json` / `ordered_hash_jsonc`: insertion-ordered objects with a hash index.
- `sorted_flat_json` / `sorted_flat_jsonc`: key-sorted objects with contiguous storage.
- `sorted_node_json` / `sorted_node_jsonc`: key-sorted objects with node storage.

These types are in `sculk::jsonc`. `json` and `jsonc` alias the flat types;
`ordered_json` and `ordered_jsonc` alias the ordered hash types. JSON types do
not store comments; JSONC types do. The C API continues to use insertion-ordered JSONC.

Use the JSONC variants when you need to preserve or edit comments.
Empty comment lines are discarded at the edges and preserved between content lines.
When adding comments incrementally, trailing empty lines remain in the comment list
so later additions can make them interior; serialization omits trailing empty lines.
Line breaks inside comment entries are split into comment lines during serialization.
`*/` is preserved in line comments. By default, block comment output removes
`*/` repeatedly, including any newly formed terminators; this is lossy but does
not change the stored comments. Set the last `dump` or `try_dump` argument,
`sanitize_block_comments`, to `false` to report a serialization error instead
(`try_dump` returns an empty result). NUL and `0xFF` still cause serialization
errors. Ignored comments are not checked.
The C API's `jsonc_variant_dump`, `jsonc_object_dump`, and `jsonc_array_dump`
require the final `sanitize_block_comments` argument: pass `true` to sanitize
or `false` to report an error.
When parsing a block comment, one ASCII space immediately before `*/` is
treated as a formatting separator; additional trailing spaces are retained.
Line-comment trailing whitespace is unaffected.

With `float_keep_precision=true`, floating-point input, including scientific
notation, is stored as text if conversion to `long double` and formatting back
would change its decimal value. Equivalent spellings such as `1e0` and `1`
do not require textual storage. Conversion failures also retain the input text,
regardless of the option. The comparison conservatively retains text if its
adjusted decimal exponent cannot be represented in 64 bits. `parse` and
`parse_full` enable this option by default; `from_any_float` and
`from_any_number` default to false. C API parsing also enables it. This preserves decimal round-trip values,
not exact binary floating-point representation or arbitrary-precision arithmetic.

## Merging values

`value.merge_patch(patch)` applies [RFC 7396](https://www.rfc-editor.org/rfc/rfc7396):
an object patch recursively updates members, removes members whose patch value is
`null`, and treats a non-object target as an empty object. Any non-object patch,
including an array or `null`, replaces the target.

`value.deep_merge(other, merge_list)` instead recursively overlays objects and
keeps `null` as a value. Arrays are replaced by default; with `merge_list=true`,
new elements are appended only if not already present (using JSON value equality).
Both methods mutate the destination and copy the source first, so overlapping
source and destination are supported. Allocation failure can leave a partially
merged destination.

For JSONC, recursively merged objects retain destination value and key comments;
source object/key comments are not merged. Deleted keys lose their comments, and
replaced values receive source value comments. Use `merge_comments` separately
when comment transfer is desired. C callers use `jsonc_variant_merge_patch` and
`jsonc_variant_deep_merge`, which return `false` and set the last error on failure.

## 🛡️ Error Handling

The library supports three error-handling styles:

- Exception-based behavior by default; automatically enables `JSONC_NO_EXCEPTION` when compiler exceptions are disabled on GCC, Clang, or MSVC.
- `JSONC_USE_EXPECTED`: returns `std::expected`-based results.
- `JSONC_NO_EXCEPTION` alone: `parse` returns `std::optional`; `dump` returns a string and reported serialization errors abort, while `try_dump` returns `std::optional<std::string>`.

`JSONC_USE_EXPECTED` is always explicit and also enables `JSONC_NO_EXCEPTION`.
Explicitly defining `JSONC_NO_EXCEPTION` always takes effect. Unknown compilers
do not switch modes automatically; define `JSONC_NO_EXCEPTION` manually when
exceptions are disabled. Automatic switching changes some API return types and
error behavior. All translation units using the library must use consistent
error-handling configuration and compiler exception settings to avoid ODR violations.

Exception messages (`what()`) and detailed expected errors (`error().message()`)
include the reason for failure. Use `error().code()` to obtain the error category.
The message reference remains valid while the error object is alive and unmodified.
Parse diagnostics also report a zero-based byte
offset and one-based line and column, for example:

```text
jsonc parse error: at line 2, column 6 (byte offset 8): expected ':' after object key; found "="; near "{\r\n \"a\" =1}"
```

Columns count input bytes, including UTF-8 bytes; a tab counts as one column.
LF, CRLF, and CR are recognized as line breaks. Locations refer to the original
input, including comments and whitespace. The escaped excerpt contains at most
32 input bytes around the error (up to 16 preceding it); it can contain sensitive
configuration data. Line/column calculation, excerpt extraction and message
formatting occur only on failure. Nested failures preserve their original reason.
Access errors identify missing keys, indices and collection sizes, or the requested
and actual types. Keys in diagnostics are escaped and limited to 64 input bytes.
Serialization diagnostics identify the nested key/index path, the affected key,
value or comment, and a byte offset and escaped excerpt of the offending text.
Comment line numbers are relative to the emitted comment group after splitting
line breaks and trimming empty edges.
`JSONC_EXPECTED_NO_DETAIL_INFO` retains category-only errors, and optional-mode
parsing retains `std::nullopt`, without constructing diagnostic strings.

With compiler exceptions enabled, allocation failures in allocating C++ operations can propagate as `std::bad_alloc`. The expected and no-exception modes do not guarantee recovery from allocation failure.
Invalid UTF-8 in a string, object key or emitted comment is always a
serialization error, regardless of `ensure_ascii`. In the default mode, `dump` returns `std::string` and
throws `sculk::jsonc::serialization_error`. With `JSONC_USE_EXPECTED`, it returns
`std::expected<std::string, sculk::jsonc::ErrorInfo>` (or
`std::expected<std::string, sculk::jsonc::error_code>` with
`JSONC_EXPECTED_NO_DETAIL_INFO`), reporting `error_code::serialization_error`.
With `JSONC_NO_EXCEPTION` alone, `parse` returns `std::nullopt` on invalid input, and
`try_dump` returns `std::nullopt` for invalid UTF-8 and unsafe comments.
An optional `json::validate` check parses and discards a value and requires the
entire input to be consumed; it is not a strict JSON standards validator.
Unlike `validate`, `parse` accepts one value without requiring the whole input
to be consumed. In no-exception mode, prefer `try_dump`; `dump` aborts on
serialization errors. `value.validate_ascii()` (also available for objects and
arrays) checks strings and keys, not comments, so it cannot detect every
serialization error. Validation and
`try_dump` do not make allocation failures recoverable. This mode does not
require `<expected>`; other C++23 requirements remain.

## 🧰 Build Requirements

- CMake 3.24 or newer.
- A compiler with C++23 support.
- Windows: MSVC or LLVM/Clang with a compatible generator.

## 🏗️ Build System

This repository uses CMake as the build system.

### 📘 C++ Header-Only Usage

For C++ usage, the library can be consumed directly from the headers:

```cpp
#include <sculk/jsonc/jsonc.hpp>
```

No compilation step is required unless you need the C API library.

## ⚙️ Build the C API with CMake

### 📦 Configure a Static C API Library Build

```bash
cmake -S . -B build -DJSONC_BUILD_C_API=ON -DJSONC_BUILD_SHARED_LIBRARY=OFF -DJSONC_ENABLE_TEST=OFF
cmake --build build --config Release
```

### 🔌 Configure a Shared C API Library Build

```bash
cmake -S . -B build-shared -DJSONC_BUILD_C_API=ON -DJSONC_BUILD_SHARED_LIBRARY=ON -DJSONC_ENABLE_TEST=OFF
cmake --build build-shared --config Release
```

### 🧱 Default Header-Only Configuration

```bash
cmake -S . -B build-header
```

By default, CMake provides only the header-only C++ target, using exception
handling. The C API, tests, and benchmarks are disabled. Existing build
directories retain their cached option values; use a fresh build directory or
set the options explicitly to change them.

### 🧪 Build the Test Executable

```bash
cmake -S . -B build-test -DJSONC_BUILD_C_API=OFF -DJSONC_ENABLE_TEST=ON
cmake --build build-test --config Release
ctest --test-dir build-test -C Release --output-on-failure
```

## ⚡ Benchmarks

### Overall Results

The benchmarks cover object construction, parsing, serialization, copying, lookup, iteration, and insertion and erasure at different positions. Ordered backends use hash indexes; sorted objects use contiguous arrays (flat) or a node map. Results are shown below.

**Percentage definitions:** the baseline is 100%; consumption = measured / baseline × 100% (lower is better), and performance = baseline / measured × 100% (higher is better). For time, performance is relative throughput for the same work; for memory, its reciprocal is **memory efficiency**, not execution speed. Percentages are calculated from the displayed values and rounded to one decimal place; short timings with limited precision amplify rounding error.

| Measured / baseline |                        Workload | Baseline | Measured | Consumption | Performance / efficiency |
| ------------------- | ------------------------------: | -------: | -------: | ----------: | -----------------------: |
| TSL / built-in      |            512-entry parse (ns) | 57412.50 | 48962.50 |       85.3% |                   117.3% |
| TSL / built-in      | 512-entry retained heap (bytes) |   122318 |   104966 |       85.8% |                   116.5% |
| Built-in / nlohmann |            512-entry parse (µs) |   339.76 |   101.94 |       30.0% |                   333.3% |
| TSL / nlohmann      |            512-entry parse (µs) |   332.20 |   110.34 |       33.2% |                   301.1% |
| Built-in / nlohmann |               Nested parse (µs) |    49.37 |    83.99 |      170.1% |                    58.8% |
| TSL / nlohmann      |               Nested parse (µs) |    47.75 |    31.27 |       65.5% |                   152.7% |
| Built-in / nlohmann |    Nested retained heap (bytes) |    14448 |    55552 |      384.5% |                    26.0% |
| TSL / nlohmann      |    Nested retained heap (bytes) |    14448 |    43591 |      301.7% |                    33.1% |
| flat / nlohmann     |            512-entry parse (µs) |    88.70 |    39.19 |       44.2% |                   226.3% |
| node / nlohmann     |            512-entry parse (µs) |    88.70 |    69.06 |       77.9% |                   128.4% |

The 512-entry cases use 8-byte keys. Each nlohmann comparison uses the nlohmann measurement from the same run as its baseline. Results vary with system load and environment.

The library comparison uses **pure JSON types without comment storage**, with floating-point text precision preservation disabled.

### Analysis

- **Object storage:** Ordered objects use hash indexes. The built-in backend stores keys in the index and caches index positions in entries, avoiding repeated hashing of subsequent keys during erasure. Flat sorted objects store keys and values in separate contiguous arrays and skip binary search when appending a greater key; node sorted objects use `std::map`.
- **Capacity and position:** `object.reserve(count)` prepares space for entries and may invalidate iterators and entry references; node `reserve` is a no-op. Front mutations move more flat entries, while ordered insertions always append. The single-operation table below compares copied and reserved objects.
- **Parsing and serialization:** Parsing moves owned keys and values and preserves duplicate-key replacement rules. Integer serialization uses `to_chars`; floating-point formatting is unchanged.
- **Trade-offs:** The built-in ordered backend avoids duplicate long-key storage and repeated hashing during erasure, at the cost of indirect key access during iteration and rebinding index references during copying.

### Ordered Backend Comparison

To compare ordered-map backends, configure and build two Release test builds:

```bash
cmake -S . -B build-builtin -DCMAKE_BUILD_TYPE=Release -DJSONC_ENABLE_TEST=ON -DJSONC_USE_TSL_ORDERED_MAP=OFF
cmake -S . -B build-tsl -DCMAKE_BUILD_TYPE=Release -DJSONC_ENABLE_TEST=ON -DJSONC_USE_TSL_ORDERED_MAP=ON
cmake --build build-builtin --config Release
cmake --build build-tsl --config Release
cmake -DBUILTIN_DIR=build-builtin -DTSL_DIR=build-tsl -P tests/compare_backends.cmake
cmake -DBUILTIN_DIR=build-builtin -DTSL_DIR=build-tsl -P benchmarks/compare_benchmarks.cmake
```

The comparison command checks a deterministic operation trace. Benchmarks cover
objects with 16, 512, and 2048 entries and 8- or 128-byte ASCII keys. Timings
are the median of seven samples after one warm-up: serialization and parsing
are per object; other timings are per entry. Keys have a long common prefix
and values are non-negative integers. Setup and object destruction are excluded from entry
operations; parsing and serialization include destruction of each result.

A separate memory executable counts requested bytes through global C++ `new`:
heap bytes retained after construction and peak heap bytes during construction.
Input keys, stack objects, direct `malloc`, allocator metadata, and process RSS
are excluded.

#### Backend Results

Measured on 2026-12-11 with Windows 11 x64 (build 26300), Intel Core i7-14700HX, MSVC 19.50.35721, Release `/O2`, and tsl::ordered_map v1.2.0. Built-in is the baseline; TSL is measured.

**8-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              147.61 |  122.41 |       82.9% |                   120.6% |
| Hit (ns/entry)                     |                5.66 |    7.04 |      124.4% |                    80.4% |
| Miss (ns/entry)                    |                4.34 |    6.83 |      157.4% |                    63.5% |
| Update (ns/entry)                  |                9.41 |   18.81 |      199.9% |                    50.0% |
| Erase in order (ns/entry)          |               40.43 |   52.76 |      130.5% |                    76.6% |
| Erase shuffled (ns/entry)          |               36.35 |   43.73 |      120.3% |                    83.1% |
| Iterate (ns/entry)                 |                0.44 |    0.32 |       72.7% |                   137.5% |
| Serialize (ns/object)              |              568.75 |  637.50 |      112.1% |                    89.2% |
| Parse (ns/object)                  |             2006.25 | 1843.75 |       91.9% |                   108.8% |
| Retained construction heap (bytes) |                4256 |    2840 |       66.7% |                   149.9% |
| Construction peak (bytes)          |                5704 |    4608 |       80.8% |                   123.8% |

**8-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |      TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              101.64 |    97.91 |       96.3% |                   103.8% |
| Hit (ns/entry)                     |               10.22 |    14.83 |      145.1% |                    68.9% |
| Miss (ns/entry)                    |                8.04 |     5.35 |       66.5% |                   150.3% |
| Update (ns/entry)                  |               14.81 |    26.63 |      179.8% |                    55.6% |
| Erase in order (ns/entry)          |              592.25 |  1448.91 |      244.6% |                    40.9% |
| Erase shuffled (ns/entry)          |              314.75 |  1996.71 |      634.4% |                    15.8% |
| Iterate (ns/entry)                 |                0.56 |     0.32 |       57.1% |                   175.0% |
| Serialize (ns/object)              |            11506.25 | 12031.25 |      104.6% |                    95.6% |
| Parse (ns/object)                  |            57412.50 | 48962.50 |       85.3% |                   117.3% |
| Retained construction heap (bytes) |              122318 |   104966 |       85.8% |                   116.5% |
| Construction peak (bytes)          |              177165 |   169469 |       95.7% |                   104.5% |

**8-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |               95.36 |     87.93 |       92.2% |                   108.4% |
| Hit (ns/entry)                     |               14.61 |     14.55 |       99.6% |                   100.4% |
| Miss (ns/entry)                    |               12.76 |      8.04 |       63.0% |                   158.7% |
| Update (ns/entry)                  |               20.49 |     27.57 |      134.6% |                    74.3% |
| Erase in order (ns/entry)          |             2698.27 |   6064.56 |      224.8% |                    44.5% |
| Erase shuffled (ns/entry)          |             1463.71 |   9034.41 |      617.2% |                    16.2% |
| Iterate (ns/entry)                 |                0.56 |      0.36 |       64.3% |                   155.6% |
| Serialize (ns/object)              |            44750.00 |  44762.50 |      100.0% |                   100.0% |
| Parse (ns/object)                  |           248762.50 | 209700.00 |       84.3% |                   118.6% |
| Retained construction heap (bytes) |              435350 |    358974 |       82.5% |                   121.3% |
| Construction peak (bytes)          |              602181 |    576477 |       95.7% |                   104.5% |

**128-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              314.23 |  282.32 |       89.8% |                   111.3% |
| Hit (ns/entry)                     |               85.44 |   84.56 |       99.0% |                   101.0% |
| Miss (ns/entry)                    |               85.94 |   85.17 |       99.1% |                   100.9% |
| Update (ns/entry)                  |               87.18 |  119.09 |      136.6% |                    73.2% |
| Erase in order (ns/entry)          |              307.13 |  245.21 |       79.8% |                   125.3% |
| Erase shuffled (ns/entry)          |              303.69 |  234.50 |       77.2% |                   129.5% |
| Iterate (ns/entry)                 |                0.44 |    0.30 |       68.2% |                   146.7% |
| Serialize (ns/object)              |             2306.25 | 1975.00 |       85.6% |                   116.8% |
| Parse (ns/object)                  |             5418.75 | 4550.00 |       84.0% |                   119.1% |
| Retained construction heap (bytes) |                6560 |    5144 |       78.4% |                   127.5% |
| Construction peak (bytes)          |                7720 |    6624 |       85.8% |                   116.5% |

**128-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              344.87 |    339.28 |       98.4% |                   101.6% |
| Hit (ns/entry)                     |              102.64 |    102.53 |       99.9% |                   100.1% |
| Miss (ns/entry)                    |              109.11 |     94.67 |       86.8% |                   115.3% |
| Update (ns/entry)                  |              109.49 |    126.66 |      115.7% |                    86.4% |
| Erase in order (ns/entry)          |              850.49 |   1707.32 |      200.7% |                    49.8% |
| Erase shuffled (ns/entry)          |              631.66 |   2162.05 |      342.3% |                    29.2% |
| Iterate (ns/entry)                 |                0.55 |      0.32 |       58.2% |                   171.9% |
| Serialize (ns/object)              |            55175.00 |  51187.50 |       92.8% |                   107.8% |
| Parse (ns/object)                  |           164181.25 | 158600.00 |       96.6% |                   103.5% |
| Retained construction heap (bytes) |              196046 |    178694 |       91.1% |                   109.7% |
| Construction peak (bytes)          |              245565 |    237869 |       96.9% |                   103.2% |

**128-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              346.29 |    290.14 |       83.8% |                   119.4% |
| Hit (ns/entry)                     |              111.40 |    105.57 |       94.8% |                   105.5% |
| Miss (ns/entry)                    |              105.70 |    111.98 |      105.9% |                    94.4% |
| Update (ns/entry)                  |              114.40 |    135.78 |      118.7% |                    84.3% |
| Erase in order (ns/entry)          |             2935.50 |   6439.04 |      219.4% |                    45.6% |
| Erase shuffled (ns/entry)          |             1722.77 |   9477.61 |      550.1% |                    18.2% |
| Iterate (ns/entry)                 |                0.55 |      0.35 |       63.6% |                   157.1% |
| Serialize (ns/object)              |           236187.50 | 231137.50 |       97.9% |                   102.2% |
| Parse (ns/object)                  |           801700.00 | 624300.00 |       77.9% |                   128.4% |
| Retained construction heap (bytes) |              730262 |    653886 |       89.5% |                   111.7% |
| Construction peak (bytes)          |              832581 |    806877 |       96.9% |                   103.2% |


#### Capacity and operation position

The following medians from the built-in build use 512 entries and 8-byte keys (ns/op). The copy group operates on copied objects; the reserved group calls `reserve(513)` before timing, although node `reserve` is a no-op. Sorted insertions use keys at the front, middle, and back; ordered insertions always append, and erasure positions follow insertion order.

| Operation (ns/op) | flat: copy | flat: reserved | Reserved / copy | node: copy | node: reserved | Reserved / copy | Ordered: copy | Ordered: reserved | Reserved / copy |
| ----------------- | ---------: | -------------: | --------------: | ---------: | -------------: | --------------: | ------------: | ----------------: | --------------: |
| Insert front key  |    3082.81 |        1253.13 |           40.6% |     137.50 |         128.13 |           93.2% |      12868.75 |             53.13 |            0.4% |
| Insert middle key |    6593.75 |         650.00 |            9.9% |     137.50 |         126.56 |           92.0% |       8071.88 |             56.25 |            0.7% |
| Insert back key   |    3951.56 |          18.75 |            0.5% |     178.13 |         235.94 |          132.5% |       7846.88 |             73.44 |            0.9% |
| Erase front       |    1223.44 |        1248.44 |          102.0% |     142.19 |         142.19 |          100.0% |       1850.00 |           2009.38 |          108.6% |
| Erase middle      |     625.00 |         626.56 |          100.2% |     156.25 |         175.00 |          112.0% |       1020.31 |           1050.00 |          102.9% |
| Erase back        |      51.56 |          51.56 |          100.0% |     190.63 |         221.88 |          116.4% |         71.88 |             64.06 |           89.1% |

The ordered object itself occupies 88 bytes in either build, excluded from heap counts. Iteration is a batch-loop average.

### Pure JSON Comparison with nlohmann/json

This optional benchmark downloads nlohmann/json v3.11.3 and compares identical
inputs and ordering: `ordered_json` with `nlohmann::ordered_json`, and
`sorted_flat_json` and `sorted_node_json` with `nlohmann::json`. These are pure JSON types without comment storage.

```bash
cmake -S . -B build-json-builtin -DCMAKE_BUILD_TYPE=Release -DJSONC_BUILD_C_API=OFF -DJSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON -DJSONC_USE_TSL_ORDERED_MAP=OFF
cmake -S . -B build-json-tsl -DCMAKE_BUILD_TYPE=Release -DJSONC_BUILD_C_API=OFF -DJSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON -DJSONC_USE_TSL_ORDERED_MAP=ON
cmake --build build-json-builtin --config Release --target libjsonc_json_comparison_timing libjsonc_json_comparison_memory
cmake --build build-json-tsl --config Release --target libjsonc_json_comparison_timing libjsonc_json_comparison_memory
ctest --test-dir build-json-builtin -C Release -R "^libjsonc_json_comparison$" -V
ctest --test-dir build-json-tsl -C Release -R "^libjsonc_json_comparison$" -V
```

These builds test the built-in and TSL backends separately using generated
negative-integer objects and nested objects/arrays. Inputs, numeric types, and
the results of the new operations are validated before measurement; long keys
share a prefix. Timings are medians of seven samples after one warm-up.
Incremental construction inserts entries one at a time into an empty object via `operator[]`.
Bulk construction calls the `Json::object` initializer-list interface. The fixed-size list is generated
inside the timed region, including construction and destruction of temporary keys and values;
this is not construction from a dynamic range.
Both construction methods, parsing, serialization, and copying are per object and include
result destruction. Lookup, update, and iteration are full sweeps: existing-key
lookup hits check each existing key using `contains`, while lookup misses check
keys with their first character changed to `m`. Update changes every existing
value, and iteration reads key length, final character,
and integer value. Single insertion and erasure are averaged over 64 separately
prepared copies; copying and destruction are outside the timed region. The
inserted key appends `a` to the middle key: ordered objects append the entry,
while sorted objects insert it after the middle key. Erasure removes the middle key.
Construction and parsing memory counts requested `new` bytes above a baseline excluding
input keys, input text, and stack space. Construction peak includes heap allocations
for initializer-list temporaries. The timing executable does not track allocations.

The nlohmann/json version is v3.11.3. Each group uses its own nlohmann measurement as baseline. Consumption and performance percentages are shown in separate columns; for memory, performance means memory efficiency.

#### Ordered objects: each backend versus nlohmann

**8-byte keys, 16 entries**

| Metric                                         | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |  TSL | Consumption | Performance / efficiency |
| ---------------------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | ---: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                         1.57 |     1.93 |      122.9% |                    81.3% |                    1.64 | 1.56 |       95.1% |                   105.1% |
| Bulk construction (µs)                         |                         3.62 |     2.25 |       62.2% |                   160.9% |                    3.53 | 1.32 |       37.4% |                   267.4% |
| Parse (µs)                                     |                         2.83 |     1.89 |       66.8% |                   149.7% |                    2.92 | 1.83 |       62.7% |                   159.6% |
| Serialize (µs)                                 |                         0.91 |     0.61 |       67.0% |                   149.2% |                    0.96 | 0.58 |       60.4% |                   165.5% |
| Copy (µs)                                      |                         0.30 |     0.59 |      196.7% |                    50.8% |                    0.33 | 0.14 |       42.4% |                   235.7% |
| Insert (ns/op)                                 |                          190 |      362 |      190.5% |                    52.5% |                     298 |  443 |      148.7% |                    67.3% |
| Erase (ns/op)                                  |                           76 |       46 |       60.5% |                   165.2% |                      78 |   71 |       91.0% |                   109.9% |
| Lookup hit sweep (µs)                          |                         0.42 |     0.12 |       28.6% |                   350.0% |                    0.45 | 0.13 |       28.9% |                   346.2% |
| Lookup miss sweep (µs)                         |                         0.71 |     0.09 |       12.7% |                   788.9% |                    0.70 | 0.11 |       15.7% |                   636.4% |
| Update sweep (µs)                              |                         0.67 |     0.18 |       26.9% |                   372.2% |                    0.73 | 0.35 |       47.9% |                   208.6% |
| Iterate sweep (ns)                             |                           53 |       24 |       45.3% |                   220.8% |                      52 |   24 |       46.2% |                   216.7% |
| Retained incremental-construction heap (bytes) |                          944 |     4256 |      450.8% |                    22.2% |                     944 | 2840 |      300.8% |                    33.2% |
| Incremental-construction peak (bytes)          |                         1568 |     5704 |      363.8% |                    27.5% |                    1568 | 4608 |      293.9% |                    34.0% |
| Retained bulk-construction heap (bytes)        |                          944 |     3896 |      412.7% |                    24.2% |                     944 | 2432 |      257.6% |                    38.8% |
| Bulk-construction peak (bytes)                 |                         1832 |     8152 |      445.0% |                    22.5% |                    1832 | 5272 |      287.8% |                    34.7% |
| Retained parse heap (bytes)                    |                          944 |     4256 |      450.8% |                    22.2% |                     944 | 2840 |      300.8% |                    33.2% |
| Parse peak (bytes)                             |                         1593 |     5704 |      358.1% |                    27.9% |                    1593 | 4608 |      289.3% |                    34.6% |

**8-byte keys, 512 entries**

| Metric                                         | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |    TSL | Consumption | Performance / efficiency |
| ---------------------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | -----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                       294.56 |    87.69 |       29.8% |                   335.9% |                  300.50 |  90.33 |       30.1% |                   332.7% |
| Bulk construction (µs)                         |                       381.58 |   125.11 |       32.8% |                   305.0% |                  420.90 | 118.10 |       28.1% |                   356.4% |
| Parse (µs)                                     |                       339.76 |   101.94 |       30.0% |                   333.3% |                  332.20 | 110.34 |       33.2% |                   301.1% |
| Serialize (µs)                                 |                        17.70 |    12.09 |       68.3% |                   146.4% |                   17.20 |  11.75 |       68.3% |                   146.4% |
| Copy (µs)                                      |                         5.05 |    23.41 |      463.6% |                    21.6% |                    4.98 |   7.38 |      148.2% |                    67.5% |
| Insert (ns/op)                                 |                         6685 |    14696 |      219.8% |                    45.5% |                    5262 |  10568 |      200.8% |                    49.8% |
| Erase (ns/op)                                  |                         1381 |     1395 |      101.0% |                    99.0% |                    1354 |   1745 |      128.9% |                    77.6% |
| Lookup hit sweep (µs)                          |                       274.79 |     5.39 |        2.0% |                  5098.1% |                  297.64 |   5.09 |        1.7% |                  5847.5% |
| Lookup miss sweep (µs)                         |                       534.34 |     5.51 |        1.0% |                  9697.6% |                  579.08 |   3.18 |        0.5% |                 18210.1% |
| Update sweep (µs)                              |                       275.35 |     7.44 |        2.7% |                  3700.9% |                  279.75 |  11.84 |        4.2% |                  2362.8% |
| Iterate sweep (ns)                             |                         1126 |      626 |       55.6% |                   179.9% |                    1046 |    507 |       48.5% |                   206.3% |
| Retained incremental-construction heap (bytes) |                        34199 |   122318 |      357.7% |                    28.0% |                   34199 | 104966 |      306.9% |                    32.6% |
| Incremental-construction peak (bytes)          |                        56990 |   177165 |      310.9% |                    32.2% |                   56990 | 169469 |      297.4% |                    33.6% |
| Retained bulk-construction heap (bytes)        |                        34199 |    98438 |      287.8% |                    34.7% |                   34199 |  77902 |      227.8% |                    43.9% |
| Bulk-construction peak (bytes)                 |                        60334 |   220756 |      365.9% |                    27.3% |                   60334 | 182868 |      303.1% |                    33.0% |
| Retained parse heap (bytes)                    |                        34199 |   122318 |      357.7% |                    28.0% |                   34199 | 104966 |      306.9% |                    32.6% |
| Parse peak (bytes)                             |                        57015 |   177165 |      310.7% |                    32.2% |                   57015 | 169469 |      297.2% |                    33.6% |

**8-byte keys, 2048 entries**

| Metric                                         | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |    TSL | Consumption | Performance / efficiency |
| ---------------------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | -----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                      4438.80 |   130.60 |        2.9% |                  3398.8% |                 4321.30 | 123.70 |        2.9% |                  3493.4% |
| Bulk construction (µs)                         |                      4806.25 |   212.20 |        4.4% |                  2265.0% |                 5306.20 | 127.90 |        2.4% |                  4148.7% |
| Parse (µs)                                     |                      4855.60 |   214.45 |        4.4% |                  2264.2% |                 4623.05 | 178.85 |        3.9% |                  2584.9% |
| Serialize (µs)                                 |                        78.40 |    43.50 |       55.5% |                   180.2% |                   63.40 |  42.85 |       67.6% |                   148.0% |
| Copy (µs)                                      |                        25.55 |    76.50 |      299.4% |                    33.4% |                   23.85 |  13.25 |       55.6% |                   180.0% |
| Insert (ns/op)                                 |                        18934 |    85246 |      450.2% |                    22.2% |                   20648 |  39568 |      191.6% |                    52.2% |
| Erase (ns/op)                                  |                         5921 |     8718 |      147.2% |                    67.9% |                    5940 |  10010 |      168.5% |                    59.3% |
| Lookup hit sweep (µs)                          |                      4459.75 |    21.70 |        0.5% |                 20551.8% |                 4377.80 |  22.05 |        0.5% |                 19854.0% |
| Lookup miss sweep (µs)                         |                      8923.20 |    21.05 |        0.2% |                 42390.5% |                 8926.40 |  16.65 |        0.2% |                 53612.0% |
| Update sweep (µs)                              |                      4384.35 |    29.35 |        0.7% |                 14938.2% |                 4410.80 |  56.90 |        1.3% |                  7751.8% |
| Iterate sweep (ns)                             |                         4276 |     2476 |       57.9% |                   172.7% |                    4126 |   2235 |       54.2% |                   184.6% |
| Retained incremental-construction heap (bytes) |                       115175 |   435350 |      378.0% |                    26.5% |                  115175 | 358974 |      311.7% |                    32.1% |
| Incremental-construction peak (bytes)          |                       191966 |   602181 |      313.7% |                    31.9% |                  191966 | 576477 |      300.3% |                    33.3% |
| Retained bulk-construction heap (bytes)        |                       115175 |   393350 |      341.5% |                    29.3% |                  115175 | 311374 |      270.3% |                    37.0% |
| Bulk-construction peak (bytes)                 |                       231478 |   828700 |      358.0% |                    27.9% |                  231478 | 670348 |      289.6% |                    34.5% |
| Retained parse heap (bytes)                    |                       115175 |   435350 |      378.0% |                    26.5% |                  115175 | 358974 |      311.7% |                    32.1% |
| Parse peak (bytes)                             |                       191991 |   602181 |      313.7% |                    31.9% |                  191991 | 576477 |      300.3% |                    33.3% |

**128-byte keys, 16 entries**

| Metric                                         | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |   TSL | Consumption | Performance / efficiency |
| ---------------------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | ----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                         3.29 |     5.36 |      162.9% |                    61.4% |                    3.50 |  5.06 |      144.6% |                    69.2% |
| Bulk construction (µs)                         |                         5.77 |     8.89 |      154.1% |                    64.9% |                    5.68 |  6.12 |      107.7% |                    92.8% |
| Parse (µs)                                     |                         7.83 |     5.80 |       74.1% |                   135.0% |                    8.08 |  5.28 |       65.3% |                   153.0% |
| Serialize (µs)                                 |                         3.85 |     2.06 |       53.5% |                   186.9% |                    4.09 |  2.46 |       60.1% |                   166.3% |
| Copy (µs)                                      |                         0.82 |     2.48 |      302.4% |                    33.1% |                    0.78 |  0.82 |      105.1% |                    95.1% |
| Insert (ns/op)                                 |                          620 |      567 |       91.5% |                   109.3% |                     803 |   795 |       99.0% |                   101.0% |
| Erase (ns/op)                                  |                          267 |      300 |      112.4% |                    89.0% |                     273 |   276 |      101.1% |                    98.9% |
| Lookup hit sweep (µs)                          |                         0.69 |     1.22 |      176.8% |                    56.6% |                    0.60 |  1.37 |      228.3% |                    43.8% |
| Lookup miss sweep (µs)                         |                         0.64 |     1.18 |      184.4% |                    54.2% |                    0.61 |  1.31 |      214.8% |                    46.6% |
| Update sweep (µs)                              |                         1.33 |     1.28 |       96.2% |                   103.9% |                    1.37 |  1.90 |      138.7% |                    72.1% |
| Iterate sweep (ns)                             |                           49 |       26 |       53.1% |                   188.5% |                      53 |    23 |       43.4% |                   230.4% |
| Retained incremental-construction heap (bytes) |                         3248 |     6560 |      202.0% |                    49.5% |                    3248 |  5144 |      158.4% |                    63.1% |
| Incremental-construction peak (bytes)          |                         5600 |     7720 |      137.9% |                    72.5% |                    5600 |  6624 |      118.3% |                    84.5% |
| Retained bulk-construction heap (bytes)        |                         3248 |     6200 |      190.9% |                    52.4% |                    3248 |  4736 |      145.8% |                    68.6% |
| Bulk-construction peak (bytes)                 |                         6152 |    15064 |      244.9% |                    40.8% |                    6152 | 12184 |      198.0% |                    50.5% |
| Retained parse heap (bytes)                    |                         3248 |     6560 |      202.0% |                    49.5% |                    3248 |  5144 |      158.4% |                    63.1% |
| Parse peak (bytes)                             |                         5767 |     7720 |      133.9% |                    74.7% |                    5767 |  6624 |      114.9% |                    87.1% |

**128-byte keys, 512 entries**

| Metric                                         | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |    TSL | Consumption | Performance / efficiency |
| ---------------------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | -----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                       623.95 |   139.53 |       22.4% |                   447.2% |                  652.79 | 137.45 |       21.1% |                   474.9% |
| Bulk construction (µs)                         |                       713.99 |   257.39 |       36.0% |                   277.4% |                  737.26 | 195.66 |       26.5% |                   376.8% |
| Parse (µs)                                     |                       792.45 |   159.03 |       20.1% |                   498.3% |                  805.09 | 150.41 |       18.7% |                   535.3% |
| Serialize (µs)                                 |                       117.68 |    58.29 |       49.5% |                   201.9% |                  119.79 |  52.03 |       43.4% |                   230.2% |
| Copy (µs)                                      |                        18.24 |    77.83 |      426.7% |                    23.4% |                   18.48 |  18.09 |       97.9% |                   102.2% |
| Insert (ns/op)                                 |                        19409 |    61895 |      318.9% |                    31.4% |                   25940 |  13517 |       52.1% |                   191.9% |
| Erase (ns/op)                                  |                         8082 |     2021 |       25.0% |                   399.9% |                    8637 |   2510 |       29.1% |                   344.1% |
| Lookup hit sweep (µs)                          |                       551.04 |    49.81 |        9.0% |                  1106.3% |                  542.30 |  48.55 |        9.0% |                  1117.0% |
| Lookup miss sweep (µs)                         |                       503.09 |    42.34 |        8.4% |                  1188.2% |                  502.99 |  42.29 |        8.4% |                  1189.4% |
| Update sweep (µs)                              |                       575.01 |    53.26 |        9.3% |                  1079.6% |                  602.01 |  60.65 |       10.1% |                   992.6% |
| Iterate sweep (ns)                             |                         1045 |      712 |       68.1% |                   146.8% |                    1045 |    631 |       60.4% |                   165.6% |
| Retained incremental-construction heap (bytes) |                       107927 |   196046 |      181.6% |                    55.1% |                  107927 | 178694 |      165.6% |                    60.4% |
| Incremental-construction peak (bytes)          |                       193790 |   245565 |      126.7% |                    78.9% |                  193790 | 237869 |      122.7% |                    81.5% |
| Retained bulk-construction heap (bytes)        |                       107927 |   172166 |      159.5% |                    62.7% |                  107927 | 151630 |      140.5% |                    71.2% |
| Bulk-construction peak (bytes)                 |                       202462 |   441940 |      218.3% |                    45.8% |                  202462 | 404052 |      199.6% |                    50.1% |
| Retained parse heap (bytes)                    |                       107927 |   196046 |      181.6% |                    55.1% |                  107927 | 178694 |      165.6% |                    60.4% |
| Parse peak (bytes)                             |                       193957 |   245565 |      126.6% |                    79.0% |                  193957 | 237869 |      122.6% |                    81.5% |

**128-byte keys, 2048 entries**

| Metric                                         | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | ------: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                      8912.90 |   654.05 |        7.3% |                  1362.7% |                 9488.55 |  592.85 |        6.2% |                  1600.5% |
| Bulk construction (µs)                         |                      9914.35 |  1096.85 |       11.1% |                   903.9% |                10247.50 |  750.50 |        7.3% |                  1365.4% |
| Parse (µs)                                     |                      9978.00 |   732.45 |        7.3% |                  1362.3% |                10216.75 |  615.75 |        6.0% |                  1659.2% |
| Serialize (µs)                                 |                       466.80 |   222.95 |       47.8% |                   209.4% |                  477.95 |  202.50 |       42.4% |                   236.0% |
| Copy (µs)                                      |                        73.80 |   326.70 |      442.7% |                    22.6% |                   75.95 |   63.75 |       83.9% |                   119.1% |
| Insert (ns/op)                                 |                       105576 |   266990 |      252.9% |                    39.5% |                  111417 |   74059 |       66.5% |                   150.4% |
| Erase (ns/op)                                  |                        52993 |    12090 |       22.8% |                   438.3% |                   43790 |   13050 |       29.8% |                   335.6% |
| Lookup hit sweep (µs)                          |                      9668.35 |   183.75 |        1.9% |                  5261.7% |                 8567.05 |  186.80 |        2.2% |                  4586.2% |
| Lookup miss sweep (µs)                         |                      7763.35 |   170.95 |        2.2% |                  4541.3% |                 8237.30 |  188.15 |        2.3% |                  4378.0% |
| Update sweep (µs)                              |                      9723.85 |   208.25 |        2.1% |                  4669.3% |                 8924.45 |  257.35 |        2.9% |                  3467.8% |
| Iterate sweep (ns)                             |                         4126 |     2848 |       69.0% |                   144.9% |                    4282 |    2539 |       59.3% |                   168.6% |
| Retained incremental-construction heap (bytes) |                       410087 |   730262 |      178.1% |                    56.2% |                  410087 |  653886 |      159.5% |                    62.7% |
| Incremental-construction peak (bytes)          |                       652766 |   832581 |      127.5% |                    78.4% |                  652766 |  806877 |      123.6% |                    80.9% |
| Retained bulk-construction heap (bytes)        |                       410087 |   688262 |      167.8% |                    59.6% |                  410087 |  606286 |      147.8% |                    67.6% |
| Bulk-construction peak (bytes)                 |                       756790 |  1713436 |      226.4% |                    44.2% |                  756790 | 1555084 |      205.5% |                    48.7% |
| Retained parse heap (bytes)                    |                       410087 |   730262 |      178.1% |                    56.2% |                  410087 |  653886 |      159.5% |                    62.7% |
| Parse peak (bytes)                             |                       652933 |   832581 |      127.5% |                    78.4% |                  652933 |  806877 |      123.6% |                    80.9% |


#### Key-sorted objects

Sorted objects do not use the ordered-map backend, so only the built-in build is shown. Flat and node use the same nlohmann measurement as their baseline.

**8-byte keys, 16 entries**

| Metric                                         | nlohmann (baseline) | flat | Consumption | Performance / efficiency | node | Consumption | Performance / efficiency |
| ---------------------------------------------- | ------------------: | ---: | ----------: | -----------------------: | ---: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                1.36 | 1.51 |      111.0% |                    90.1% | 1.18 |       86.8% |                   115.3% |
| Bulk construction (µs)                         |                3.57 | 1.37 |       38.4% |                   260.6% | 1.53 |       42.9% |                   233.3% |
| Parse (µs)                                     |                2.67 | 1.73 |       64.8% |                   154.3% | 1.86 |       69.7% |                   143.5% |
| Serialize (µs)                                 |                0.83 | 0.54 |       65.1% |                   153.7% | 0.47 |       56.6% |                   176.6% |
| Copy (µs)                                      |                0.87 | 0.15 |       17.2% |                   580.0% | 0.66 |       75.9% |                   131.8% |
| Insert (ns/op)                                 |                  56 |  403 |      719.6% |                    13.9% |   64 |      114.3% |                    87.5% |
| Erase (ns/op)                                  |                  68 |   26 |       38.2% |                   261.5% |   45 |       66.2% |                   151.1% |
| Lookup hit sweep (µs)                          |                0.36 | 0.31 |       86.1% |                   116.1% | 0.39 |      108.3% |                    92.3% |
| Lookup miss sweep (µs)                         |                0.28 | 0.25 |       89.3% |                   112.0% | 0.25 |       89.3% |                   112.0% |
| Update sweep (µs)                              |                0.41 | 0.43 |      104.9% |                    95.3% | 0.35 |       85.4% |                   117.1% |
| Iterate sweep (ns)                             |                  92 |   24 |       26.1% |                   383.3% |   40 |       43.5% |                   230.0% |
| Retained incremental-construction heap (bytes) |                1376 | 1824 |      132.6% |                    75.4% | 1904 |      138.4% |                    72.3% |
| Incremental-construction peak (bytes)          |                1376 | 2656 |      193.0% |                    51.8% | 1904 |      138.4% |                    72.3% |
| Retained bulk-construction heap (bytes)        |                1376 | 1536 |      111.6% |                    89.6% | 1904 |      138.4% |                    72.3% |
| Bulk-construction peak (bytes)                 |                1616 | 3360 |      207.9% |                    48.1% | 3808 |      235.6% |                    42.4% |
| Retained parse heap (bytes)                    |                1376 | 1824 |      132.6% |                    75.4% | 1904 |      138.4% |                    72.3% |
| Parse peak (bytes)                             |                1401 | 2656 |      189.6% |                    52.7% | 1904 |      135.9% |                    73.6% |

**8-byte keys, 512 entries**

| Metric                                         | nlohmann (baseline) |   flat | Consumption | Performance / efficiency |   node | Consumption | Performance / efficiency |
| ---------------------------------------------- | ------------------: | -----: | ----------: | -----------------------: | -----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |               63.59 | 120.38 |      189.3% |                    52.8% |  61.58 |       96.8% |                   103.3% |
| Bulk construction (µs)                         |              140.44 | 123.91 |       88.2% |                   113.3% |  82.21 |       58.5% |                   170.8% |
| Parse (µs)                                     |               88.70 |  39.19 |       44.2% |                   226.3% |  69.06 |       77.9% |                   128.4% |
| Serialize (µs)                                 |               18.86 |  11.85 |       62.8% |                   159.2% |  16.54 |       87.7% |                   114.0% |
| Copy (µs)                                      |               20.95 |   2.91 |       13.9% |                   719.9% |  19.06 |       91.0% |                   109.9% |
| Insert (ns/op)                                 |                 154 |   7356 |     4776.6% |                     2.1% |    153 |       99.4% |                   100.7% |
| Erase (ns/op)                                  |                 201 |    900 |      447.8% |                    22.3% |    162 |       80.6% |                   124.1% |
| Lookup hit sweep (µs)                          |               25.60 |  24.49 |       95.7% |                   104.5% |  32.39 |      126.5% |                    79.0% |
| Lookup miss sweep (µs)                         |               20.23 |  15.44 |       76.3% |                   131.0% |  30.96 |      153.0% |                    65.3% |
| Update sweep (µs)                              |               32.84 |  30.60 |       93.2% |                   107.3% |  26.54 |       80.8% |                   123.7% |
| Iterate sweep (ns)                             |                3201 |    493 |       15.4% |                   649.3% |   1990 |       62.2% |                   160.9% |
| Retained incremental-construction heap (bytes) |               41056 |  68334 |      166.4% |                    60.1% |  57456 |      139.9% |                    71.5% |
| Incremental-construction peak (bytes)          |               41056 |  98709 |      240.4% |                    41.6% |  57456 |      139.9% |                    71.5% |
| Retained bulk-construction heap (bytes)        |               41056 |  49230 |      119.9% |                    83.4% |  57456 |      139.9% |                    71.5% |
| Bulk-construction peak (bytes)                 |               45264 | 117564 |      259.7% |                    38.5% | 114912 |      253.9% |                    39.4% |
| Retained parse heap (bytes)                    |               41056 |  68334 |      166.4% |                    60.1% |  57456 |      139.9% |                    71.5% |
| Parse peak (bytes)                             |               41081 |  98709 |      240.3% |                    41.6% |  57456 |      139.9% |                    71.5% |

**8-byte keys, 2048 entries**

| Metric                                         | nlohmann (baseline) |    flat | Consumption | Performance / efficiency |   node | Consumption | Performance / efficiency |
| ---------------------------------------------- | ------------------: | ------: | ----------: | -----------------------: | -----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |              270.30 | 2654.95 |      982.2% |                    10.2% | 300.25 |      111.1% |                    90.0% |
| Bulk construction (µs)                         |              651.65 | 2657.50 |      407.8% |                    24.5% | 394.45 |       60.5% |                   165.2% |
| Parse (µs)                                     |              402.00 |  150.30 |       37.4% |                   267.5% | 289.30 |       72.0% |                   139.0% |
| Serialize (µs)                                 |               70.00 |   58.20 |       83.1% |                   120.3% |  50.80 |       72.6% |                   137.8% |
| Copy (µs)                                      |               84.00 |   18.65 |       22.2% |                   450.4% |  71.00 |       84.5% |                   118.3% |
| Insert (ns/op)                                 |                 246 |   19967 |     8116.7% |                     1.2% |    385 |      156.5% |                    63.9% |
| Erase (ns/op)                                  |                 446 |    5506 |     1234.5% |                     8.1% |    603 |      135.2% |                    74.0% |
| Lookup hit sweep (µs)                          |              125.70 |  117.65 |       93.6% |                   106.8% | 177.65 |      141.3% |                    70.8% |
| Lookup miss sweep (µs)                         |               90.20 |   78.00 |       86.5% |                   115.6% | 141.65 |      157.0% |                    63.7% |
| Update sweep (µs)                              |              140.70 |  133.15 |       94.6% |                   105.7% | 145.30 |      103.3% |                    96.8% |
| Iterate sweep (ns)                             |               12990 |    1982 |       15.3% |                   655.4% |   7959 |       61.3% |                   163.2% |
| Retained incremental-construction heap (bytes) |              163936 |  230286 |      140.5% |                    71.2% | 229488 |      140.0% |                    71.4% |
| Incremental-construction peak (bytes)          |              163936 |  332661 |      202.9% |                    49.3% | 229488 |      140.0% |                    71.4% |
| Retained bulk-construction heap (bytes)        |              163936 |  196686 |      120.0% |                    83.3% | 229488 |      140.0% |                    71.4% |
| Bulk-construction peak (bytes)                 |              180432 |  426972 |      236.6% |                    42.3% | 458976 |      254.4% |                    39.3% |
| Retained parse heap (bytes)                    |              163936 |  230286 |      140.5% |                    71.2% | 229488 |      140.0% |                    71.4% |
| Parse peak (bytes)                             |              163961 |  332661 |      202.9% |                    49.3% | 229488 |      140.0% |                    71.4% |

**128-byte keys, 16 entries**

| Metric                                         | nlohmann (baseline) |  flat | Consumption | Performance / efficiency |  node | Consumption | Performance / efficiency |
| ---------------------------------------------- | ------------------: | ----: | ----------: | -----------------------: | ----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |                1.77 |  2.11 |      119.2% |                    83.9% |  1.89 |      106.8% |                    93.7% |
| Bulk construction (µs)                         |                4.17 |  3.21 |       77.0% |                   129.9% |  3.39 |       81.3% |                   123.0% |
| Parse (µs)                                     |                6.95 |  2.54 |       36.5% |                   273.6% |  2.88 |       41.4% |                   241.3% |
| Serialize (µs)                                 |                3.93 |  1.79 |       45.5% |                   219.6% |  1.88 |       47.8% |                   209.0% |
| Copy (µs)                                      |                1.41 |  0.69 |       48.9% |                   204.3% |  1.30 |       92.2% |                   108.5% |
| Insert (ns/op)                                 |                  87 |   437 |      502.3% |                    19.9% |   143 |      164.4% |                    60.8% |
| Erase (ns/op)                                  |                  89 |    46 |       51.7% |                   193.5% |    64 |       71.9% |                   139.1% |
| Lookup hit sweep (µs)                          |                0.46 |  0.42 |       91.3% |                   109.5% |  0.47 |      102.2% |                    97.9% |
| Lookup miss sweep (µs)                         |                0.26 |  0.22 |       84.6% |                   118.2% |  0.22 |       84.6% |                   118.2% |
| Update sweep (µs)                              |                0.86 |  0.60 |       69.8% |                   143.3% |  0.68 |       79.1% |                   126.5% |
| Iterate sweep (ns)                             |                  92 |    25 |       27.2% |                   368.0% |    47 |       51.1% |                   195.7% |
| Retained incremental-construction heap (bytes) |                3680 |  4128 |      112.2% |                    89.1% |  4208 |      114.3% |                    87.5% |
| Incremental-construction peak (bytes)          |                3680 |  4672 |      127.0% |                    78.8% |  4208 |      114.3% |                    87.5% |
| Retained bulk-construction heap (bytes)        |                3680 |  3840 |      104.3% |                    95.8% |  4208 |      114.3% |                    87.5% |
| Bulk-construction peak (bytes)                 |                3920 | 10272 |      262.0% |                    38.2% | 10720 |      273.5% |                    36.6% |
| Retained parse heap (bytes)                    |                3680 |  4128 |      112.2% |                    89.1% |  4208 |      114.3% |                    87.5% |
| Parse peak (bytes)                             |                3991 |  4672 |      117.1% |                    85.4% |  4208 |      105.4% |                    94.8% |

**128-byte keys, 512 entries**

| Metric                                         | nlohmann (baseline) |   flat | Consumption | Performance / efficiency |   node | Consumption | Performance / efficiency |
| ---------------------------------------------- | ------------------: | -----: | ----------: | -----------------------: | -----: | ----------: | -----------------------: |
| Incremental construction (µs)                  |               96.34 | 162.99 |      169.2% |                    59.1% | 105.04 |      109.0% |                    91.7% |
| Bulk construction (µs)                         |              174.04 | 182.48 |      104.8% |                    95.4% | 138.95 |       79.8% |                   125.3% |
| Parse (µs)                                     |              224.11 |  57.05 |       25.5% |                   392.8% |  98.49 |       43.9% |                   227.5% |
| Serialize (µs)                                 |              115.06 |  51.26 |       44.6% |                   224.5% |  58.55 |       50.9% |                   196.5% |
| Copy (µs)                                      |               34.41 |  17.54 |       51.0% |                   196.2% |  30.11 |       87.5% |                   114.3% |
| Insert (ns/op)                                 |                 257 |   7532 |     2930.7% |                     3.4% |    234 |       91.1% |                   109.8% |
| Erase (ns/op)                                  |                 279 |   1054 |      377.8% |                    26.5% |    268 |       96.1% |                   104.1% |
| Lookup hit sweep (µs)                          |               36.63 |  36.18 |       98.8% |                   101.2% |  43.23 |      118.0% |                    84.7% |
| Lookup miss sweep (µs)                         |               17.71 |  14.78 |       83.5% |                   119.8% |  33.53 |      189.3% |                    52.8% |
| Update sweep (µs)                              |               57.33 |  39.38 |       68.7% |                   145.6% |  42.59 |       74.3% |                   134.6% |
| Iterate sweep (ns)                             |                3254 |    620 |       19.1% |                   524.8% |   1978 |       60.8% |                   164.5% |
| Retained incremental-construction heap (bytes) |              114784 | 142062 |      123.8% |                    80.8% | 131184 |      114.3% |                    87.5% |
| Incremental-construction peak (bytes)          |              114784 | 167109 |      145.6% |                    68.7% | 131184 |      114.3% |                    87.5% |
| Retained bulk-construction heap (bytes)        |              114784 | 122958 |      107.1% |                    93.4% | 131184 |      114.3% |                    87.5% |
| Bulk-construction peak (bytes)                 |              118992 | 338748 |      284.7% |                    35.1% | 336096 |      282.5% |                    35.4% |
| Retained parse heap (bytes)                    |              114784 | 142062 |      123.8% |                    80.8% | 131184 |      114.3% |                    87.5% |
| Parse peak (bytes)                             |              115095 | 167109 |      145.2% |                    68.9% | 131184 |      114.0% |                    87.7% |

**128-byte keys, 2048 entries**

| Metric                                         | nlohmann (baseline) |    flat | Consumption | Performance / efficiency |    node | Consumption | Performance / efficiency |
| ---------------------------------------------- | ------------------: | ------: | ----------: | -----------------------: | ------: | ----------: | -----------------------: |
| Incremental construction (µs)                  |              381.60 | 2717.85 |      712.2% |                    14.0% |  432.05 |      113.2% |                    88.3% |
| Bulk construction (µs)                         |              673.15 | 2822.25 |      419.3% |                    23.9% |  660.60 |       98.1% |                   101.9% |
| Parse (µs)                                     |              873.95 |  223.65 |       25.6% |                   390.8% |  464.30 |       53.1% |                   188.2% |
| Serialize (µs)                                 |              463.65 |  210.40 |       45.4% |                   220.4% |  230.75 |       49.8% |                   200.9% |
| Copy (µs)                                      |              132.50 |   70.90 |       53.5% |                   186.9% |  120.30 |       90.8% |                   110.1% |
| Insert (ns/op)                                 |                 656 |   36700 |     5594.5% |                     1.8% |     809 |      123.3% |                    81.1% |
| Erase (ns/op)                                  |                 956 |   10456 |     1093.7% |                     9.1% |    1112 |      116.3% |                    86.0% |
| Lookup hit sweep (µs)                          |              183.35 |  173.40 |       94.6% |                   105.7% |  220.00 |      120.0% |                    83.3% |
| Lookup miss sweep (µs)                         |               81.65 |   72.20 |       88.4% |                   113.1% |  159.90 |      195.8% |                    51.1% |
| Update sweep (µs)                              |              248.85 |  195.35 |       78.5% |                   127.4% |  200.60 |       80.6% |                   124.1% |
| Iterate sweep (ns)                             |               13467 |    2275 |       16.9% |                   592.0% |    8675 |       64.4% |                   155.2% |
| Retained incremental-construction heap (bytes) |              458848 |  525198 |      114.5% |                    87.4% |  524400 |      114.3% |                    87.5% |
| Incremental-construction peak (bytes)          |              458848 |  563061 |      122.7% |                    81.5% |  524400 |      114.3% |                    87.5% |
| Retained bulk-construction heap (bytes)        |              458848 |  491598 |      107.1% |                    93.3% |  524400 |      114.3% |                    87.5% |
| Bulk-construction peak (bytes)                 |              475344 | 1311708 |      275.9% |                    36.2% | 1343712 |      282.7% |                    35.4% |
| Retained parse heap (bytes)                    |              458848 |  525198 |      114.5% |                    87.4% |  524400 |      114.3% |                    87.5% |
| Parse peak (bytes)                             |              459159 |  563061 |      122.6% |                    81.5% |  524400 |      114.2% |                    87.6% |


#### Nested data

The nested workload contains an array of 32 records, including nested objects, arrays, strings, booleans, null, integers, and floats.

**Ordered objects**

| Metric                              | nlohmann (built-in baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (TSL baseline) |   TSL | Consumption | Performance / efficiency |
| ----------------------------------- | ---------------------------: | -------: | ----------: | -----------------------: | ----------------------: | ----: | ----------: | -----------------------: |
| Compact parse (µs)                  |                        49.37 |    83.99 |      170.1% |                    58.8% |                   47.75 | 31.27 |       65.5% |                   152.7% |
| Indented parse (µs)                 |                        56.10 |    88.41 |      157.6% |                    63.5% |                   53.63 | 37.07 |       69.1% |                   144.7% |
| Copy (µs)                           |                        11.47 |    12.35 |      107.7% |                    92.9% |                   12.11 |  6.49 |       53.6% |                   186.6% |
| Serialize (µs)                      |                         5.79 |     7.55 |      130.4% |                    76.7% |                    5.37 |  7.45 |      138.7% |                    72.1% |
| Retained compact-parse heap (bytes) |                        14448 |    55552 |      384.5% |                    26.0% |                   14448 | 43591 |      301.7% |                    33.1% |
| Parse peak (bytes)                  |                        30407 |   111623 |      367.1% |                    27.2% |                   30407 | 43727 |      143.8% |                    69.5% |

**Key-sorted objects**

| Metric                              | nlohmann (baseline) |  flat | Consumption | Performance / efficiency |  node | Consumption | Performance / efficiency |
| ----------------------------------- | ------------------: | ----: | ----------: | -----------------------: | ----: | ----------: | -----------------------: |
| Compact parse (µs)                  |               37.55 | 31.46 |       83.8% |                   119.4% | 51.88 |      138.2% |                    72.4% |
| Indented parse (µs)                 |               45.62 | 36.94 |       81.0% |                   123.5% | 54.22 |      118.9% |                    84.1% |
| Copy (µs)                           |               15.25 |  6.25 |       41.0% |                   244.0% |  7.99 |       52.4% |                   190.9% |
| Serialize (µs)                      |                5.65 |  7.43 |      131.5% |                    76.0% |  8.38 |      148.3% |                    67.4% |
| Retained compact-parse heap (bytes) |               23568 | 27776 |      117.9% |                    84.9% | 32160 |      136.5% |                    73.3% |
| Parse peak (bytes)                  |               23639 | 27840 |      117.8% |                    84.9% | 56592 |      239.4% |                    41.8% |


## ⚙️ CMake Configuration and Packaging

### 🔧 Important CMake Options

Project builds enable signedness-conversion warnings by default (`-Wsign-conversion`
with GCC/Clang, or C4365 with MSVC). These options are not propagated to consumers
of `libjsonc::libjsonc`.

- `JSONC_BUILD_C_API=ON|OFF`: builds or skips the compiled C API library; defaults to `OFF`.
- `JSONC_BUILD_SHARED_LIBRARY=ON|OFF`: builds the C API as a shared library when enabled; otherwise it is static.
- `JSONC_ENABLE_TEST=ON|OFF`: enables the `libjsonc_example` target and error-handling tests; defaults to `OFF`.
- `JSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON|OFF`: builds the optional nlohmann/json comparison benchmarks; defaults to `OFF`.
- `JSONC_USE_TSL_ORDERED_MAP=ON|OFF`: enables the `tsl::ordered_map` dependency fetched by CMake; defaults to `OFF` and uses the built-in ordered map.
- `JSONC_MAX_PARSE_DEPTH`: initial positive maximum nesting depth for parsed arrays and objects, defaulting to 128. For header-only usage without CMake, define the macro consistently in every translation unit before including the headers. The initial setting for the prebuilt C API is determined when the library is built.

At runtime, use `sculk::jsonc::set_max_parse_depth(depth)` and `get_max_parse_depth()` in C++, or `jsonc_set_max_parse_depth(depth)` and `jsonc_get_max_parse_depth()` in the C API. Zero is rejected without changing the limit; the C API also sets the thread-local diagnostic. Changes apply to subsequent parses in the corresponding library instance. Concurrent reads and writes are safe, and each parse snapshots its limit at the start. Header-only C++ code and a prebuilt C API may reside in different modules: configure each separately rather than relying on shared state.

The limit counts nested arrays and objects; a root container has depth 1 and scalars do not add depth. It applies to parsing and validation, not programmatically constructed values. An excessive limit may exhaust the stack during parsing; serialization, copying, comparison, or destruction of deeply nested values can also exhaust the stack.

Ordered objects store entries contiguously: the TSL backend stores keys and values directly in `tsl::ordered_map`, while the built-in backend uses a vector and a hash index. Both expose const keys and mutable values through entry iterators. Iterators return reference proxies by value, so use `auto&& [key, value]` in range loops. Copying an entry (including `auto [key, value]`) still refers to the object; copy the key and value separately for independent values. Insertion, erasure, assignment, and clearing may invalidate object iterators and entry references; reacquire them after modifying the object.

Flat sorted objects use separate sorted key and value vectors with binary-search lookup. Inserting or erasing an entry can require linear-time shifting and may invalidate iterators and references; if an exception occurs while modifying the vectors, the object storage is cleared.

Node sorted objects use `std::map`. Insertion preserves existing element iterators and references; erasure invalidates only those referring to the erased element. Clearing, destroying, or replacing the object, or modifying nested values, can still invalidate corresponding references. To keep code portable across backends, avoid relying on iterator stability and reacquire iterators after mutations. `reserve` has no effect on node objects, and `key_index` takes linear time. Entry iterators for both sorted backends return reference proxies by value; use `auto&& [key, value]` in range loops.

The CMake targets are:

- `libjsonc::libjsonc`: header-only C++ target.
- `libjsonc::capi`: compiled C API target, available when `JSONC_BUILD_C_API=ON`.

The C API library is named `libjsonc` (for example, `libjsonc.so`, `libjsonc.dylib`, or `libjsonc.dll`). When building it as a shared library, the build creates a zip package in `artifacts` with C headers in `include/sculk/cjsonc`, the link library in `lib`, and the shared binary in `bin`. On Windows, define `JSONC_DLL` when compiling against the shared library and make the DLL available at runtime. On other platforms, the shared library appears in both `lib` and `bin`.

Linux shared-library packaging requires a target-compatible `readelf` (binutils). The package is named `libjsonc-linux-<arch>-glibc-<version>.zip`, where the version is the highest glibc symbol version imported by the library, not the build system's glibc version. The build rejects dependencies outside glibc's shared libraries and loader; libstdc++ and libgcc are linked statically. CI builds and tests Linux packages in a manylinux_2_28 container and rejects versions above glibc 2.28. This symbol version is not a guarantee of compatibility with every distribution or architecture.

The current CI-built x64 package imports glibc symbols up to version 2.26, and the ARM64 package up to 2.25. Image or code changes may alter the imported version, so refer to the package name.

The GitHub Actions Linux artifact name also contains the same glibc version and commit SHA; its downloaded outer archive contains the release package described above.

Pushing a `v*` tag builds these packages for Windows, Linux, and macOS on x64 and ARM64 and publishes them to a GitHub release. The release notes include SHA256 checksums and the matching version's entry in [CHANGELOG.md](CHANGELOG.md), or the `Unreleased` entry if the version is not listed. Update the changelog before tagging.

### Static analysis

Install clang-tidy 21 and configure a test build with the project header filter to analyze the library, headers reached by the build, and C/C++ tests:

```bash
cmake -S . -B build-tidy -DJSONC_BUILD_C_API=ON -DJSONC_ENABLE_TEST=ON \
  '-DCMAKE_CXX_CLANG_TIDY=clang-tidy-21;--header-filter=.*include/sculk/.*' \
  '-DCMAKE_C_CLANG_TIDY=clang-tidy-21;--header-filter=.*include/sculk/.*'
cmake --build build-tidy
```

In VS Code, configure and build using CMake Tools; the workspace settings enable the same header analysis when the configured clang-tidy executable is available. The Linux x64 CI build treats diagnostics as errors for both backends. `misc-no-recursion` is not enabled by default because recursive tree traversal is intentional; add `--checks=misc-no-recursion` to clang-tidy to audit recursion separately. The parsing limit does not bound other operations on programmatically constructed trees.

## 🔗 Use from Another CMake Project

For header-only C++ usage:

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::libjsonc)
```

For the compiled C API library:

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::capi)
```

## 🧾 C++ Example

```cpp
#include <sculk/jsonc/jsonc.hpp>
#include <iostream>

int main() {
	constexpr auto input = R"({
		// value comment
		"value": 42,
		"list": [1, 2, 3]
	})";

	auto result = sculk::jsonc::ordered_jsonc::parse(input, false, false);
#ifdef JSONC_NO_EXCEPTION
	if (!result) {
		std::cerr << "parse failed\n";
		return 1;
	}
	auto doc = *result;
#else
	auto doc = result;
#endif

#ifdef JSONC_USE_EXPECTED
	doc["value"]->get() = 64;
	doc["added"]->get() = sculk::jsonc::ordered_jsonc::array({1, 2, 3, 4});
#else
	doc["value"] = 64;
	doc["added"] = sculk::jsonc::ordered_jsonc::array({1, 2, 3, 4});
#endif

#ifdef JSONC_USE_EXPECTED
	auto output = doc.dump(4, true, false, true);
	if (!output) {
		std::cerr << "serialization failed\n";
		return 1;
	}
	std::cout << *output << '\n';
#elif defined(JSONC_NO_EXCEPTION)
	auto output = doc.try_dump(4, true, false, true);
	if (!output) {
		std::cerr << "serialization failed\n";
		return 1;
	}
	std::cout << *output << '\n';
#else
	std::cout << doc.dump(4, true, false, true) << '\n';
#endif
}
```

## 🔩 C API

The C API is available in `include/sculk/cjsonc/jsonc.h`.
It is implemented in the compiled library target and exposes parsing, querying, mutation, dumping, and memory management helpers for objects, arrays, and scalar values.

Text-copy functions return the required byte count excluding the terminating NUL.
Pass `NULL` and zero to query the size; on success a nonempty output buffer is
NUL-terminated, including when truncated. On exception they return `SIZE_MAX`
without changing the buffer. Creation and parsing return owned
handles; accessor handles are borrowed. Diagnostics are stored per thread and
can be retrieved with `jsonc_get_last_error`.
Invalid UTF-8 in a string, key or emitted comment also returns
`SIZE_MAX` without changing the buffer and sets a diagnostic. Comments are not
ASCII-escaped.

The three dump functions cache one serialized result per thread when the buffer
is missing or too small, allowing a matching retry to avoid serialization.
A complete write releases the cache; call `jsonc_clear_dump_cache` to release
it without retrying. Changing the handle or formatting, or any C API operation
that may modify or destroy data, invalidates the result. Unrelated mutations can
also invalidate it. Concurrent access to the same value still needs caller
synchronization; changes outside the C API cannot be tracked.

The compiled C API uses `JSONC_NO_EXCEPTION` for library-detected errors but
enables C++ exception handling to catch allocation and other exceptions.
Allocation failures report `out of memory`; other exceptions report
`unexpected C++ exception`. On exception, pointer functions return `NULL`,
boolean functions return `false`, numeric functions return zero, and
`jsonc_object_get_type` returns -1; void functions only set the diagnostic.
Errors are sticky: clear them before a call and inspect them afterward when
the return value is ambiguous. Failed mutations may leave partial changes, and
explicit aborts or termination inside `noexcept` functions cannot be caught.

Variant, object, array, and iterator handles are distinct opaque pointer types.
Use the matching handle type and release function; borrowed handles must not be freed.

Typical C API flow:

1. Parse content with `jsonc_parse_content`.
2. Query or mutate values through the object/array helpers.
3. Serialize with `jsonc_variant_dump`, `jsonc_object_dump`, or `jsonc_array_dump`.
4. Release allocated handles with the matching `jsonc_free_*` function.

## 🗂️ Repository Layout

- `include/jsonc`: header-only public C++ library.
- `include/sculk/cjsonc`: public C headers.
- `src`: compiled C API bridge sources.
- `tests`: regression tests and usage examples.
- `artifacts`: packaged shared-library outputs.
- `bin`: copied runtime outputs.

## 📝 Notes

- The C++ API is header-only; building is only required for the C API library and test executable.
- Building the C API library is optional and disabled by default.

## 🤝 Feedback & Contributions

Feedback is very welcome.

- Report bugs, ask questions, or suggest improvements via Issues: https://github.com/SculkCatalystMC/JSONC/issues
- Submit fixes and enhancements via Pull Requests: https://github.com/SculkCatalystMC/JSONC/pulls

For PRs, focused changes with a short explanation are preferred.

## 📄 License

This project is licensed under the Mozilla Public License 2.0 (MPL-2.0).
See the full text in [LICENSE](LICENSE).

Core MPL-2.0 requirements (summary):

- If you modify MPL-covered files and distribute them, those modified files must remain under MPL-2.0.
- You must keep existing copyright and license notices in covered source files.
- If you distribute binaries/executables, you must make the corresponding covered source code available.
- You may combine this project with code under other licenses in a larger work, as long as MPL obligations for covered files are respected.

This summary is for convenience only. The [LICENSE](LICENSE) file is the authoritative legal text.

### Copyright © 2026 SculkCatalystMC. All rights reserved.
