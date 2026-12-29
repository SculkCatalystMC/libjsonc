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
- Self-contained insertion-ordered object storage.

## JSONC with first-class comments

Many JSON libraries accept comments as input extensions and then discard them.
libjsonc is designed to preserve comments as part of the document: JSONC
parsing retains them, edits can operate on comment data, and serialization
writes them back out. This makes the library suitable for configuration files
where comments carry documentation or user-authored context, not just syntax.
Use the JSONC types when comments matter; the JSON types intentionally do not
store comments.

The [benchmark document](BENCHMARKS.md) compares current JSON types and
describes ordered-object operation costs.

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

## Custom allocators

The `basic_ordered_json`, `basic_sorted_json` and corresponding
`basic_*jsonc` aliases accept an allocator type, including stateful allocators.
The existing aliases use `std::allocator<std::byte>`. The `pmr` namespace
provides convenience aliases for `std::pmr::polymorphic_allocator<std::byte>`:

```cpp
#include <sculk/jsonc/libjsonc.hpp>
#include <memory_resource>

std::pmr::monotonic_buffer_resource resource;
using json = sculk::jsonc::pmr::ordered_jsonc;
json::allocator_type allocator{&resource};
auto document = json::parse_full(R"({"name": "example"})", false, false, true, allocator);
auto text = document.dump();
```

In this example the default exception mode is used. Pass the allocator as the
last argument to `parse`, `parse_full`, or `validate`, or to an allocator-aware
constructor or factory. `get_allocator()` returns the value's allocator.
Comment setters accept the JSON type's `comment_list_type`; use that type when
constructing comment lists for a custom allocator.
`get<string_type>()` and implicit string conversion (when enabled) copy with
the JSON value's allocator.
NUL-terminated `const char*` values construct JSON strings. A null string
pointer throws `type_error` in exception mode and aborts in `JSONC_NO_EXCEPTION`
or `JSONC_USE_EXPECTED` mode; `nullptr` itself constructs a JSON null.

Values, their nested storage and comments, parsing and serialization buffers,
serialized strings, and detailed `std::expected` messages use the selected
allocator. Standard-library formatting internals and exception storage are not
covered by this guarantee; caller-requested conversions to separately owned
types use those types' own allocation rules.

The allocator's resource must outlive every value and allocator-backed output
or error that uses it. Copy assignment, move assignment, and swap follow the
corresponding `std::allocator_traits` propagation traits. When assignment does
not propagate the allocator, the destination retains its allocator; unequal
allocators may require rebuilding the affected values. When swap does not
propagate the allocator, the two allocators must compare equal, as with standard
allocator-aware containers.
Copy construction without an explicit allocator uses
`allocator_traits::select_on_container_copy_construction`; for PMR this selects
the current default resource. Supply an allocator explicitly to select another.

### C API allocator

The compiled C API uses `malloc` and `free` by default. To use callbacks,
call `jsonc_set_allocator(allocate, deallocate)` before the first C API
allocation. Both callbacks are required; a successful call permanently selects
them. If allocation happens first, the defaults are permanently selected
instead. Later attempts return `JSONC_ERROR_INVALID_STATE`; invalid callbacks
return `JSONC_ERROR_INVALID_ARGUMENT` without selecting an allocator.

The callbacks have `malloc`/`free`-compatible signatures and must be
thread-safe. The allocation callback returns `NULL` on failure and provides
ordinary `malloc` alignment; the library handles stricter alignments.
Callbacks must not throw, reenter the library, or be unloaded while any
handles, iterators, or thread-local dump caches remain. Clear caches in their
owning threads or wait for those threads to exit before releasing the callback
implementation. Allocation failures use the existing error reporting.

Library-owned C API values, handles, iterators, dynamically allocated
diagnostic strings, temporary buffers and dump caches use these callbacks. The
last-error buffer itself is fixed-size and thread-local. Standard-library formatting
internals, exception storage, and operating-system runtime allocations are
outside that guarantee. The allocator is local to the C API library instance;
the library does not replace the process-wide C++ allocation functions.

## Use with CMake

Add the repository to your project and choose a header-only C++ target:

```cmake
add_subdirectory(path/to/JSONC)
target_link_libraries(your_target PRIVATE libjsonc::libjsonc)
```

When used as a subdirectory, only the header-only C++ target is enabled by
default. Set `JSONC_BUILD_ALL_VARIANTS=ON` to build both C API linkage variants.

To build and install all variants as a standalone project:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release --prefix <install-directory>
```

Add the install prefix to `CMAKE_PREFIX_PATH` when configuring another project.
The installed full package provides three targets:

```cmake
find_package(libjsonc 2 CONFIG REQUIRED)

# C++:
target_link_libraries(cpp_app PRIVATE libjsonc::libjsonc)

# Choose one C API variant:
target_link_libraries(c_app PRIVATE libjsonc::capi_static)
# Alternative: libjsonc::capi_shared.
```

On Windows, C API functions use the `__cdecl` calling convention.
The C floating-point value functions use `double`; reading an internal value can
lose precision or underflow to zero. A value outside the supported range returns
an error status without changing the output. C API errors also provide a
thread-local diagnostic through `jsonc_get_last_error()`. The `*_any_float` text
functions avoid conversion through `double`, though values representable internally
may be stored as native floating point rather than preserving their original text.

## Object types

The main types are in the `sculk::jsonc` namespace:

- `ordered_json` / `ordered_jsonc`: insertion-ordered objects.
- `sorted_json` / `sorted_jsonc`: key-sorted objects.

`json` aliases `ordered_json`; `jsonc` aliases `ordered_jsonc`. JSON types do not
retain comments; JSONC types do.

## Property tests and fuzzing

Enable `JSONC_ENABLE_TEST` to build `libjsonc_properties` and run it with CTest.
It exercises deterministic generated JSON and JSONC documents, numeric
boundaries, comments and parsing options.

The optional `JSONC_BUILD_FUZZER` target uses Clang's libFuzzer and
AddressSanitizer. On Windows, run the following in a Visual Studio developer
PowerShell with LLVM, Ninja and CMake installed:

```powershell
cmake -S . -B build-fuzz -G Ninja -DCMAKE_CXX_COMPILER=clang++ `
  -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc `
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DJSONC_BUILD_ALL_VARIANTS=OFF `
  -DJSONC_ENABLE_TEST=ON -DJSONC_BUILD_FUZZER=ON
cmake --build build-fuzz --target libjsonc_properties libjsonc_fuzzer
ctest --test-dir build-fuzz -R "^libjsonc_properties$" --output-on-failure
Copy-Item tests\fuzz_corpus build-fuzz\corpus -Recurse
$env:PATH = "$(clang++ -print-resource-dir)\lib\windows;$env:PATH"
.\build-fuzz\libjsonc_fuzzer.exe .\build-fuzz\corpus -runs=10000 `
  -max_len=4096 -artifact_prefix=build-fuzz\
```

Use a copy of the seed corpus: libFuzzer adds inputs to its corpus directory.
Failure artifacts are written to the specified artifact directory and can be
replayed by passing the artifact path to `libjsonc_fuzzer`. The Windows build
uses the static MSVC runtime and disables STL container annotations to match
LLVM's libFuzzer runtime; AddressSanitizer remains enabled.

## Requirements

- CMake 3.20 or newer when using the CMake project.
- A compiler with C++23 support.

## License

MPL-2.0. See [LICENSE](LICENSE). Prebuilt archives also include
`THIRD_PARTY_NOTICES` with the MIT notice for the referenced TSL implementation.
