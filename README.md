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
- `JSONC_NO_EXCEPTION`: disables exceptions for parse paths that support non-throwing results.

If `JSONC_USE_EXPECTED` is enabled, `JSONC_NO_EXCEPTION` is enabled automatically.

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
#include <jsonc/jsonc.hpp>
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
| TSL / built-in      |            512-entry parse (ns) | 111093.75 | 86937.50 |       78.3% |                   127.8% |
| TSL / built-in      | 512-entry retained heap (bytes) |    189972 |   161244 |       84.9% |                   117.8% |
| Built-in / nlohmann |            512-entry parse (µs) |    355.93 |   228.74 |       64.3% |                   155.6% |
| TSL / nlohmann      |            512-entry parse (µs) |    411.65 |   176.81 |       43.0% |                   232.8% |
| Built-in / nlohmann |               Nested parse (µs) |     48.12 |   163.82 |      340.4% |                    29.4% |
| TSL / nlohmann      |               Nested parse (µs) |     51.00 |   109.36 |      214.4% |                    46.6% |
| Built-in / nlohmann |    Nested retained heap (bytes) |     14448 |    80183 |      555.0% |                    18.0% |
| TSL / nlohmann      |    Nested retained heap (bytes) |     14448 |    61703 |      427.1% |                    23.4% |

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

Measured on 2026-12-09 with Windows 11 x64 (build 26300), Intel Core i7-14700HX,
MSVC 19.50.35721, Release `/O2`, and tsl::ordered_map v1.2.0. Built-in is the baseline; TSL is measured.

**8-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |     TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              210.99 |  160.01 |       75.8% |                   131.9% |
| Hit (ns/entry)                     |                5.97 |    6.99 |      117.1% |                    85.4% |
| Miss (ns/entry)                    |                4.37 |    7.00 |      160.2% |                    62.4% |
| Update (ns/entry)                  |                9.49 |   20.14 |      212.2% |                    47.1% |
| Erase in order (ns/entry)          |              140.94 |   84.55 |       60.0% |                   166.7% |
| Erase shuffled (ns/entry)          |              108.81 |   63.62 |       58.5% |                   171.0% |
| Iterate (ns/entry)                 |                0.47 |    0.39 |       83.0% |                   120.5% |
| Serialize (ns/object)              |             1837.50 | 1600.00 |       87.1% |                   114.8% |
| Parse (ns/object)                  |             4393.75 | 2718.75 |       61.9% |                   161.6% |
| Retained construction heap (bytes) |                6136 |    4416 |       72.0% |                   138.9% |
| Construction peak (bytes)          |                8520 |    6912 |       81.1% |                   123.3% |

**8-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |      TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              159.04 |   121.76 |       76.6% |                   130.6% |
| Hit (ns/entry)                     |               11.68 |    13.33 |      114.1% |                    87.6% |
| Miss (ns/entry)                    |               11.76 |     5.61 |       47.7% |                   209.6% |
| Update (ns/entry)                  |               22.67 |    26.60 |      117.3% |                    85.2% |
| Erase in order (ns/entry)          |             4121.42 |  2223.45 |       53.9% |                   185.4% |
| Erase shuffled (ns/entry)          |             2718.01 |  2649.80 |       97.5% |                   102.6% |
| Iterate (ns/entry)                 |                0.42 |     0.41 |       97.6% |                   102.4% |
| Serialize (ns/object)              |            53218.75 | 46112.50 |       86.6% |                   115.4% |
| Parse (ns/object)                  |           111093.75 | 86937.50 |       78.3% |                   127.8% |
| Retained construction heap (bytes) |              189972 |   161244 |       84.9% |                   117.8% |
| Construction peak (bytes)          |              278947 |   252291 |       90.4% |                   110.6% |

