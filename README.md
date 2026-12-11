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

In the pure JSON benchmark, parsing an ordered object with 512 entries and 8-byte keys took 122.76 µs with the built-in backend and 119.20 µs with TSL. The corresponding `nlohmann::ordered_json` measurements were 370.48 µs and 417.11 µs, yielding relative throughput of 301.8% and 349.9%, respectively.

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

- Default exception-based behavior.
- `JSONC_USE_EXPECTED`: returns `std::expected`-based results.
- `JSONC_NO_EXCEPTION` alone: `parse` returns `std::optional`; `dump` returns a string and reported serialization errors abort, while `try_dump` returns `std::optional<std::string>`.

If `JSONC_USE_EXPECTED` is enabled, `JSONC_NO_EXCEPTION` is enabled automatically.

Exception messages (`what()`) and detailed expected errors (`error().message()`)
include the reason for failure. Use `error().code()` to obtain the error category.
The message reference remains valid while the error object is alive and unmodified.
Parse diagnostics also report a zero-based byte
offset and one-based line and column, for example:

```text
jsonc parse error: at line 2, column 6 (byte offset 8): expected ':' after object key; found "="
```

Columns count input bytes, including UTF-8 bytes; a tab counts as one column.
LF, CRLF, and CR are recognized as line breaks. Locations refer to the original
input, including comments and whitespace. Line/column calculation and message
formatting occur only on failure. Nested failures preserve their original reason.
Access errors identify missing keys, indices and collection sizes, or the requested
and actual types. Keys in diagnostics are escaped and limited to 64 input bytes.
Invalid UTF-8 serialization diagnostics distinguish object keys from string values
and report an offset within the offending key or value.
`JSONC_EXPECTED_NO_DETAIL_INFO` retains category-only errors, and optional-mode
parsing retains `std::nullopt`, without constructing diagnostic strings.

With compiler exceptions enabled, allocation failures in allocating C++ operations can propagate as `std::bad_alloc`. The expected and no-exception modes do not guarantee recovery from allocation failure.
When ASCII escaping is enabled, invalid UTF-8 in a string or object key is a
serialization error. In the default mode, `dump` returns `std::string` and
throws `sculk::jsonc::serialization_error`. With `JSONC_USE_EXPECTED`, it returns
`std::expected<std::string, sculk::jsonc::ErrorInfo>` (or
`std::expected<std::string, sculk::jsonc::error_code>` with
`JSONC_EXPECTED_NO_DETAIL_INFO`), reporting `error_code::serialization_error`.
With `JSONC_NO_EXCEPTION` alone, `parse` returns `std::nullopt` on invalid input, and
`try_dump` returns `std::nullopt` for invalid UTF-8 when `ensure_ascii=true`.
An optional `json::validate` check parses and discards a value and requires the
entire input to be consumed; it is not a strict JSON standards validator.
Unlike `validate`, `parse` accepts one value without requiring the whole input
to be consumed. In no-exception mode, prefer `try_dump` when serializing with
`ensure_ascii=true`; `dump` retains its existing behavior and aborts on invalid
UTF-8. If using `dump`, callers must check `value.validate_ascii()` (also
available for objects and arrays) and not mutate the value between validation
and dumping. This checks strings and keys, not comments. Validation and
`try_dump` do not make allocation failures recoverable. This mode does not
require `<expected>`; other C++23 requirements remain.

## 🧰 Build Requirements

- CMake 3.24 or newer.
- A compiler with C++23 support.
- Windows: MSVC or LLVM/Clang with a compatible generator.
- Linux/macOS: Clang is the intended toolchain in the original project settings.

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

The benchmarks cover object construction, parsing, serialization, copying, lookup, iteration, and insertion and erasure at different positions. Ordered backends use hash indexes; sorted objects store keys and values in contiguous arrays. Results are shown below.

**Percentage definitions:** the baseline is 100%; consumption = measured / baseline × 100% (lower is better), and performance = baseline / measured × 100% (higher is better). For time, performance is relative throughput for the same work; for memory, its reciprocal is **memory efficiency**, not execution speed. Percentages are calculated from the displayed values and rounded to one decimal place; short timings with limited precision amplify rounding error.

