# Changelog

## [Unreleased]

## [2.2.0]

### Breaking changes

- Remove the flat sorted backend and rename the remaining sorted types to `sorted_json` and `sorted_jsonc`.
- Make `json` and `jsonc` use insertion-ordered objects by default; allocator-aware and PMR aliases explicitly specify ordering.
- Replace both ordered-object backends with one self-contained implementation; TSL is no longer a dependency.
- Replace the `builtin` and `tsl` CMake targets with `libjsonc::libjsonc`; remove the TSL C API variants.
- Change the C++ ABI namespace to `abi_v2_2_0`; recompile consumers.
- Make C++ value storage and expected error types allocator-aware; recompile consumers and update code that names affected types.
- Comment setters accept the JSON type's allocator-aware `comment_list_type` instead of a separate default-allocator container overload.
- String conversion and `get<string_type>()` return copies using the JSON value's allocator.
- Make C++ allocator propagation for copy assignment, move assignment, and swap follow `std::allocator_traits`.

### Improvements

- Add an optional C++ named module target for `import sculk.jsonc`.
- Correct extended-precision floating-point parsing with MinGW libstdc++.
- Construct JSON strings from NUL-terminated character pointers instead of converting them to booleans; reject null string pointers.
- Optimize ordered-object hashing, collision handling, rehashing, copying, and last-element removal.
- Support stateful C++ allocators throughout value trees, parsing, serialization, and detailed expected errors, with PMR aliases.
- Add one-time C API allocator selection, with `malloc`/`free` defaults and allocator-aware handles, buffers, and caches.
- Add an optional C++ named module target for `import sculk.jsonc`.
- Correct extended-precision floating-point parsing with MinGW libstdc++.

### Tests and tooling

- Add deterministic property tests covering parsing, serialization, numeric boundaries, and JSONC comment roundtrips.
- Add an optional Clang libFuzzer target with AddressSanitizer and a seed corpus.

## [2.1.0]

### Features

- Add independently owned deep-copy operations for C API value, object, and array handles.
- Add C API value construction, setters, container-to-value copies, and generic array value insertion.

### Fixes and improvements

- Validate input without catching parse exceptions while preserving the parser's syntax and options.

### Breaking changes

- Replace C++ expected errors with independent generic, parse, and serialization error information and stable detailed error codes.
- Report valueless value visitation with `invalid_state` and provide `is_valueless()` and `check_valid()` for state checks.
- Check numeric conversions for invalid values and range errors, and disable implicit value conversions in expected mode.
- Redesign the C API around status codes, output parameters, non-mutating reads, and explicit value creation.
- Update the C++ ABI namespace to `abi_v2_1_0`. Recompile C and C++ consumers.

## [2.0.2]

### Fixes and improvements

- Reject non-finite C API floating-point writes and report non-finite values during serialization instead of emitting invalid JSON.

## [2.0.1]

### Breaking changes

- Change the C API floating-point value functions from `long double` to `double` and explicitly use `__cdecl` on Windows. Recompile C API consumers.
- Change the C++ inline ABI namespace to `abi_v2_0_1`, with suffixes for error-handling modes and the TSL backend. Recompile C++ consumers and libraries that exchange JSONC types.
- Rename the source-tree public headers to `sculk/jsonc/libjsonc.hpp` and `sculk/cjsonc/libjsonc.h`.

### Build and distribution

- Provide installable CMake targets for both C++ backends and the static and shared C API variants.
- Include both C API backends in official archives and label Linux GNU and minimum macOS versions in package names.
- Place the prebuilt C API header at `include/libjsonc.h` in release archives.
- Bundle the Windows and Linux C++ runtimes in prebuilt C API libraries, and target macOS 13.4 with the system libc++.

## [2.0.0]

### Features

- Preserve floating-point input text when conversion would change its decimal value.
- Limit parser nesting to 128 containers by default, with compile-time and runtime configuration.
- Improve parse and serialization diagnostics with byte/line/column locations, nested error causes, and details about types, keys, bounds, and invalid UTF-8.
- Add configurable exception handling and `std::expected` results.
- Rewrite the C API and expose parsing errors.

### Fixes and improvements

- Fix iterator and comment handling, and align ordered-object traversal and conversions across backends.
- Store ordered-object entries contiguously and retain key comments when converting between ordering policies.
- Add a macOS `charconv` fallback.

### Build and distribution

- Build and test on Windows, Linux, and macOS for x64 and ARM64.
- Publish shared C API packages with SHA256 checksums and Linux glibc requirements in package names.

## [1.4.1]

- Fix serialization, a debug-build assertion, and GCC builds.
- Disable tests by default and add CI build tests.

## [1.4.0]

- Migrate the build system and reorganize the source tree.
- Change the ABI version and namespace, use lowercase names, and optimize the C API.

## [1.3.1]

- Add parent types and conversions between JSONC types.
- Fix parsing of arbitrary numbers.

## [1.3.0]

- Add JSON support without comments and rewrite the ordered map.
- Fix ordered-map copying, conditional member types, and missing includes.

## [1.2.0]

- Add high-precision floating-point parsing, ordered templates, and C API number conversions.
- Fix number parsing, truncation, key indexing, and C API omissions.
- Update names and move object and array implementations into internal types.

## [1.1.1]

- Fix the C API and builds using `JSONC_USE_EXPECTED`.

## [1.1.0]

- Add version control and update C type naming.

## [1.0.0]

- Initial release with JSONC parsing and serialization, ordered maps and iterators, comment operations, merge patch, big integers, and a C API.