**8-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |               88.25 |    128.36 |      145.5% |                    68.8% |
| Hit (ns/entry)                     |               16.77 |     14.99 |       89.4% |                   111.9% |
| Miss (ns/entry)                    |               12.79 |      8.35 |       65.3% |                   153.2% |
| Update (ns/entry)                  |               20.01 |     33.65 |      168.2% |                    59.5% |
| Erase in order (ns/entry)          |            15815.53 |   8806.48 |       55.7% |                   179.6% |
| Erase shuffled (ns/entry)          |            10938.88 |  12074.86 |      110.4% |                    90.6% |
| Iterate (ns/entry)                 |                0.56 |      0.51 |       91.1% |                   109.8% |
| Serialize (ns/object)              |           188562.50 | 206843.75 |      109.7% |                    91.2% |
| Parse (ns/object)                  |           440362.50 | 328375.00 |       74.6% |                   134.1% |
| Retained construction heap (bytes) |              673620 |    558876 |       83.0% |                   120.5% |
| Construction peak (bytes)          |              955579 |    865923 |       90.6% |                   110.4% |

**128-byte keys, 16 entries**

| Metric                             | Built-in (baseline) |      TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              345.97 |   292.41 |       84.5% |                   118.3% |
| Hit (ns/entry)                     |               83.34 |    86.07 |      103.3% |                    96.8% |
| Miss (ns/entry)                    |               81.00 |    91.54 |      113.0% |                    88.5% |
| Update (ns/entry)                  |               82.57 |   113.06 |      136.9% |                    73.0% |
| Erase in order (ns/entry)          |              943.36 |   291.24 |       30.9% |                   323.9% |
| Erase shuffled (ns/entry)          |              681.05 |   260.47 |       38.2% |                   261.5% |
| Iterate (ns/entry)                 |                0.41 |     0.39 |       95.1% |                   105.1% |
| Serialize (ns/object)              |             4468.75 |  4625.00 |      103.5% |                    96.6% |
| Parse (ns/object)                  |            16468.75 | 12462.50 |       75.7% |                   132.1% |
| Retained construction heap (bytes) |               10744 |     6720 |       62.5% |                   159.9% |
| Construction peak (bytes)          |               12552 |     8928 |       71.1% |                   140.6% |

**128-byte keys, 512 entries**

| Metric                             | Built-in (baseline) |       TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | --------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              392.87 |    383.66 |       97.7% |                   102.4% |
| Hit (ns/entry)                     |              100.79 |    101.40 |      100.6% |                    99.4% |
| Miss (ns/entry)                    |               97.39 |     93.13 |       95.6% |                   104.6% |
| Update (ns/entry)                  |              108.46 |    132.55 |      122.2% |                    81.8% |
| Erase in order (ns/entry)          |            24097.81 |   2464.08 |       10.2% |                   978.0% |
| Erase shuffled (ns/entry)          |            14027.75 |   2998.88 |       21.4% |                   467.8% |
| Iterate (ns/entry)                 |                0.63 |      0.35 |       55.6% |                   180.0% |
| Serialize (ns/object)              |           104837.50 | 104462.50 |       99.6% |                   100.4% |
| Parse (ns/object)                  |           487575.00 | 369131.25 |       75.7% |                   132.1% |
| Retained construction heap (bytes) |              337428 |    234972 |       69.6% |                   143.6% |
| Construction peak (bytes)          |              415747 |    320691 |       77.1% |                   129.6% |

**128-byte keys, 2048 entries**