| Measured / baseline |                        Workload | Baseline | Measured | Consumption | Performance / efficiency |
| ------------------- | ------------------------------: | -------: | -------: | ----------: | -----------------------: |
| TSL / built-in      |            512-entry parse (ns) | 68575.00 | 79443.75 |      115.8% |                    86.3% |
| TSL / built-in      | 512-entry retained heap (bytes) |   122318 |   104966 |       85.8% |                   116.5% |
| Built-in / nlohmann |            512-entry parse (µs) |   370.48 |   122.76 |       33.1% |                   301.8% |
| TSL / nlohmann      |            512-entry parse (µs) |   417.11 |   119.20 |       28.6% |                   349.9% |
| Built-in / nlohmann |               Nested parse (µs) |    49.49 |    95.55 |      193.1% |                    51.8% |
| TSL / nlohmann      |               Nested parse (µs) |    47.57 |    31.86 |       67.0% |                   149.3% |
| Built-in / nlohmann |    Nested retained heap (bytes) |    14448 |    55552 |      384.5% |                    26.0% |
| TSL / nlohmann      |    Nested retained heap (bytes) |    14448 |    43591 |      301.7% |                    33.1% |

The 512-entry cases use 8-byte keys. Each nlohmann comparison uses the nlohmann measurement from the same run as its baseline.

The library comparison uses **pure JSON types without comment storage**, with floating-point text precision preservation disabled.

### Analysis

- **Object storage:** Ordered objects use hash indexes. The built-in backend stores keys in the index and caches index positions in entries, avoiding repeated hashing of subsequent keys during erasure. Sorted objects store keys and values in separate contiguous arrays and skip binary search when appending a greater key.
- **Capacity and position:** `object.reserve(count)` prepares space for entries and may invalidate iterators and entry references. Front mutations move more sorted entries, while ordered insertions always append. The single-operation table below compares copied and reserved objects.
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

Measured on 2026-12-10 with Windows 11 x64 (build 26300), Intel Core i7-14700HX, MSVC 19.50.35721, Release `/O2`, and tsl::ordered_map v1.2.0. Built-in is the baseline; TSL is measured.

**8-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              152.81 |  120.85 |       79.1% |                   126.4% |
| Hit (ns/entry)                     |                6.10 |    7.37 |      120.8% |                    82.8% |
| Miss (ns/entry)                    |                4.13 |    7.01 |      169.7% |                    58.9% |
| Update (ns/entry)                  |               10.58 |   20.02 |      189.2% |                    52.8% |
| Erase in order (ns/entry)          |               40.09 |   59.77 |      149.1% |                    67.1% |
| Erase shuffled (ns/entry)          |               32.49 |   46.29 |      142.5% |                    70.2% |
| Iterate (ns/entry)                 |                0.32 |    0.32 |      100.0% |                   100.0% |
| Serialize (ns/object)              |              581.25 |  656.25 |      112.9% |                    88.6% |
| Parse (ns/object)                  |             2337.50 | 1825.00 |       78.1% |                   128.1% |
| Retained construction heap (bytes) |                4256 |    2840 |       66.7% |                   149.9% |
| Construction peak (bytes)          |                5704 |    4608 |       80.8% |                   123.8% |

**8-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |      TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              104.96 |    92.31 |       87.9% |                   113.7% |
| Hit (ns/entry)                     |               10.57 |    14.48 |      137.0% |                    73.0% |
| Miss (ns/entry)                    |                8.31 |     5.18 |       62.3% |                   160.4% |
| Update (ns/entry)                  |               16.32 |    26.45 |      162.1% |                    61.7% |
| Erase in order (ns/entry)          |              628.29 |  1527.65 |      243.1% |                    41.1% |
| Erase shuffled (ns/entry)          |              319.32 |  2125.63 |      665.7% |                    15.0% |
| Iterate (ns/entry)                 |                0.59 |     0.33 |       55.9% |                   178.8% |
| Serialize (ns/object)              |            13987.50 | 13543.75 |       96.8% |                   103.3% |
| Parse (ns/object)                  |            68575.00 | 79443.75 |      115.8% |                    86.3% |
| Retained construction heap (bytes) |              122318 |   104966 |       85.8% |                   116.5% |
| Construction peak (bytes)          |              177165 |   169469 |       95.7% |                   104.5% |

**8-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |               79.37 |    102.94 |      129.7% |                    77.1% |
| Hit (ns/entry)                     |               16.43 |     15.09 |       91.8% |                   108.9% |
| Miss (ns/entry)                    |               11.33 |      8.83 |       77.9% |                   128.3% |
| Update (ns/entry)                  |               20.76 |     29.62 |      142.7% |                    70.1% |
| Erase in order (ns/entry)          |             2881.11 |   5856.92 |      203.3% |                    49.2% |
| Erase shuffled (ns/entry)          |             1417.30 |  10133.95 |      715.0% |                    14.0% |
| Iterate (ns/entry)                 |                0.61 |      0.39 |       63.9% |                   156.4% |
| Serialize (ns/object)              |            55293.75 |  67931.25 |      122.9% |                    81.4% |
| Parse (ns/object)                  |           269375.00 | 274725.00 |      102.0% |                    98.1% |
| Retained construction heap (bytes) |              435350 |    358974 |       82.5% |                   121.3% |
| Construction peak (bytes)          |              602181 |    576477 |       95.7% |                   104.5% |

