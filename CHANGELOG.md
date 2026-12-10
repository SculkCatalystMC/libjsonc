# Changelog

## [Unreleased]

- Add precise byte/line/column parse diagnostics, preserve nested comment and Unicode errors, and report types, keys, bounds, and invalid UTF-8 locations in C++ errors.
- Make detailed expected error fields private; use `code()` and `message()` to access them.
- Rewrite the C API and add access to parsing errors.
- Add exception-control options and use `long double` for floating-point values.
- Add a macOS `charconv` fallback.
- Fix iterator and comment handling, and expand tests across both ordered-map backends.
- Build and test Windows, Linux, and macOS on x64 and ARM64, and publish shared C API packages with SHA256 checksums.
- Fix Windows CI configuration and eliminate build warnings from the example and third-party headers.
- Restore exception unwinding in MSVC tests and configure no-exception tests consistently with the MSVC standard library.
- Remove Linux shared-library dependencies on libc++ and libc++abi, validate dynamic dependencies, and include the required glibc symbol version in package names.
- Limit parser nesting to 128 containers by default; configure the initial limit with `JSONC_MAX_PARSE_DEPTH` or change it at runtime through the C and C++ APIs.
- Align ordered-object entry traversal and map conversion across backends, consolidate tests, and run clang-tidy in CI.
- Store ordered entries contiguously in both backends, using `tsl::ordered_map` directly when enabled. Ordered entry proxies borrow their keys and values; object mutations may invalidate iterators and references. Retain key comments when converting between ordering policies.
- Compare backend behavior with a deterministic operation trace and benchmark multiple object sizes, key lengths and allocation footprints. Add an optional pure-JSON comparison with nlohmann/json.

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