| Metric                             | Built-in (baseline) |        TSL | Consumption | Performance / efficiency |
| ---------------------------------- | ------------------: | ---------: | ----------: | -----------------------: |
| Insert (ns/entry)                  |              380.50 |     304.32 |       80.0% |                   125.0% |
| Hit (ns/entry)                     |              110.30 |     108.10 |       98.0% |                   102.0% |
| Miss (ns/entry)                    |              106.52 |     113.18 |      106.3% |                    94.1% |
| Update (ns/entry)                  |              114.44 |     144.30 |      126.1% |                    79.3% |
| Erase in order (ns/entry)          |           101535.97 |    9071.14 |        8.9% |                  1119.3% |
| Erase shuffled (ns/entry)          |            56488.94 |   12341.05 |       21.8% |                   457.7% |
| Iterate (ns/entry)                 |                0.56 |       0.51 |       91.1% |                   109.8% |
| Serialize (ns/object)              |           469650.00 |  450025.00 |       95.8% |                   104.4% |
| Parse (ns/object)                  |          2168637.50 | 1595450.00 |       73.6% |                   135.9% |
| Retained construction heap (bytes) |             1263444 |     853788 |       67.6% |                   148.0% |
| Construction peak (bytes)          |             1416379 |    1096323 |       77.4% |                   129.2% |


The object itself occupies 144 bytes in either build, excluded from heap counts.
Iteration is a batch-loop average and may be affected by compiler optimizations;
it is not a single-access latency. These results do not guarantee performance elsewhere.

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

Results use the same machine as above and nlohmann/json v3.11.3. Each group uses its own nlohmann measurement as baseline. Paired percentages are **consumption / performance**; for memory, performance means memory efficiency.

#### Ordered objects: each backend versus nlohmann

**8-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |  TSL | Consumption / performance |
| --------------------------- | ------------------: | -------: | ------------------------: | ------------------: | ---: | ------------------------: |
| Construct (µs)              |                1.47 |     2.51 |            170.7% / 58.6% |                1.38 | 2.19 |            158.7% / 63.0% |
| Parse (µs)                  |                2.80 |     4.89 |            174.6% / 57.3% |                2.86 | 3.25 |            113.6% / 88.0% |
| Serialize (µs)              |                0.92 |     1.79 |            194.6% / 51.4% |                0.90 | 1.74 |            193.3% / 51.7% |
| Hit sweep (µs)              |                0.39 |     0.12 |            30.8% / 325.0% |                0.46 | 0.15 |            32.6% / 306.7% |
| Miss sweep (µs)             |                0.64 |     0.08 |            12.5% / 800.0% |                0.65 | 0.13 |            20.0% / 500.0% |
| Retained parse heap (bytes) |                 944 |     5560 |            589.0% / 17.0% |                 944 | 3840 |            406.8% / 24.6% |
| Parse peak (bytes)          |                1593 |    11696 |            734.2% / 13.6% |                1593 | 8256 |            518.3% / 19.3% |

**8-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |    TSL | Consumption / performance |
| --------------------------- | ------------------: | -------: | ------------------------: | ------------------: | -----: | ------------------------: |
| Construct (µs)              |              308.44 |   126.54 |            41.0% / 243.7% |              354.20 | 104.21 |            29.4% / 339.9% |
| Parse (µs)                  |              355.93 |   228.74 |            64.3% / 155.6% |              411.65 | 176.81 |            43.0% / 232.8% |
| Serialize (µs)              |               19.81 |    45.34 |            228.9% / 43.7% |               19.18 |  48.92 |            255.1% / 39.2% |
| Hit sweep (µs)              |              280.02 |     5.35 |            1.9% / 5234.0% |              287.90 |   6.31 |            2.2% / 4562.6% |
| Miss sweep (µs)             |              533.29 |     4.91 |           0.9% / 10861.3% |              563.52 |   4.46 |           0.8% / 12635.0% |
| Retained parse heap (bytes) |               34199 |   151764 |            443.8% / 22.5% |               34199 | 123036 |            359.8% / 27.8% |
| Parse peak (bytes)          |               57015 |   341736 |            599.4% / 16.7% |               57015 | 284280 |            498.6% / 20.1% |