**128-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              312.28 |  334.03 |      107.0% |                    93.5% |
| Hit (ns/entry)                     |               86.49 |  116.49 |      134.7% |                    74.2% |
| Miss (ns/entry)                    |               84.00 |   96.13 |      114.4% |                    87.4% |
| Update (ns/entry)                  |               85.97 |  138.06 |      160.6% |                    62.3% |
| Erase in order (ns/entry)          |              324.05 |  313.48 |       96.7% |                   103.4% |
| Erase shuffled (ns/entry)          |              316.01 |  280.30 |       88.7% |                   112.7% |
| Iterate (ns/entry)                 |                0.32 |    0.38 |      118.8% |                    84.2% |
| Serialize (ns/object)              |             2331.25 | 2506.25 |      107.5% |                    93.0% |
| Parse (ns/object)                  |             5650.00 | 7262.50 |      128.5% |                    77.8% |
| Retained construction heap (bytes) |                6560 |    5144 |       78.4% |                   127.5% |
| Construction peak (bytes)          |                7720 |    6624 |       85.8% |                   116.5% |

**128-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              332.29 |    352.41 |      106.1% |                    94.3% |
| Hit (ns/entry)                     |              106.16 |    108.67 |      102.4% |                    97.7% |
| Miss (ns/entry)                    |              101.15 |    113.96 |      112.7% |                    88.8% |
| Update (ns/entry)                  |              111.78 |    136.37 |      122.0% |                    82.0% |
| Erase in order (ns/entry)          |              914.54 |   1951.70 |      213.4% |                    46.9% |
| Erase shuffled (ns/entry)          |              628.91 |   2408.33 |      382.9% |                    26.1% |
| Iterate (ns/entry)                 |                0.62 |      0.33 |       53.2% |                   187.9% |
| Serialize (ns/object)              |            65968.75 |  68750.00 |      104.2% |                    96.0% |
| Parse (ns/object)                  |           181243.75 | 172525.00 |       95.2% |                   105.1% |
| Retained construction heap (bytes) |              196046 |    178694 |       91.1% |                   109.7% |
| Construction peak (bytes)          |              245565 |    237869 |       96.9% |                   103.2% |

**128-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              360.35 |    336.46 |       93.4% |                   107.1% |
| Hit (ns/entry)                     |              117.94 |    107.44 |       91.1% |                   109.8% |
| Miss (ns/entry)                    |              112.18 |    112.47 |      100.3% |                    99.7% |
| Update (ns/entry)                  |              121.92 |    137.22 |      112.5% |                    88.9% |
| Erase in order (ns/entry)          |             3145.62 |   6321.49 |      201.0% |                    49.8% |
| Erase shuffled (ns/entry)          |             1741.31 |  10043.53 |      576.8% |                    17.3% |
| Iterate (ns/entry)                 |                0.60 |      0.43 |       71.7% |                   139.5% |
| Serialize (ns/object)              |           267487.50 | 274968.75 |      102.8% |                    97.3% |
| Parse (ns/object)                  |           843743.75 | 757362.50 |       89.8% |                   111.4% |
| Retained construction heap (bytes) |              730262 |    653886 |       89.5% |                   111.7% |
| Construction peak (bytes)          |              832581 |    806877 |       96.9% |                   103.2% |


#### Capacity and operation position

The following built-in-backend medians use 512 entries and 8-byte keys (ns/op). The copy group operates on copied objects; the reserved group calls `reserve(513)` before timing. Sorted insertions use keys at the front, middle, and back; ordered insertions always append, and erasure positions follow insertion order.

| Operation (ns/op) | Sorted: copy | Sorted: reserved | Reserved / copy | Ordered: copy | Ordered: reserved | Reserved / copy |
| ----------------- | -----------: | ---------------: | --------------: | ------------: | ----------------: | --------------: |
| Insert front key  |      3476.56 |          1381.25 |           39.7% |      16003.12 |             65.62 |            0.4% |
| Insert middle key |      3468.75 |           710.94 |           20.5% |      15090.62 |             67.19 |            0.4% |
| Insert back key   |      3679.69 |            28.12 |            0.8% |      13581.25 |             89.06 |            0.7% |
| Erase front       |      1317.19 |          1307.81 |           99.3% |       2695.31 |           2425.00 |           90.0% |
| Erase middle      |       692.19 |           690.62 |           99.8% |       1593.75 |           1235.94 |           77.5% |
| Erase back        |        56.25 |            56.25 |          100.0% |         75.00 |             85.94 |          114.6% |

