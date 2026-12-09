# Header-Only JSONC Library for Modern C++

<p align="center">
	<a href="./README.md"><img alt="English" src="https://img.shields.io/badge/Language-English-1f6feb"></a>
	<a href="./README.zh.md"><img alt="Simplified Chinese" src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-0f766e"></a>
</p>

libjsonc is a C++23 JSON with Comments library.
The C++ API is header-only, while the repository also provides optional compiled static or shared libraries for the C API.
The repository uses CMake build system.

The library primarily targets configuration files and applications that read, edit, and save JSONC, balancing extensibility, ease of use, and performance. In addition to standard JSON, the JSONC variants can preserve and edit comments. Large integers and some high-precision floating-point values can be preserved as text, but this is not an arbitrary-precision arithmetic library. The header-only C++ API supports exceptions, `std::expected`, or no-exception parsing, and offers built-in and optional TSL ordered-object backends. A compiled C API is also available for C and mixed-language projects.

If maximum pure-data throughput is the priority, evaluate other specialized high-performance libraries for your needs; this library remains a competitive high-performance choice for some workloads. See the benchmarks below for results and limitations.

For example, in the pure JSON benchmark, parsing an ordered object with 512 entries and 8-byte keys took 228.74 µs with the built-in backend and 176.81 µs with TSL, respectively 155.6% and 232.8% of the `nlohmann::ordered_json` throughput measured in the corresponding runs. This comparison does not store comments and disables floating-point text precision preservation; results for other inputs and memory usage may differ.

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

The main C++ entry points are defined in `include/jsonc/jsonc.hpp`:

- `sculk::jsonc::json`: unordered JSON without comment support.
- `sculk::jsonc::ordered_json`: ordered JSON without comment support.
- `sculk::jsonc::jsonc`: unordered JSONC with comment support.
- `sculk::jsonc::ordered_jsonc`: ordered JSONC with comment support.

Use the JSONC variants when you need to preserve or edit comments.

## 🛡️ Error Handling

The library supports three error-handling styles:

- Default exception-based behavior.
- `JSONC_USE_EXPECTED`: returns `std::expected`-based results.
- `JSONC_NO_EXCEPTION` alone: `parse` returns `std::optional`; `dump` returns a string and reported serialization errors abort, while `try_dump` returns `std::optional<std::string>`.

If `JSONC_USE_EXPECTED` is enabled, `JSONC_NO_EXCEPTION` is enabled automatically.

