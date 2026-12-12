# JSON with Comments for C++23

<p align="center">
	<a href="./README.md"><img alt="English" src="https://img.shields.io/badge/Language-English-1f6feb"></a>
	<a href="./README.zh.md"><img alt="Simplified Chinese" src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-0f766e"></a>
</p>

**libjsonc** is a C++23 library for working with JSON and JSON with Comments
(JSONC). Its C++ API is header-only; an optional compiled C API is available
for C and mixed-language projects.

The library focuses on configuration files and applications that need to read,
edit, and save JSONC. It balances features and ease of use with competitive
performance, and is a high-performance choice for specific workloads. See the
[benchmark results and analysis](BENCHMARKS.md).

## Features

- Header-only C++ API.
- Support for JSON and JSONC documents.
- Ordered and key-sorted object models.
- Optional preservation and editing of JSONC comments.
- Text preservation for large integers and some high-precision floating-point values.
- Optional compiled C API for C and mixed-language projects.
- Configurable error handling: exceptions, `std::expected`, or no-exception parsing.
- CMake build support.
- Optional static and shared C API libraries.
- Built-in ordered-object backend, with optional `tsl::ordered_map` integration.

In the pure JSON benchmark, parsing an ordered object with 512 entries and
8-byte keys took 101.94 µs with the built-in backend and 110.34 µs with TSL.
The corresponding `nlohmann::ordered_json` measurements were 339.76 µs and
332.20 µs, for relative throughput of 333.3% and 301.1%, respectively. See
the benchmark document for methodology, additional workloads, and analysis.

## Quick start

Include the public header and parse or write a document:

```cpp
#include <sculk/jsonc/jsonc.hpp>

#include <iostream>

int main() {
    auto document = sculk::jsonc::ordered_jsonc::parse(R"({
        // JSONC keeps comments with the document.
        "enabled": true
    })");

    document["enabled"] = false;
    std::cout << document.dump(2) << '\n';
}
```

By default, parsing and serialization report errors with exceptions. Define
`JSONC_USE_EXPECTED` to use `std::expected`, or `JSONC_NO_EXCEPTION` to use
optional parse results and `try_dump` for serialization.

## Use with CMake

Add the repository to your project and link the header-only C++ target:

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::libjsonc)
```

The C++ API needs no separate library build. To build the optional C API:

```powershell
cmake -S . -B build -DJSONC_BUILD_C_API=ON
cmake --build build --config Release
```

Then link `libjsonc::capi` from CMake. The C API is declared in
`include/sculk/cjsonc/jsonc.h`.

## Object types

The main types are in the `sculk::jsonc` namespace:

- `ordered_json` / `ordered_jsonc`: insertion-ordered objects.
- `sorted_flat_json` / `sorted_flat_jsonc`: key-sorted objects with contiguous storage.
- `sorted_node_json` / `sorted_node_jsonc`: key-sorted objects with node storage.

The `json` and `jsonc` aliases use the flat types. JSON types do not retain
comments; JSONC types do.

## Requirements

- CMake 3.24 or newer when using the CMake project.
- A compiler with C++23 support.

## License

MPL-2.0. See [LICENSE](LICENSE).