The object itself occupies 88 bytes in either build, excluded from heap counts. Iteration is a batch-loop average.

### Pure JSON Comparison with nlohmann/json

This optional benchmark downloads nlohmann/json v3.11.3 and compares identical
inputs and ordering: `ordered_json` with `nlohmann::ordered_json`, and
key-sorted `json` with `nlohmann::json`. Both use pure JSON types without comment storage.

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
Construction, parsing, serialization, and copying are per object and include
result destruction. Lookup, update, and iteration are full sweeps: existing-key
lookup checks each existing key using `contains`, while missing-key lookup checks
keys with their first character changed to `m`. Update changes every existing
value, and iteration reads key length, final character,
and integer value. Single insertion and erasure are averaged over 64 separately
prepared copies; copying and destruction are outside the timed region. The
inserted key appends `a` to the middle key: ordered objects append the entry,
while sorted objects insert it after the middle key. Erasure removes the middle key.
Memory counts requested `new` bytes during parsing above a baseline excluding
input text. The timing executable does not track allocations.

The nlohmann/json version is v3.11.3. Each group uses its own nlohmann measurement as baseline. Consumption and performance percentages are shown in separate columns; for memory, performance means memory efficiency.

#### Ordered objects: each backend versus nlohmann

**8-byte keys, 16 entries**

| Metric                         | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |  TSL | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ---: | ----------: | -----------------------: |
| Construct (µs)                 |                1.76 |     1.67 |       94.9% |                   105.4% |                2.08 | 1.62 |       77.9% |                   128.4% |
| Parse (µs)                     |                2.82 |     2.11 |       74.8% |                   133.6% |                3.26 | 2.08 |       63.8% |                   156.7% |
| Serialize (µs)                 |                1.16 |     0.74 |       63.8% |                   156.8% |                1.05 | 0.83 |       79.0% |                   126.5% |
| Copy (µs)                      |                0.32 |     0.79 |      246.9% |                    40.5% |                0.37 | 0.24 |       64.9% |                   154.2% |
| Insert (ns/op)                 |                 298 |      337 |      113.1% |                    88.4% |                 331 |  515 |      155.6% |                    64.3% |
| Erase (ns/op)                  |                  76 |       51 |       67.1% |                   149.0% |                  84 |   89 |      106.0% |                    94.4% |
| Existing-key lookup sweep (µs) |                0.41 |     0.12 |       29.3% |                   341.7% |                0.49 | 0.17 |       34.7% |                   288.2% |
| Missing-key lookup sweep (µs)  |                0.72 |     0.10 |       13.9% |                   720.0% |                0.80 | 0.14 |       17.5% |                   571.4% |
| Update sweep (µs)              |                0.69 |     0.18 |       26.1% |                   383.3% |                0.77 | 0.49 |       63.6% |                   157.1% |
| Iterate sweep (ns)             |                  53 |       24 |       45.3% |                   220.8% |                  62 |   35 |       56.5% |                   177.1% |
| Retained parse heap (bytes)    |                 944 |     4256 |      450.8% |                    22.2% |                 944 | 2840 |      300.8% |                    33.2% |
| Parse peak (bytes)             |                1593 |     5704 |      358.1% |                    27.9% |                1593 | 4608 |      289.3% |                    34.6% |

**8-byte keys, 512 entries**

| Metric                         | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Construct (µs)                 |              327.94 |    88.99 |       27.1% |                   368.5% |              309.23 | 106.36 |       34.4% |                   290.7% |
| Parse (µs)                     |              370.48 |   122.76 |       33.1% |                   301.8% |              417.11 | 119.20 |       28.6% |                   349.9% |
| Serialize (µs)                 |               18.93 |    13.03 |       68.8% |                   145.3% |               19.18 |  13.41 |       69.9% |                   143.0% |
| Copy (µs)                      |                5.41 |    30.29 |      559.9% |                    17.9% |                5.56 |   9.62 |      173.0% |                    57.8% |
| Insert (ns/op)                 |                5843 |    16554 |      283.3% |                    35.3% |                6343 |  10568 |      166.6% |                    60.0% |
| Erase (ns/op)                  |                1342 |     2123 |      158.2% |                    63.2% |                2028 |   2585 |      127.5% |                    78.5% |
| Existing-key lookup sweep (µs) |              279.44 |     5.08 |        1.8% |                  5500.8% |              315.46 |   5.47 |        1.7% |                  5767.1% |
| Missing-key lookup sweep (µs)  |              571.38 |     5.03 |        0.9% |                 11359.4% |              609.38 |   3.49 |        0.6% |                 17460.7% |
| Update sweep (µs)              |              288.91 |     8.01 |        2.8% |                  3606.9% |              315.81 |  13.03 |        4.1% |                  2423.7% |
| Iterate sweep (ns)             |                1126 |      787 |       69.9% |                   143.1% |                1200 |    548 |       45.7% |                   219.0% |
| Retained parse heap (bytes)    |               34199 |   122318 |      357.7% |                    28.0% |               34199 | 104966 |      306.9% |                    32.6% |
| Parse peak (bytes)             |               57015 |   177165 |      310.7% |                    32.2% |               57015 | 169469 |      297.2% |                    33.6% |