With compiler exceptions enabled, allocation failures in allocating C++ operations can propagate as `std::bad_alloc`. The expected and no-exception modes do not guarantee recovery from allocation failure.
When ASCII escaping is enabled, invalid UTF-8 in a string or object key is a
serialization error. In the default mode, `dump` returns `std::string` and
throws `detail::serialization_error`. With `JSONC_USE_EXPECTED`, it returns
`std::expected<std::string, detail::ErrorInfo>` (or
`std::expected<std::string, detail::error_code>` with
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

### 🧱 Header-Only Target Only

```bash
cmake -S . -B build-header -DJSONC_BUILD_C_API=OFF -DJSONC_ENABLE_TEST=OFF
```

### 🧪 Build the Test Executable

```bash
cmake -S . -B build-test -DJSONC_BUILD_C_API=OFF -DJSONC_ENABLE_TEST=ON
cmake --build build-test --config Release
ctest --test-dir build-test -C Release --output-on-failure
```

## ⚡ Benchmarks

### Overall Results

This library targets configuration files, balancing JSONC extensions such as comments, number-text preservation, multiple error-handling modes, a C API, and performance. It is not an arbitrary-precision arithmetic library and does not optimize solely for pure-data throughput. The measured performance is competitive: some ordered-object workloads are substantially faster than `nlohmann::ordered_json`, but small objects and nested data do not always win and memory use can be higher.

**Percentage definitions:** the baseline is 100%; consumption = measured / baseline × 100% (lower is better), and performance = baseline / measured × 100% (higher is better). For time, performance is relative throughput for the same work; for memory, its reciprocal is **memory efficiency**, not execution speed. Percentages are calculated from the displayed values and rounded to one decimal place; short timings with limited precision amplify rounding error.

| Measured / baseline |                        Workload |  Baseline | Measured | Consumption | Performance / efficiency |
| ------------------- | ------------------------------: | --------: | -------: | ----------: | -----------------------: |
| TSL / built-in      |            512-entry parse (ns) | 114325.00 | 82993.75 |       72.6% |                   137.8% |
| TSL / built-in      | 512-entry retained heap (bytes) |    184284 |   155556 |       84.4% |                   118.5% |
| Built-in / nlohmann |            512-entry parse (µs) |    356.56 |   244.46 |       68.6% |                   145.9% |
| TSL / nlohmann      |            512-entry parse (µs) |    439.18 |   159.38 |       36.3% |                   275.6% |
| Built-in / nlohmann |               Nested parse (µs) |     47.17 |   213.16 |      451.9% |                    22.1% |
| TSL / nlohmann      |               Nested parse (µs) |     45.53 |   107.03 |      235.1% |                    42.5% |
| Built-in / nlohmann |    Nested retained heap (bytes) |     14448 |    77575 |      536.9% |                    18.6% |
| TSL / nlohmann      |    Nested retained heap (bytes) |     14448 |    59095 |      409.0% |                    24.4% |

These are representative measured ordered-object cases, not an aggregate score across workloads; the 512-entry cases use 8-byte keys. Each nlohmann comparison uses the nlohmann measurement from the same run as its baseline.

**Choosing a library:** consider libjsonc when JSONC comment preservation, number-text preservation, configurable error handling, or a C interface matters. Both backends did well for frequent lookup in larger ordered objects, and TSL used less construction memory in most measured cases. If you only need standard JSON and prioritize memory use or parsing and serialization speed, evaluate other libraries. For very high pure-data throughput, evaluate specialized high-performance parsers. Benchmark your own inputs and platform before choosing.

The library comparison uses **pure JSON types without comment storage**, with floating-point text precision preservation disabled. It does not measure the cost of JSONC comments or high-precision number handling.

### Analysis

- **Ordered lookup and construction:** Both ordered backends use hash indexes. The tested `nlohmann::ordered_json` stores entries in a vector and performs linear lookup, so lookup and insertion scale differently for larger objects. The key-sorted `json` comparison has different semantics and should be considered separately.
- **Memory:** Ordered objects maintain hash indexes and separate mutable and const entry-reference proxy arrays in addition to key/value storage. The built-in index also stores another copy of each key. These structures and reserved capacity can increase heap usage compared with `nlohmann::ordered_json`, which has no hash index.
- **Parse peaks and nesting:** The [parser](include/sculk/jsonc/detail/deserializer.hpp) copies temporary object and array containers into results, and object insertion copies parsed values. These observable copies can increase time and peak memory, potentially more so with nesting; profiling is needed to establish their actual contribution.
- **Backend differences:** Both backends move values and rebuild proxies after erasure. The built-in backend also looks up each affected key again to update its index, whereas TSL maintains its bucket indexes differently. Rehashing longer keys may explain the large difference in the measured long-key ordered-erasure workload.
- **Serialization and measurement:** Serialization, allocation, compiler optimizations, and input structure can all affect results. No CPU profile was collected, so the timing differences cannot be attributed entirely to a particular implementation detail. The iteration microbenchmark is especially susceptible to optimization.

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
and values are integers. Setup and object destruction are excluded from entry
operations; parsing and serialization include destruction of each result.

A separate memory executable counts requested bytes through global C++ `new`:
heap bytes retained after construction and peak heap bytes during construction.
Input keys, stack objects, direct `malloc`, allocator metadata, and process RSS
are excluded. Results depend on the platform and workload.

#### Backend Results

Measured on 2026-12-10 with Windows 11 x64 (build 26300), Intel Core i7-14700HX, MSVC 19.50.35721, Release `/O2`, and tsl::ordered_map v1.2.0. Built-in is the baseline; TSL is measured.

**8-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              220.68 |  172.07 |       78.0% |                   128.3% |
| Hit (ns/entry)                     |                8.04 |    8.40 |      104.5% |                    95.7% |
| Miss (ns/entry)                    |                4.80 |    8.07 |      168.1% |                    59.5% |
| Update (ns/entry)                  |               10.15 |   20.34 |      200.4% |                    49.9% |
| Erase in order (ns/entry)          |              155.83 |   90.62 |       58.2% |                   172.0% |
| Erase shuffled (ns/entry)          |              110.11 |   67.92 |       61.7% |                   162.1% |
| Iterate (ns/entry)                 |                0.48 |    0.43 |       89.6% |                   111.6% |
| Serialize (ns/object)              |             1906.25 | 1743.75 |       91.5% |                   109.3% |
| Parse (ns/object)                  |             4575.00 | 2950.00 |       64.5% |                   155.1% |
| Retained construction heap (bytes) |                5984 |    4264 |       71.3% |                   140.3% |
| Construction peak (bytes)          |                8264 |    6656 |       80.5% |                   124.2% |

**8-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |      TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              163.96 |   132.88 |       81.0% |                   123.4% |
| Hit (ns/entry)                     |               10.56 |    14.38 |      136.2% |                    73.4% |
| Miss (ns/entry)                    |                8.13 |     7.10 |       87.3% |                   114.5% |
| Update (ns/entry)                  |               19.52 |    28.25 |      144.7% |                    69.1% |
| Erase in order (ns/entry)          |             4056.70 |  2091.44 |       51.6% |                   194.0% |
| Erase shuffled (ns/entry)          |             2585.74 |  2379.74 |       92.0% |                   108.7% |
| Iterate (ns/entry)                 |                0.56 |     0.59 |      105.4% |                    94.9% |
| Serialize (ns/object)              |            49725.00 | 50762.50 |      102.1% |                    98.0% |
| Parse (ns/object)                  |           114325.00 | 82993.75 |       72.6% |                   137.8% |
| Retained construction heap (bytes) |              184284 |   155556 |       84.4% |                   118.5% |
| Construction peak (bytes)          |              269467 |   242811 |       90.1% |                   111.0% |

**8-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              132.81 |    119.99 |       90.3% |                   110.7% |
| Hit (ns/entry)                     |               15.82 |     16.11 |      101.8% |                    98.2% |
| Miss (ns/entry)                    |               10.82 |      9.98 |       92.2% |                   108.4% |
| Update (ns/entry)                  |               20.15 |     30.36 |      150.7% |                    66.4% |
| Erase in order (ns/entry)          |            15880.51 |   8536.93 |       53.8% |                   186.0% |
| Erase shuffled (ns/entry)          |            10836.13 |  10285.60 |       94.9% |                   105.4% |
| Iterate (ns/entry)                 |                0.58 |      0.53 |       91.4% |                   109.4% |
| Serialize (ns/object)              |           204625.00 | 203675.00 |       99.5% |                   100.5% |
| Parse (ns/object)                  |           458887.50 | 319462.50 |       69.6% |                   143.6% |
| Retained construction heap (bytes) |              654436 |    539692 |       82.5% |                   121.3% |
| Construction peak (bytes)          |              923603 |    833947 |       90.3% |                   110.8% |

**128-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |      TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              426.15 |   301.25 |       70.7% |                   141.5% |
| Hit (ns/entry)                     |               81.12 |    84.29 |      103.9% |                    96.2% |
| Miss (ns/entry)                    |               82.22 |    85.44 |      103.9% |                    96.2% |
| Update (ns/entry)                  |               88.01 |   115.29 |      131.0% |                    76.3% |
| Erase in order (ns/entry)          |              961.13 |   275.46 |       28.7% |                   348.9% |
| Erase shuffled (ns/entry)          |              647.51 |   268.75 |       41.5% |                   240.9% |
| Iterate (ns/entry)                 |                0.42 |     0.44 |      104.8% |                    95.5% |
| Serialize (ns/object)              |             4318.75 |  4500.00 |      104.2% |                    96.0% |
| Parse (ns/object)                  |            17668.75 | 11325.00 |       64.1% |                   156.0% |
| Retained construction heap (bytes) |               10592 |     6568 |       62.0% |                   161.3% |
| Construction peak (bytes)          |               14168 |     8672 |       61.2% |                   163.4% |

**128-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              498.88 |    368.59 |       73.9% |                   135.3% |
| Hit (ns/entry)                     |              102.27 |     99.54 |       97.3% |                   102.7% |
| Miss (ns/entry)                    |               99.18 |     95.67 |       96.5% |                   103.7% |
| Update (ns/entry)                  |              110.12 |    132.25 |      120.1% |                    83.3% |
| Erase in order (ns/entry)          |            24095.90 |   2282.81 |        9.5% |                  1055.5% |
| Erase shuffled (ns/entry)          |            14225.73 |   2451.45 |       17.2% |                   580.3% |
| Iterate (ns/entry)                 |                0.56 |      0.54 |       96.4% |                   103.7% |
| Serialize (ns/object)              |           114850.00 | 105950.00 |       92.3% |                   108.4% |
| Parse (ns/object)                  |           525450.00 | 357175.00 |       68.0% |                   147.1% |
| Retained construction heap (bytes) |              331740 |    229284 |       69.1% |                   144.7% |
| Construction peak (bytes)          |              474523 |    311211 |       65.6% |                   152.5% |

**128-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |        TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ---------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              468.38 |     305.54 |       65.2% |                   153.3% |
| Hit (ns/entry)                     |              114.01 |     106.66 |       93.6% |                   106.9% |
| Miss (ns/entry)                    |              107.92 |     109.24 |      101.2% |                    98.8% |
| Update (ns/entry)                  |              117.22 |     136.53 |      116.5% |                    85.9% |
| Erase in order (ns/entry)          |            98483.07 |    8789.77 |        8.9% |                  1120.4% |
| Erase shuffled (ns/entry)          |            57647.14 |   10607.04 |       18.4% |                   543.5% |
| Iterate (ns/entry)                 |                0.58 |       0.54 |       93.1% |                   107.4% |
| Serialize (ns/object)              |           483425.00 |  442456.25 |       91.5% |                   109.3% |
| Parse (ns/object)                  |          2309056.25 | 1502262.50 |       65.1% |                   153.7% |
| Retained construction heap (bytes) |             1244260 |     834604 |       67.1% |                   149.1% |
| Construction peak (bytes)          |             1614659 |    1064347 |       65.9% |                   151.7% |

The object itself occupies 136 bytes in either build, excluded from heap counts. Iteration is a batch-loop average and may be affected by compiler optimizations; it is not a single-access latency. These results do not guarantee performance elsewhere.

### Pure JSON Comparison with nlohmann/json

We chose nlohmann/json as a reference because it is a widely used C++ JSON
library, not because it is the only alternative.

This optional benchmark downloads nlohmann/json v3.11.3 and compares identical
inputs and ordering: `ordered_json` with `nlohmann::ordered_json`, and
key-sorted `json` with `nlohmann::json`. It does not test JSONC. The library's
pure JSON types do not store comments, so these results do not measure comment overhead.

```bash
cmake -S . -B build-json-builtin -DCMAKE_BUILD_TYPE=Release -DJSONC_BUILD_C_API=OFF -DJSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON -DJSONC_USE_TSL_ORDERED_MAP=OFF
cmake -S . -B build-json-tsl -DCMAKE_BUILD_TYPE=Release -DJSONC_BUILD_C_API=OFF -DJSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON -DJSONC_USE_TSL_ORDERED_MAP=ON
cmake --build build-json-builtin --config Release --target libjsonc_json_comparison_timing libjsonc_json_comparison_memory
cmake --build build-json-tsl --config Release --target libjsonc_json_comparison_timing libjsonc_json_comparison_memory
ctest --test-dir build-json-builtin -C Release -R "^libjsonc_json_comparison$" -V
ctest --test-dir build-json-tsl -C Release -R "^libjsonc_json_comparison$" -V
```

These builds test the built-in and TSL backends separately. Inspired by
the [nlohmann benchmarks](https://github.com/nlohmann/json/blob/develop/tests/benchmarks/README.md),
this test measures parsing, serialization, and copying using generated integer
objects and nested objects/arrays, not its real-world datasets. Inputs and
numeric types are validated before measurement; long keys share a prefix.
Timings are medians of seven samples in one run. Construction, parsing, and
serialization are per object; lookup is a full sweep over all keys. Timings
include result destruction. Memory counts requested `new` bytes during parsing
above a baseline excluding input text. The timing executable does not track allocations.

Results use the same machine as above and nlohmann/json v3.11.3. Each group uses its own nlohmann measurement as baseline. Consumption and performance percentages are shown in separate columns; for memory, performance means memory efficiency.

#### Ordered objects: each backend versus nlohmann

**8-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |  TSL | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ---: | ----------: | -----------------------: |
| Construct (µs)              |                1.74 |     2.63 |      151.1% |                    66.2% |                1.59 | 2.15 |      135.2% |                    74.0% |
| Parse (µs)                  |                2.95 |     4.96 |      168.1% |                    59.5% |                2.99 | 4.67 |      156.2% |                    64.0% |
| Serialize (µs)              |                0.97 |     2.00 |      206.2% |                    48.5% |                1.01 | 1.87 |      185.1% |                    54.0% |
| Hit sweep (µs)              |                0.44 |     0.14 |       31.8% |                   314.3% |                0.44 | 0.14 |       31.8% |                   314.3% |
| Miss sweep (µs)             |                0.73 |     0.09 |       12.3% |                   811.1% |                0.70 | 0.10 |       14.3% |                   700.0% |
| Retained parse heap (bytes) |                 944 |     5432 |      575.4% |                    17.4% |                 944 | 3712 |      393.2% |                    25.4% |
| Parse peak (bytes)          |                1593 |    11416 |      716.6% |                    14.0% |                1593 | 7976 |      500.7% |                    20.0% |

**8-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Construct (µs)              |              321.76 |   118.56 |       36.8% |                   271.4% |              355.40 | 123.51 |       34.8% |                   287.7% |
| Parse (µs)                  |              356.56 |   244.46 |       68.6% |                   145.9% |              439.18 | 159.38 |       36.3% |                   275.6% |
| Serialize (µs)              |               25.10 |    48.84 |      194.6% |                    51.4% |               17.89 |  49.91 |      279.0% |                    35.8% |
| Hit sweep (µs)              |              276.00 |     4.88 |        1.8% |                  5655.7% |              284.40 |   5.81 |        2.0% |                  4895.0% |
| Miss sweep (µs)             |              709.39 |     5.39 |        0.8% |                 13161.2% |              629.48 |   3.49 |        0.6% |                 18036.7% |
| Retained parse heap (bytes) |               34199 |   147668 |      431.8% |                    23.2% |               34199 | 118940 |      347.8% |                    28.8% |
| Parse peak (bytes)          |               57015 |   331952 |      582.2% |                    17.2% |               57015 | 274496 |      481.4% |                    20.8% |

**8-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |     TSL | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ------: | ----------: | -----------------------: |
| Construct (µs)              |             4560.25 |   517.50 |       11.3% |                   881.2% |             4713.00 |  441.80 |        9.4% |                  1066.8% |
| Parse (µs)                  |             4620.35 |   734.20 |       15.9% |                   629.3% |             5704.55 |  728.40 |       12.8% |                   783.2% |
| Serialize (µs)              |               85.30 |   195.90 |      229.7% |                    43.5% |               67.85 |  199.00 |      293.3% |                    34.1% |
| Hit sweep (µs)              |             4391.15 |    20.00 |        0.5% |                 21955.7% |             4353.50 |   22.30 |        0.5% |                 19522.4% |
| Miss sweep (µs)             |            10344.05 |    20.20 |        0.2% |                 51208.2% |             9752.10 |   17.05 |        0.2% |                 57197.1% |
| Retained parse heap (bytes) |              115175 |   590036 |      512.3% |                    19.5% |              115175 |  475292 |      412.7% |                    24.2% |
| Parse peak (bytes)          |              191991 |  1244472 |      648.2% |                    15.4% |              191991 | 1014984 |      528.7% |                    18.9% |

**128-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |   TSL | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ----: | ----------: | -----------------------: |
| Construct (µs)              |                3.16 |     7.52 |      238.0% |                    42.0% |                3.57 |  5.75 |      161.1% |                    62.1% |
| Parse (µs)                  |                8.04 |    18.44 |      229.4% |                    43.6% |                8.16 | 15.99 |      196.0% |                    51.0% |
| Serialize (µs)              |                4.19 |     4.20 |      100.2% |                    99.8% |                4.27 |  4.34 |      101.6% |                    98.4% |
| Hit sweep (µs)              |                0.72 |     1.29 |      179.2% |                    55.8% |                0.67 |  1.46 |      217.9% |                    45.9% |
| Miss sweep (µs)             |                0.66 |     1.28 |      193.9% |                    51.6% |                0.69 |  1.41 |      204.3% |                    48.9% |
| Retained parse heap (bytes) |                3248 |    10040 |      309.1% |                    32.4% |                3248 |  6016 |      185.2% |                    54.0% |
| Parse peak (bytes)          |                5767 |    20920 |      362.8% |                    27.6% |                5767 | 12872 |      223.2% |                    44.8% |

**128-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Construct (µs)              |              700.09 |   339.62 |       48.5% |                   206.1% |              680.26 | 234.05 |       34.4% |                   290.6% |
| Parse (µs)                  |              858.84 |   721.06 |       84.0% |                   119.1% |              790.33 | 618.45 |       78.3% |                   127.8% |
| Serialize (µs)              |              142.36 |   126.49 |       88.9% |                   112.5% |              146.10 | 127.92 |       87.6% |                   114.2% |
| Hit sweep (µs)              |              555.58 |    45.62 |        8.2% |                  1217.8% |              530.48 |  45.89 |        8.7% |                  1156.0% |
| Miss sweep (µs)             |              526.45 |    44.73 |        8.5% |                  1177.0% |              507.04 |  45.41 |        9.0% |                  1116.6% |
| Retained parse heap (bytes) |              107927 |   295124 |      273.4% |                    36.6% |              107927 | 192668 |      178.5% |                    56.0% |
| Parse peak (bytes)          |              193957 |   627152 |      323.3% |                    30.9% |              193957 | 422240 |      217.7% |                    45.9% |

**128-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |     TSL | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | ------: | ----------: | -----------------------: |
| Construct (µs)              |             9182.50 |  1088.70 |       11.9% |                   843.4% |             9448.30 | 1006.65 |       10.7% |                   938.6% |
| Parse (µs)                  |            10572.80 |  2454.15 |       23.2% |                   430.8% |             9599.15 | 1963.45 |       20.5% |                   488.9% |
| Serialize (µs)              |              532.30 |   454.45 |       85.4% |                   117.1% |              503.55 |  490.95 |       97.5% |                   102.6% |
| Hit sweep (µs)              |            10466.25 |   180.55 |        1.7% |                  5796.9% |             8346.95 |  218.35 |        2.6% |                  3822.7% |
| Miss sweep (µs)             |             9212.00 |   188.95 |        2.1% |                  4875.4% |             8095.30 |  207.45 |        2.6% |                  3902.3% |
| Retained parse heap (bytes) |              410087 |  1179860 |      287.7% |                    34.8% |              410087 |  770204 |      187.8% |                    53.2% |
| Parse peak (bytes)          |              652933 |  2424408 |      371.3% |                    26.9% |              652933 | 1605096 |      245.8% |                    40.7% |


#### Key-sorted objects

Sorted objects do not use the ordered-map backend, so only the built-in build is shown.

**8-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |                0.99 |     1.48 |      149.5% |                    66.9% |
| Parse (µs)                  |                2.83 |     3.24 |      114.5% |                    87.3% |
| Serialize (µs)              |                0.90 |     1.64 |      182.2% |                    54.9% |
| Hit sweep (µs)              |                0.43 |     0.35 |       81.4% |                   122.9% |
| Miss sweep (µs)             |                0.42 |     0.52 |      123.8% |                    80.8% |
| Retained parse heap (bytes) |                1376 |     1904 |      138.4% |                    72.3% |
| Parse peak (bytes)          |                1401 |     3808 |      271.8% |                    36.8% |

**8-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |               66.92 |    95.14 |      142.2% |                    70.3% |
| Parse (µs)                  |               93.90 |   127.56 |      135.8% |                    73.6% |
| Serialize (µs)              |               20.84 |    49.67 |      238.3% |                    42.0% |
| Hit sweep (µs)              |               27.61 |    31.52 |      114.2% |                    87.6% |
| Miss sweep (µs)             |               19.26 |    32.77 |      170.1% |                    58.8% |
| Retained parse heap (bytes) |               41056 |    57456 |      139.9% |                    71.5% |
| Parse peak (bytes)          |               41081 |   114912 |      279.7% |                    35.7% |

**8-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |              292.65 |   449.35 |      153.5% |                    65.1% |
| Parse (µs)                  |              426.00 |   541.00 |      127.0% |                    78.7% |
| Serialize (µs)              |               81.50 |   202.40 |      248.3% |                    40.3% |
| Hit sweep (µs)              |              147.25 |   171.95 |      116.8% |                    85.6% |
| Miss sweep (µs)             |               96.15 |   151.85 |      157.9% |                    63.3% |
| Retained parse heap (bytes) |              163936 |   229488 |      140.0% |                    71.4% |
| Parse peak (bytes)          |              163961 |   458976 |      279.9% |                    35.7% |

**128-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |                1.75 |     2.32 |      132.6% |                    75.4% |
| Parse (µs)                  |                7.12 |     9.98 |      140.2% |                    71.3% |
| Serialize (µs)              |                4.00 |     4.07 |      101.8% |                    98.3% |
| Hit sweep (µs)              |                0.50 |     0.48 |       96.0% |                   104.2% |
| Miss sweep (µs)             |                0.27 |     0.28 |      103.7% |                    96.4% |
| Retained parse heap (bytes) |                3680 |     4208 |      114.3% |                    87.5% |
| Parse peak (bytes)          |                3991 |     8704 |      218.1% |                    45.9% |

**128-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |               92.54 |   145.81 |      157.6% |                    63.5% |
| Parse (µs)                  |              204.22 |   376.61 |      184.4% |                    54.2% |
| Serialize (µs)              |              124.80 |   122.70 |       98.3% |                   101.7% |
| Hit sweep (µs)              |               37.94 |    48.85 |      128.8% |                    77.7% |
| Miss sweep (µs)             |               20.90 |    35.10 |      167.9% |                    59.5% |
| Retained parse heap (bytes) |              114784 |   131184 |      114.3% |                    87.5% |
| Parse peak (bytes)          |              115095 |   262656 |      228.2% |                    43.8% |

**128-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |              405.15 |   729.45 |      180.0% |                    55.5% |
| Parse (µs)                  |              944.25 |  1647.45 |      174.5% |                    57.3% |
| Serialize (µs)              |              611.30 |   530.85 |       86.8% |                   115.2% |
| Hit sweep (µs)              |              198.50 |   241.10 |      121.5% |                    82.3% |
| Miss sweep (µs)             |               95.95 |   170.20 |      177.4% |                    56.4% |
| Retained parse heap (bytes) |              458848 |   524400 |      114.3% |                    87.5% |
| Parse peak (bytes)          |              459159 |  1049088 |      228.5% |                    43.8% |


#### Nested data

The nested workload contains an array of 32 records, including nested objects, arrays, strings, booleans, null, integers, and floats.

**Ordered objects**

| Metric                              | nlohmann (baseline) | Built-in | Consumption | Performance / efficiency | nlohmann (baseline) |    TSL | Consumption | Performance / efficiency |
| ----------------------------------- | ------------------: | -------: | ----------: | -----------------------: | ------------------: | -----: | ----------: | -----------------------: |
| Compact parse (µs)                  |               47.17 |   213.16 |      451.9% |                    22.1% |               45.53 | 107.03 |      235.1% |                    42.5% |
| Indented parse (µs)                 |               52.97 |   214.75 |      405.4% |                    24.7% |               52.20 | 113.83 |      218.1% |                    45.9% |
| Copy (µs)                           |               12.06 |    17.06 |      141.5% |                    70.7% |               10.83 |  10.95 |      101.1% |                    98.9% |
| Serialize (µs)                      |                5.95 |    20.53 |      345.0% |                    29.0% |                5.90 |  19.33 |      327.6% |                    30.5% |
| Retained compact-parse heap (bytes) |               14448 |    77575 |      536.9% |                    18.6% |               14448 |  59095 |      409.0% |                    24.4% |
| Parse peak (bytes)                  |               30407 |   156182 |      513.6% |                    19.5% |               30407 | 118942 |      391.2% |                    25.6% |

**Key-sorted objects**

| Metric                              | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ----------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Compact parse (µs)                  |               35.41 |    97.28 |      274.7% |                    36.4% |
| Indented parse (µs)                 |               41.16 |   103.33 |      251.0% |                    39.8% |
| Copy (µs)                           |               15.71 |    11.17 |       71.1% |                   140.6% |
| Serialize (µs)                      |                5.68 |    19.48 |      343.0% |                    29.2% |
| Retained compact-parse heap (bytes) |               23568 |    31488 |      133.6% |                    74.8% |
| Parse peak (bytes)                  |               23639 |    93696 |      396.4% |                    25.2% |


## ⚙️ CMake Configuration and Packaging

### 🔧 Important CMake Options

- `JSONC_BUILD_C_API=ON|OFF`: builds or skips the compiled C API library.
- `JSONC_BUILD_SHARED_LIBRARY=ON|OFF`: builds the C API as a shared library when enabled; otherwise it is static.
- `JSONC_ENABLE_TEST=ON|OFF`: enables the `libjsonc_example` target and error-handling tests.
- `JSONC_BUILD_JSON_COMPARISON_BENCHMARK=ON|OFF`: builds the optional nlohmann/json comparison benchmarks; defaults to `OFF`.
- `JSONC_USE_TSL_ORDERED_MAP=ON|OFF`: enables the `tsl::ordered_map` dependency fetched by CMake; defaults to `OFF` and uses the built-in ordered map.
- `JSONC_MAX_PARSE_DEPTH`: positive maximum nesting depth for parsed arrays and objects, defaulting to 128. For header-only usage without CMake, define the macro consistently in every translation unit before including the headers. For the C API, set it when building the library; defining it in a C caller cannot change a prebuilt library.

The limit applies to parsing, not to values assembled programmatically. Deep values can still exhaust the stack during operations such as serialization, copying, comparison, or destruction.

Ordered objects store entries contiguously: the TSL backend stores keys and values directly in `tsl::ordered_map`, while the built-in backend uses a vector and a hash index. Both expose const keys and mutable values through entry iterators. Entries are reference proxies, so copying an entry (including `auto [key, value]`) still refers to the object; copy the key and value separately for independent values. Insertion, erasure, assignment, and clearing may invalidate object iterators and entry references; reacquire them after modifying the object.

The CMake targets are:

- `libjsonc::libjsonc`: header-only C++ target.
- `libjsonc::capi`: compiled C API target, available when `JSONC_BUILD_C_API=ON`.

The C API library is named `libjsonc` (for example, `libjsonc.so`, `libjsonc.dylib`, or `libjsonc.dll`). When building it as a shared library, the build creates a zip package in `artifacts` with C headers in `include/sculk/cjsonc`, the link library in `lib`, and the shared binary in `bin`. On Windows, define `JSONC_DLL` when compiling against the shared library and make the DLL available at runtime. On other platforms, the shared library appears in both `lib` and `bin`.

Linux shared-library packaging requires a target-compatible `readelf` (binutils). The package is named `libjsonc-linux-<arch>-glibc-<version>.zip`, where the version is the highest glibc symbol version imported by the library, not the build system's glibc version. The build rejects dependencies outside glibc's shared libraries and loader; libstdc++ and libgcc are linked statically. This symbol version is not a guarantee of compatibility with every distribution or architecture. CI currently builds on Ubuntu 24.04; building on an older supported glibc baseline with a C++23-capable GCC can improve compatibility.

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