**8-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |     TSL | Consumption / performance |
| --------------------------- | ------------------: | -------: | ------------------------: | ------------------: | ------: | ------------------------: |
| Construct (µs)              |             4612.95 |   395.45 |            8.6% / 1166.5% |             4545.95 |  429.55 |            9.4% / 1058.3% |
| Parse (µs)                  |             4533.05 |   770.00 |            17.0% / 588.7% |             4830.80 |  676.60 |            14.0% / 714.0% |
| Serialize (µs)              |               73.25 |   199.30 |            272.1% / 36.8% |               73.15 |  197.20 |            269.6% / 37.1% |
| Hit sweep (µs)              |             4328.00 |    21.90 |           0.5% / 19762.6% |             4351.40 |   23.60 |           0.5% / 18438.1% |
| Miss sweep (µs)             |             8623.05 |    20.20 |           0.2% / 42688.4% |             8558.90 |   17.85 |           0.2% / 47949.0% |
| Retained parse heap (bytes) |              115175 |   606420 |            526.5% / 19.0% |              115175 |  491676 |            426.9% / 23.4% |
| Parse peak (bytes)          |              191991 |  1280040 |            666.7% / 15.0% |              191991 | 1050552 |            547.2% / 18.3% |

**128-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |   TSL | Consumption / performance |
| --------------------------- | ------------------: | -------: | ------------------------: | ------------------: | ----: | ------------------------: |
| Construct (µs)              |                3.17 |     6.42 |            202.5% / 49.4% |                3.21 |  5.25 |            163.6% / 61.1% |
| Parse (µs)                  |                8.18 |    16.01 |            195.7% / 51.1% |                8.24 | 12.18 |            147.8% / 67.7% |
| Serialize (µs)              |                4.25 |     4.12 |            96.9% / 103.2% |                4.23 |  4.26 |            100.7% / 99.3% |
| Hit sweep (µs)              |                0.64 |     1.24 |            193.8% / 51.6% |                0.66 |  1.48 |            224.2% / 44.6% |
| Miss sweep (µs)             |                0.64 |     1.17 |            182.8% / 54.7% |                0.64 |  1.38 |            215.6% / 46.4% |
| Retained parse heap (bytes) |                3248 |    10168 |            313.1% / 31.9% |                3248 |  6144 |            189.2% / 52.9% |
| Parse peak (bytes)          |                5767 |    21200 |            367.6% / 27.2% |                5767 | 13152 |            228.1% / 43.8% |

**128-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |    TSL | Consumption / performance |
| --------------------------- | ------------------: | -------: | ------------------------: | ------------------: | -----: | ------------------------: |
| Construct (µs)              |              601.94 |   257.93 |            42.8% / 233.4% |              633.96 | 251.79 |            39.7% / 251.8% |
| Parse (µs)                  |              783.55 |   623.09 |            79.5% / 125.8% |              742.19 | 492.85 |            66.4% / 150.6% |
| Serialize (µs)              |              125.28 |   109.66 |            87.5% / 114.2% |              123.71 | 123.72 |           100.0% / 100.0% |
| Hit sweep (µs)              |              544.88 |    50.51 |            9.3% / 1078.8% |              516.83 |  52.30 |            10.1% / 988.2% |
| Miss sweep (µs)             |              486.89 |    42.70 |            8.8% / 1140.3% |              496.25 |  42.67 |            8.6% / 1163.0% |
| Retained parse heap (bytes) |              107927 |   299220 |            277.2% / 36.1% |              107927 | 196764 |            182.3% / 54.9% |
| Parse peak (bytes)          |              193957 |   636936 |            328.4% / 30.5% |              193957 | 432024 |            222.7% / 44.9% |

**128-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |     TSL | Consumption / performance |
| --------------------------- | ------------------: | -------: | ------------------------: | ------------------: | ------: | ------------------------: |
| Construct (µs)              |             8814.20 |  1087.20 |            12.3% / 810.7% |             9301.95 |  650.90 |            7.0% / 1429.1% |
| Parse (µs)                  |             9459.20 |  2670.80 |            28.2% / 354.2% |             9550.90 | 1481.25 |            15.5% / 644.8% |
| Serialize (µs)              |              534.50 |   503.40 |            94.2% / 106.2% |              489.45 |  459.50 |            93.9% / 106.5% |
| Hit sweep (µs)              |             8574.55 |   212.85 |            2.5% / 4028.4% |             8434.00 |  203.60 |            2.4% / 4142.4% |
| Miss sweep (µs)             |             7899.55 |   202.90 |            2.6% / 3893.3% |             7733.45 |  177.20 |            2.3% / 4364.2% |
| Retained parse heap (bytes) |              410087 |  1196244 |            291.7% / 34.3% |              410087 |  786588 |            191.8% / 52.1% |
| Parse peak (bytes)          |              652933 |  2459976 |            376.8% / 26.5% |              652933 | 1640664 |            251.3% / 39.8% |