**8-byte keys, 2048 entries**

| Metric                         | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Construct (µs)                 |             4469.10 |   146.85 |        3.3% |                  3043.3% |             5102.55 | 117.70 |        2.3% |                  4335.2% |
| Parse (µs)                     |             4670.85 |   244.30 |        5.2% |                  1911.9% |             5994.95 | 218.75 |        3.6% |                  2740.5% |
| Serialize (µs)                 |               69.55 |    46.90 |       67.4% |                   148.3% |               79.75 |  60.00 |       75.2% |                   132.9% |
| Copy (µs)                      |               25.80 |    98.90 |      383.3% |                    26.1% |               25.20 |  19.50 |       77.4% |                   129.2% |
| Insert (ns/op)                 |               18110 |    72628 |      401.0% |                    24.9% |               25221 |  40648 |      161.2% |                    62.0% |
| Erase (ns/op)                  |                7025 |     8892 |      126.6% |                    79.0% |                7093 |  10682 |      150.6% |                    66.4% |
| Existing-key lookup sweep (µs) |             4377.55 |    21.60 |        0.5% |                 20266.4% |             5002.10 |  21.55 |        0.4% |                 23211.6% |
| Missing-key lookup sweep (µs)  |             9034.70 |    20.10 |        0.2% |                 44948.8% |             9614.70 |  16.75 |        0.2% |                 57401.2% |
| Update sweep (µs)              |             4800.20 |    30.90 |        0.6% |                 15534.6% |             4410.50 |  54.30 |        1.2% |                  8122.5% |
| Iterate sweep (ns)             |                4751 |     2662 |       56.0% |                   178.5% |                4453 |   2365 |       53.1% |                   188.3% |
| Retained parse heap (bytes)    |              115175 |   435350 |      378.0% |                    26.5% |              115175 | 358974 |      311.7% |                    32.1% |
| Parse peak (bytes)             |              191991 |   602181 |      313.7% |                    31.9% |              191991 | 576477 |      300.3% |                    33.3% |

**128-byte keys, 16 entries**

| Metric                         | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |  TSL | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ---: | ----------: | -----------------------: |
| Construct (µs)                 |                3.50 |     5.39 |      154.0% |                    64.9% |                3.72 | 4.96 |      133.3% |                    75.0% |
| Parse (µs)                     |                8.57 |     6.05 |       70.6% |                   141.7% |               10.11 | 5.65 |       55.9% |                   178.9% |
| Serialize (µs)                 |                4.21 |     2.13 |       50.6% |                   197.7% |                4.75 | 2.32 |       48.8% |                   204.7% |
| Copy (µs)                      |                0.85 |     4.03 |      474.1% |                    21.1% |                0.93 | 0.81 |       87.1% |                   114.8% |
| Insert (ns/op)                 |                 792 |      843 |      106.4% |                    94.0% |                 820 |  850 |      103.7% |                    96.5% |
| Erase (ns/op)                  |                 290 |      328 |      113.1% |                    88.4% |                 301 |  296 |       98.3% |                   101.7% |
| Existing-key lookup sweep (µs) |                0.67 |     1.29 |      192.5% |                    51.9% |                0.68 | 1.47 |      216.2% |                    46.3% |
| Missing-key lookup sweep (µs)  |                0.66 |     1.28 |      193.9% |                    51.6% |                0.67 | 1.45 |      216.4% |                    46.2% |
| Update sweep (µs)              |                1.43 |     1.45 |      101.4% |                    98.6% |                1.52 | 2.07 |      136.2% |                    73.4% |
| Iterate sweep (ns)             |                  53 |       24 |       45.3% |                   220.8% |                  61 |   26 |       42.6% |                   234.6% |
| Retained parse heap (bytes)    |                3248 |     6560 |      202.0% |                    49.5% |                3248 | 5144 |      158.4% |                    63.1% |
| Parse peak (bytes)             |                5767 |     7720 |      133.9% |                    74.7% |                5767 | 6624 |      114.9% |                    87.1% |

