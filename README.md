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
#include <sculk/jsonc/libjsonc.hpp>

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
Expected-mode failures expose `category()`; parse and serialization errors also
expose a stable `parse_error_code` or `serialization_error_code` through
`error_code()`. Define `JSONC_EXPECTED_NO_DETAIL_INFO` to omit
diagnostic messages. Expected mode uses `get<T>()` rather than implicit value
conversions. In pure no-exception mode, check the type and numeric range before
conversion: invalid conversions abort.

A failed type-changing mutation can leave a value without an active alternative.
Check `is_valueless()` in any mode; `check_valid()` throws `invalid_state` in
exception mode or returns `error_type::invalid_state` in expected mode. In pure
no-exception mode `check_valid()` aborts instead. Operations that visit the
value, including range access, `size()`, `as()`, `clear()`, and serialization,
throw `invalid_state` in exception mode and abort in the other modes; check the
value before using them. A successful `emplace()` can restore the value.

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

On Windows, C API functions use the `__cdecl` calling convention.
The C floating-point value functions use `double`; reading an internal value can
lose precision or underflow to zero. A value outside the supported range returns
an error status without changing the output. C API errors also provide a
thread-local diagnostic through `jsonc_get_last_error()`. The `*_any_float` text
functions avoid conversion through `double`, though values representable internally
may be stored as native floating point rather than preserving their original text.
Use `jsonc_value_clone`, `jsonc_object_clone`, or `jsonc_array_clone` to deep-copy
an owned or borrowed handle. Each result is independently owned, includes nested
values and comments, and must be released separately with the matching
`jsonc_free_*` function. To preserve comments attached to an enclosing value,
clone the value handle rather than its borrowed object or array view.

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

MPL-2.0. See [LICENSE](LICENSE). Prebuilt archives also include
`THIRD_PARTY_NOTICES` with the TSL backend's MIT license notice.