#### Key-sorted objects

Sorted objects do not use the ordered-map backend, so only the built-in build is shown.

**8-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |                1.14 |     1.45 |      127.2% |                    78.6% |
| Parse (µs)                  |                2.99 |     2.98 |       99.7% |                   100.3% |
| Serialize (µs)              |                0.96 |     1.53 |      159.4% |                    62.7% |
| Hit sweep (µs)              |                0.41 |     0.39 |       95.1% |                   105.1% |
| Miss sweep (µs)             |                0.32 |     0.29 |       90.6% |                   110.3% |
| Retained parse heap (bytes) |                1376 |     1904 |      138.4% |                    72.3% |
| Parse peak (bytes)          |                1401 |     3808 |      271.8% |                    36.8% |

**8-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |               65.55 |    99.49 |      151.8% |                    65.9% |
| Parse (µs)                  |               95.85 |   127.80 |      133.3% |                    75.0% |
| Serialize (µs)              |               19.35 |    46.31 |      239.3% |                    41.8% |
| Hit sweep (µs)              |               29.94 |    32.20 |      107.5% |                    93.0% |
| Miss sweep (µs)             |               26.50 |    30.04 |      113.4% |                    88.2% |
| Retained parse heap (bytes) |               41056 |    57456 |      139.9% |                    71.5% |
| Parse peak (bytes)          |               41081 |   114912 |      279.7% |                    35.7% |

**8-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |              286.20 |   432.00 |      150.9% |                    66.2% |
| Parse (µs)                  |              404.55 |   518.55 |      128.2% |                    78.0% |
| Serialize (µs)              |               82.05 |   200.00 |      243.8% |                    41.0% |
| Hit sweep (µs)              |              156.50 |   174.35 |      111.4% |                    89.8% |
| Miss sweep (µs)             |               99.95 |   154.50 |      154.6% |                    64.7% |
| Retained parse heap (bytes) |              163936 |   229488 |      140.0% |                    71.4% |
| Parse peak (bytes)          |              163961 |   458976 |      279.9% |                    35.7% |

**128-byte keys, 16 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |                1.76 |     2.52 |      143.2% |                    69.8% |
| Parse (µs)                  |                6.79 |     9.58 |      141.1% |                    70.9% |
| Serialize (µs)              |                4.32 |     4.13 |       95.6% |                   104.6% |
| Hit sweep (µs)              |                0.48 |     0.47 |       97.9% |                   102.1% |
| Miss sweep (µs)             |                0.27 |     0.23 |       85.2% |                   117.4% |
| Retained parse heap (bytes) |                3680 |     4208 |      114.3% |                    87.5% |
| Parse peak (bytes)          |                3991 |     8704 |      218.1% |                    45.9% |

**128-byte keys, 512 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |               90.62 |   151.90 |      167.6% |                    59.7% |
| Parse (µs)                  |              239.69 |   377.66 |      157.6% |                    63.5% |
| Serialize (µs)              |              132.32 |   153.96 |      116.4% |                    85.9% |
| Hit sweep (µs)              |               45.85 |    44.83 |       97.8% |                   102.3% |
| Miss sweep (µs)             |               20.75 |    33.29 |      160.4% |                    62.3% |
| Retained parse heap (bytes) |              114784 |   131184 |      114.3% |                    87.5% |
| Parse peak (bytes)          |              115095 |   262656 |      228.2% |                    43.8% |