**128-byte keys, 512 entries**

| Metric                         | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Construct (µs)                 |              617.36 |   149.79 |       24.3% |                   412.2% |              730.88 | 162.88 |       22.3% |                   448.7% |
| Parse (µs)                     |              765.67 |   175.55 |       22.9% |                   436.2% |              806.02 | 168.69 |       20.9% |                   477.8% |
| Serialize (µs)                 |              135.55 |    56.51 |       41.7% |                   239.9% |              140.04 |  58.24 |       41.6% |                   240.5% |
| Copy (µs)                      |               19.93 |   134.88 |      676.8% |                    14.8% |               21.40 |  22.39 |      104.6% |                    95.6% |
| Insert (ns/op)                 |               23937 |    62493 |      261.1% |                    38.3% |               26151 |  13535 |       51.8% |                   193.2% |
| Erase (ns/op)                  |                8460 |     2220 |       26.2% |                   381.1% |               11314 |   2989 |       26.4% |                   378.5% |
| Existing-key lookup sweep (µs) |              525.90 |    49.19 |        9.4% |                  1069.1% |              525.64 |  53.86 |       10.2% |                   975.9% |
| Missing-key lookup sweep (µs)  |              502.51 |    45.35 |        9.0% |                  1108.1% |              502.00 |  49.17 |        9.8% |                  1020.9% |
| Update sweep (µs)              |              579.41 |    53.25 |        9.2% |                  1088.1% |              595.73 |  68.58 |       11.5% |                   868.7% |
| Iterate sweep (ns)             |                1128 |      804 |       71.3% |                   140.3% |                1253 |    681 |       54.3% |                   184.0% |
| Retained parse heap (bytes)    |              107927 |   196046 |      181.6% |                    55.1% |              107927 | 178694 |      165.6% |                    60.4% |
| Parse peak (bytes)             |              193957 |   245565 |      126.6% |                    79.0% |              193957 | 237869 |      122.6% |                    81.5% |

**128-byte keys, 2048 entries**

| Metric                         | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Construct (µs)                 |             9755.95 |   814.35 |        8.3% |                  1198.0% |             9267.55 | 609.45 |        6.6% |                  1520.6% |
| Parse (µs)                     |            10503.90 |   820.10 |        7.8% |                  1280.8% |             9418.05 | 650.40 |        6.9% |                  1448.0% |
| Serialize (µs)                 |              601.65 |   248.30 |       41.3% |                   242.3% |              497.00 | 239.15 |       48.1% |                   207.8% |
| Copy (µs)                      |               93.80 |   591.20 |      630.3% |                    15.9% |               78.95 |  80.80 |      102.3% |                    97.7% |
| Insert (ns/op)                 |              128426 |   255804 |      199.2% |                    50.2% |              112195 |  65348 |       58.2% |                   171.7% |
| Erase (ns/op)                  |               49082 |    12781 |       26.0% |                   384.0% |               49156 |  13307 |       27.1% |                   369.4% |
| Existing-key lookup sweep (µs) |             9621.00 |   200.05 |        2.1% |                  4809.3% |             8932.35 | 208.00 |        2.3% |                  4294.4% |
| Missing-key lookup sweep (µs)  |             9807.40 |   185.20 |        1.9% |                  5295.6% |             8812.25 | 206.70 |        2.3% |                  4263.3% |
| Update sweep (µs)              |             9047.75 |   223.05 |        2.5% |                  4056.4% |             9443.30 | 293.05 |        3.1% |                  3222.4% |
| Iterate sweep (ns)             |                4535 |     3223 |       71.1% |                   140.7% |                4976 |   2682 |       53.9% |                   185.5% |
| Retained parse heap (bytes)    |              410087 |   730262 |      178.1% |                    56.2% |              410087 | 653886 |      159.5% |                    62.7% |
| Parse peak (bytes)             |              652933 |   832581 |      127.5% |                    78.4% |              652933 | 806877 |      123.6% |                    80.9% |


#### Key-sorted objects

Sorted objects do not use the ordered-map backend, so only the built-in build is shown.

**8-byte keys, 16 entries**

