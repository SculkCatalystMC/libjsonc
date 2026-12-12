# JSON with Comments for C++23

<p align="center">
	<a href="./README.md"><img alt="English" src="https://img.shields.io/badge/Language-English-1f6feb"></a>
	<a href="./README.zh.md"><img alt="Simplified Chinese" src="https://img.shields.io/badge/Language-%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-0f766e"></a>
</p>

**libjsonc** is a C++23 library for working with JSON and JSON with Comments
(JSONC). Its C++ API is header-only; an optional compiled C API is available
for C and mixed-language projects.

The library is designed for configuration files and applications that need to
read, edit, and save JSONC without losing the comments that explain the data.
It balances comprehensive comment support, ease of use, and competitive
performance, and is a high-performance choice for specific workloads. See the
[benchmark results and analysis](BENCHMARKS.md).

## Features

- Header-only C++ API.
- Support for JSON and JSONC documents.
- Ordered and key-sorted object models.
- Full JSONC comment parsing and preservation, with comments treated as
  first-class document data that can be inspected, edited, and serialized.
- Text preservation for large integers and some high-precision floating-point values.
- Optional compiled C API for C and mixed-language projects.
- Configurable error handling: exceptions, `std::expected`, or no-exception parsing.
- CMake build support.
- Optional static and shared C API libraries.
- Built-in ordered-object backend, with optional `tsl::ordered_map` integration.

## JSONC with first-class comments

Many JSON libraries accept comments as input extensions and then discard them.
libjsonc is designed to preserve comments as part of the document: JSONC
parsing retains them, edits can operate on comment data, and serialization
writes them back out. This makes the library suitable for configuration files
where comments carry documentation or user-authored context, not just syntax.
Use the JSONC types when comments matter; the JSON types intentionally do not
store comments.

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

Add the repository to your project and choose a header-only C++ target:

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::builtin)
```

When used as a subdirectory, the built-in backend is available by default.
Set `JSONC_USE_TSL_ORDERED_MAP=ON` before `add_subdirectory` to also enable
`libjsonc::tsl`, or set `JSONC_BUILD_ALL_VARIANTS=ON` to build every variant.

To build and install all variants as a standalone project:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release --prefix <install-directory>
```

Add the install prefix to `CMAKE_PREFIX_PATH` when configuring another project.
The installed package provides six targets:

```cmake
find_package(libjsonc 2 CONFIG REQUIRED)

# Choose one C++ backend:
target_link_libraries(cpp_app PRIVATE libjsonc::builtin) # or libjsonc::tsl

# Choose one C API variant:
target_link_libraries(c_app PRIVATE libjsonc::capi_static)
# Alternatives: libjsonc::capi_shared, libjsonc::capi_static_tsl,
#               libjsonc::capi_shared_tsl.
```

Each target can also be requested as a component, e.g.
`find_package(libjsonc CONFIG REQUIRED COMPONENTS capi_shared)`. A single
program must not mix backends or C API linkage variants. When using both APIs,
select matching backends. Static C API consumers must enable C++ to link its
runtime; shared-library consumers must make the DLL or shared library available
at runtime.
Error-handling modes and backends use distinct C++ ABIs; do not pass C++ values
between configurations. Configure the C and C++ API parse-depth limits
separately rather than relying on shared runtime state.

The full build first searches for `tsl-ordered-map` 1.2 or a compatible newer
version and fetches 1.2.0 only if needed. Its headers, including their MIT
license notices, are installed with libjsonc. Consumers do not need to find or
download TSL. To build only one backend and C API variant, disable
`JSONC_BUILD_ALL_VARIANTS` and use `JSONC_USE_TSL_ORDERED_MAP`,
`JSONC_BUILD_C_API`, and `JSONC_BUILD_SHARED_LIBRARY` as needed.

When building the shared C API, release archives are created explicitly with
`cmake --build build --config Release --target libjsonc_package` in
`build/artifacts`.

## Object types

The main types are in the `sculk::jsonc` namespace:

- `ordered_json` / `ordered_jsonc`: insertion-ordered objects.
- `sorted_flat_json` / `sorted_flat_jsonc`: key-sorted objects with contiguous storage.
- `sorted_node_json` / `sorted_node_jsonc`: key-sorted objects with node storage.

The `json` and `jsonc` aliases use the flat types. JSON types do not retain
comments; JSONC types do.

## Requirements

- CMake 3.20 or newer when using the CMake project.
- A compiler with C++23 support.

## License

MPL-2.0. See [LICENSE](LICENSE).