**128-byte keys, 2048 entries**

| Metric                      | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| --------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Construct (µs)              |              400.25 |   733.35 |      183.2% |                    54.6% |
| Parse (µs)                  |             1023.15 |  1525.50 |      149.1% |                    67.1% |
| Serialize (µs)              |              554.95 |   548.75 |       98.9% |                   101.1% |
| Hit sweep (µs)              |              185.50 |   244.25 |      131.7% |                    75.9% |
| Miss sweep (µs)             |               81.05 |   174.20 |      214.9% |                    46.5% |
| Retained parse heap (bytes) |              458848 |   524400 |      114.3% |                    87.5% |
| Parse peak (bytes)          |              459159 |  1049088 |      228.5% |                    43.8% |

#### Nested data

The nested workload contains an array of 32 records, including nested objects, arrays, strings, booleans, null, integers, and floats.

**Ordered objects**

| Metric                              | nlohmann (baseline) | Built-in | Consumption / performance | nlohmann (baseline) |    TSL | Consumption / performance |
| ----------------------------------- | ------------------: | -------: | ------------------------: | ------------------: | -----: | ------------------------: |
| Compact parse (µs)                  |               48.12 |   163.82 |            340.4% / 29.4% |               51.00 | 109.36 |            214.4% / 46.6% |
| Indented parse (µs)                 |               54.80 |   164.09 |            299.4% / 33.4% |               54.26 | 110.10 |            202.9% / 49.3% |
| Copy (µs)                           |               11.14 |    17.14 |            153.9% / 65.0% |               11.27 |  13.48 |            119.6% / 83.6% |
| Serialize (µs)                      |                6.40 |    19.12 |            298.8% / 33.5% |                5.93 |  18.99 |            320.2% / 31.2% |
| Retained compact-parse heap (bytes) |               14448 |    80183 |            555.0% / 18.0% |               14448 |  61703 |            427.1% / 23.4% |
| Parse peak (bytes)                  |               30407 |   161430 |            530.9% / 18.8% |               30407 | 124190 |            408.4% / 24.5% |

**Key-sorted objects**

| Metric                              | nlohmann (baseline) | libjsonc | Consumption | Performance / efficiency |
| ----------------------------------- | ------------------: | -------: | ----------: | -----------------------: |
| Compact parse (µs)                  |               38.68 |   104.33 |      269.7% |                    37.1% |
| Indented parse (µs)                 |               44.67 |   107.88 |      241.5% |                    41.4% |
| Copy (µs)                           |               15.11 |     8.97 |       59.4% |                   168.5% |
| Serialize (µs)                      |                6.21 |    18.60 |      299.5% |                    33.4% |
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
#include <jsonc/jsonc.hpp>
#include <iostream>

int main() {
	auto result = sculk::jsonc::ordered_jsonc::parse(R"({
		// value comment
		"value": 42,
		"list": [1, 2, 3]
	})", false, false);

#ifdef JSONC_USE_EXPECTED
	if (!result) {
		std::cerr << result.error().mErrorInfo << '\n';
		return 1;
	}
	auto doc = *result;
#else
	auto doc = result;
#endif

	doc["value"] = 64;
	doc["added"] = sculk::jsonc::ordered_jsonc::array({1, 2, 3, 4});

	std::cout << doc.dump(4, false, false, true) << '\n';
}
```

## 🔩 C API

The C API is available in `include/sculk/cjsonc/jsonc.h`.
It is implemented in the compiled library target and exposes parsing, querying, mutation, dumping, and memory management helpers for objects, arrays, and scalar values.

Text-copy functions return the required byte count excluding the terminating NUL.
Pass `NULL` and zero to query the size; a nonempty output buffer is always
NUL-terminated, including when truncated. Creation and parsing return owned
handles; accessor handles are borrowed. Diagnostics are stored per thread and
can be retrieved with `jsonc_get_last_error`.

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