| Metric                         | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)                 |                1.06 |     1.43 |      134.9% |                    74.1% |
| Parse (µs)                     |                2.75 |     1.76 |       64.0% |                   156.2% |
| Serialize (µs)                 |                0.83 |     0.53 |       63.9% |                   156.6% |
| Copy (µs)                      |                0.73 |     0.21 |       28.8% |                   347.6% |
| Insert (ns/op)                 |                  57 |      334 |      586.0% |                    17.1% |
| Erase (ns/op)                  |                  70 |       28 |       40.0% |                   250.0% |
| Existing-key lookup sweep (µs) |                0.38 |     0.33 |       86.8% |                   115.2% |
| Missing-key lookup sweep (µs)  |                0.26 |     0.27 |      103.8% |                    96.3% |
| Update sweep (µs)              |                0.49 |     0.44 |       89.8% |                   111.4% |
| Iterate sweep (ns)             |                 101 |       24 |       23.8% |                   420.8% |
| Retained parse heap (bytes)    |                1376 |     1824 |      132.6% |                    75.4% |
| Parse peak (bytes)             |                1401 |     2656 |      189.6% |                    52.7% |

**8-byte keys, 512 entries**

| Metric                         | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)                 |               64.90 |   130.80 |      201.5% |                    49.6% |
| Parse (µs)                     |               96.44 |    43.75 |       45.4% |                   220.4% |
| Serialize (µs)                 |               19.68 |    12.97 |       65.9% |                   151.7% |
| Copy (µs)                      |               22.07 |     2.99 |       13.5% |                   738.1% |
| Insert (ns/op)                 |                 767 |     7295 |      951.1% |                    10.5% |
| Erase (ns/op)                  |                 373 |     1510 |      404.8% |                    24.7% |
| Existing-key lookup sweep (µs) |               28.50 |    27.81 |       97.6% |                   102.5% |
| Missing-key lookup sweep (µs)  |               21.93 |    16.77 |       76.5% |                   130.8% |
| Update sweep (µs)              |               33.58 |    29.59 |       88.1% |                   113.5% |
| Iterate sweep (ns)             |                3485 |      498 |       14.3% |                   699.8% |
| Retained parse heap (bytes)    |               41056 |    68334 |      166.4% |                    60.1% |
| Parse peak (bytes)             |               41081 |    98709 |      240.3% |                    41.6% |

**8-byte keys, 2048 entries**

| Metric                         | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)                 |              343.45 |  3010.55 |      876.6% |                    11.4% |
| Parse (µs)                     |              527.90 |   204.45 |       38.7% |                   258.2% |
| Serialize (µs)                 |               86.80 |    53.45 |       61.6% |                   162.4% |
| Copy (µs)                      |              107.00 |    13.65 |       12.8% |                   783.9% |
| Insert (ns/op)                 |                 603 |    34131 |     5660.2% |                     1.8% |
| Erase (ns/op)                  |                 739 |    11206 |     1516.4% |                     6.6% |
| Existing-key lookup sweep (µs) |              155.40 |   127.00 |       81.7% |                   122.4% |
| Missing-key lookup sweep (µs)  |              110.15 |    77.05 |       70.0% |                   143.0% |
| Update sweep (µs)              |              172.55 |   152.70 |       88.5% |                   113.0% |
| Iterate sweep (ns)             |               14771 |     2429 |       16.4% |                   608.1% |
| Retained parse heap (bytes)    |              163936 |   230286 |      140.5% |                    71.2% |
| Parse peak (bytes)             |              163961 |   332661 |      202.9% |                    49.3% |

**128-byte keys, 16 entries**

| Metric                         | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)                 |                1.57 |     1.70 |      108.3% |                    92.4% |
| Parse (µs)                     |                6.67 |     2.35 |       35.2% |                   283.8% |
| Serialize (µs)                 |                4.31 |     1.89 |       43.9% |                   228.0% |
| Copy (µs)                      |                1.12 |     0.50 |       44.6% |                   224.0% |
| Insert (ns/op)                 |                  90 |      396 |      440.0% |                    22.7% |
| Erase (ns/op)                  |                  98 |       50 |       51.0% |                   196.0% |
| Existing-key lookup sweep (µs) |                0.57 |     0.46 |       80.7% |                   123.9% |
| Missing-key lookup sweep (µs)  |                0.26 |     0.23 |       88.5% |                   113.0% |
| Update sweep (µs)              |                1.01 |     0.60 |       59.4% |                   168.3% |
| Iterate sweep (ns)             |                 102 |       25 |       24.5% |                   408.0% |
| Retained parse heap (bytes)    |                3680 |     4128 |      112.2% |                    89.1% |
| Parse peak (bytes)             |                3991 |     4672 |      117.1% |                    85.4% |

**128-byte keys, 512 entries**

| Metric                         | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)                 |               90.59 |   156.60 |      172.9% |                    57.8% |
| Parse (µs)                     |              219.38 |    62.23 |       28.4% |                   352.5% |
| Serialize (µs)                 |              129.90 |    55.08 |       42.4% |                   235.8% |
| Copy (µs)                      |               45.05 |    17.80 |       39.5% |                   253.1% |
| Insert (ns/op)                 |                 467 |     8317 |     1780.9% |                     5.6% |
| Erase (ns/op)                  |                 389 |     1606 |      412.9% |                    24.2% |
| Existing-key lookup sweep (µs) |               39.44 |    37.33 |       94.7% |                   105.7% |
| Missing-key lookup sweep (µs)  |               18.77 |    15.70 |       83.6% |                   119.6% |
| Update sweep (µs)              |               73.51 |    41.84 |       56.9% |                   175.7% |
| Iterate sweep (ns)             |                3546 |      676 |       19.1% |                   524.6% |
| Retained parse heap (bytes)    |              114784 |   142062 |      123.8% |                    80.8% |
| Parse peak (bytes)             |              115095 |   167109 |      145.2% |                    68.9% |

**128-byte keys, 2048 entries**

| Metric                         | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ------------------------------ | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)                 |              483.00 |  3043.75 |      630.2% |                    15.9% |
| Parse (µs)                     |             1031.40 |   247.05 |       24.0% |                   417.5% |
| Serialize (µs)                 |              543.50 |   235.75 |       43.4% |                   230.5% |
| Copy (µs)                      |              188.30 |    71.40 |       37.9% |                   263.7% |
| Insert (ns/op)                 |                1123 |    35029 |     3119.2% |                     3.2% |
| Erase (ns/op)                  |                1442 |    11960 |      829.4% |                    12.1% |
| Existing-key lookup sweep (µs) |              228.10 |   190.85 |       83.7% |                   119.5% |
| Missing-key lookup sweep (µs)  |              106.75 |    80.65 |       75.6% |                   132.4% |
| Update sweep (µs)              |              313.65 |   235.30 |       75.0% |                   133.3% |
| Iterate sweep (ns)             |               14360 |     2820 |       19.6% |                   509.2% |
| Retained parse heap (bytes)    |              458848 |   525198 |      114.5% |                    87.4% |
| Parse peak (bytes)             |              459159 |   563061 |      122.6% |                    81.5% |


#### Nested data

The nested workload contains an array of 32 records, including nested objects, arrays, strings, booleans, null, integers, and floats.

**Ordered objects**

| Metric                              | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |   TSL | Consumption | Performance / efficiency |
| ----------------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ----: | ----------: | -----------------------: |
| Compact parse (µs)                  |               49.49 |    95.55 |      193.1% |                    51.8% |               47.57 | 31.86 |       67.0% |                   149.3% |
| Indented parse (µs)                 |               56.99 |    93.15 |      163.4% |                    61.2% |               59.50 | 35.61 |       59.8% |                   167.1% |
| Copy (µs)                           |               11.80 |    13.19 |      111.8% |                    89.5% |               12.46 |  7.00 |       56.2% |                   178.0% |
| Serialize (µs)                      |                6.70 |     8.23 |      122.8% |                    81.4% |                6.14 |  7.88 |      128.3% |                    77.9% |
| Retained compact-parse heap (bytes) |               14448 |    55552 |      384.5% |                    26.0% |               14448 | 43591 |      301.7% |                    33.1% |
| Parse peak (bytes)                  |               30407 |   111623 |      367.1% |                    27.2% |               30407 | 43727 |      143.8% |                    69.5% |

**Key-sorted objects**

| Metric                              | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ----------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Compact parse (µs)                  |               38.11 |    32.51 |       85.3% |                   117.2% |
| Indented parse (µs)                 |               47.54 |    36.52 |       76.8% |                   130.2% |
| Copy (µs)                           |               18.27 |     6.81 |       37.3% |                   268.3% |
| Serialize (µs)                      |                6.17 |     9.29 |      150.6% |                    66.4% |
| Retained compact-parse heap (bytes) |               23568 |    27776 |      117.9% |                    84.9% |
| Parse peak (bytes)                  |               23639 |    27840 |      117.8% |                    84.9% |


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

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
	if (!doc.validate_ascii()) {
		std::cerr << "invalid UTF-8\n";
		return 1;
	}
#endif
#ifdef JSONC_USE_EXPECTED
	auto output = doc.dump(4, true, false, true);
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
With ASCII escaping enabled, invalid UTF-8 in a string or key also returns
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
