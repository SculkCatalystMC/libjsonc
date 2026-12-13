// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#ifndef SCULK_CJSONC_JSONC_H
#define SCULK_CJSONC_JSONC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) && defined(JSONC_BUILDING_LIBRARY)
#define JSONC_API __declspec(dllexport)
#elif defined(_WIN32) && defined(JSONC_DLL)
#define JSONC_API __declspec(dllimport)
#elif defined(JSONC_BUILDING_LIBRARY)
#define JSONC_API __attribute__((visibility("default")))
#else
#define JSONC_API
#endif

#if defined(_WIN32)
#define JSONC_CALL __cdecl
#else
#define JSONC_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct jsonc_variant_handle*        jsonc_variant_t;
typedef struct jsonc_object_handle*         jsonc_object_t;
typedef struct jsonc_array_handle*          jsonc_array_t;
typedef struct jsonc_object_iterator_state* jsonc_object_iterator_t;
typedef struct jsonc_array_iterator_state*  jsonc_array_iterator_t;

/**
 * @brief Numeric value-type identifiers returned by jsonc_get_variant_type(),
 * jsonc_object_get_type(), and jsonc_array_get_type().
 *
 * These integer values are stable API identifiers and are not C enum values so
 * callers may use them in switch statements without depending on enum size.
 */

#define JSONC_VALUE_TYPE_INVALID              (-1)
#define JSONC_VALUE_TYPE_NULL                 0
#define JSONC_VALUE_TYPE_BOOLEAN              1
#define JSONC_VALUE_TYPE_SIGNED               2
#define JSONC_VALUE_TYPE_UNSIGNED             3
#define JSONC_VALUE_TYPE_FLOAT                4
#define JSONC_VALUE_TYPE_STRING               5
#define JSONC_VALUE_TYPE_OBJECT               6
#define JSONC_VALUE_TYPE_ARRAY                7
#define JSONC_VALUE_TYPE_BIG_INTEGER          8
#define JSONC_VALUE_TYPE_HIGH_PRECISION_FLOAT 9

/**
 * @brief C API ownership and error conventions.
 *
 * Windows C API functions use the __cdecl calling convention.
 * The floating-point value functions use double at the C boundary. Conversion
 * from internal values can lose precision or underflow to zero. If a value
 * cannot be converted within the supported range, the getters return zero and
 * set the last error. The *_any_float text functions avoid this double
 * conversion; values representable internally may still be stored as native
 * floating point rather than preserving their original text.
 *
 * Creation and parsing functions return owned handles; release each owned
 * handle exactly once with its matching free function. Handles obtained from
 * variant/object/array accessors are borrowed views into their parent and must
 * not be freed independently. Borrowed handles become invalid when the parent
 * is destroyed or changed. Set-object and set-array functions copy values.
 * The handle types are distinct opaque pointers; callers must not interchange
 * them or dereference them. Their types do not distinguish owned and borrowed handles.
 * String pointers returned by getters are borrowed and remain valid only until
 * the owning value is changed or destroyed.
 *
 * Value-oriented object accessors use indexed lookup: reading or testing a
 * missing key inserts a null value before the operation. Setters create or
 * replace their key; jsonc_object_contains() does not insert a value.
 *
 * Text-copy functions return the required byte count excluding the terminating
 * NUL. On success, if @p data is non-NULL and @p length is nonzero, they copy
 * as much as fits and NUL-terminate; passing NULL/0 queries the required size.
 * On an exception, they return SIZE_MAX and leave the destination unchanged.
 * The dump functions also return SIZE_MAX without writing if a string, object
 * key or emitted comment contains invalid UTF-8, or when a comment cannot
 * be serialized safely. Comments are not ASCII-escaped.
 * Parse and serialization diagnostics exceeding the per-thread buffer are truncated with "...".
 * Zero-length text can validly return zero; use each function's documented
 * return value to distinguish it from failure. Last-error state is per-thread
 * and sticky: documented failures replace it, successful calls leave it
 * unchanged, and jsonc_clear_last_error() clears it. Its pointer remains valid
 * until an API call changes that thread's diagnostic.
 *
 * The dump functions retain one serialized result per thread when the
 * destination is NULL or too small. A subsequent matching call can reuse it;
 * a full write releases it. Changing the handle, dump function, or formatting
 * arguments replaces it. Any C API operation that may modify or destroy data
 * invalidates cached results in all threads, including when it fails; unrelated
 * modifications can therefore force reserialization. An invalidated result is
 * released on the next dump, jsonc_clear_dump_cache(), or thread exit.
 * The cache does not make concurrent access to the same value safe; callers
 * must synchronize such access. Writes outside the C API cannot be tracked.
 *
 * The compiled C API catches allocation and other C++ exceptions at operations
 * that may throw. Allocation failure sets "out of memory"; other exceptions
 * set "unexpected C++ exception". On exception, pointer functions return NULL,
 * bool functions return false, numeric functions return zero, and
 * jsonc_object_get_type() returns JSONC_VALUE_TYPE_INVALID; void functions only set the diagnostic.
 * Text-copy functions return SIZE_MAX as described above. Because zero and
 * false can also be valid results, clear the diagnostic before a call and
 * inspect it afterward when a failure must be distinguished from success.
 *
 * Mutating operations may have partially modified their input when an exception
 * occurs; no general rollback or continued usability is guaranteed. Explicit
 * aborts and termination inside noexcept functions cannot be caught.
 *
 * Unless explicitly stated otherwise, handles, keys, and indices must be valid
 * for the requested operation. String inputs must be non-NULL NUL-terminated
 * strings; length-aware variants accept explicit byte ranges and document
 * whether NULL is valid for an empty range. Value/string setters explicitly
 * reject NULL, while comment setters use NULL to clear comments. Invalid handles
 * or wrong value types are caller errors and are not converted into recoverable
 * API errors.
 */
/**
 * @brief Get the library version as a stable, static NUL-terminated string.
 * @return Pointer to a static NUL-terminated version string; caller does not own it.
 */
JSONC_API const char* JSONC_CALL jsonc_get_library_version_string(void);

/**
 * @brief Get the major component of the library semantic version.
 * @return Major component of the library semantic version.
 */
JSONC_API uint8_t JSONC_CALL jsonc_get_library_version_major(void);
/**
 * @brief Get the minor component of the library semantic version.
 * @return Minor component of the library semantic version.
 */
JSONC_API uint8_t JSONC_CALL jsonc_get_library_version_minor(void);
/**
 * @brief Get the patch component of the library semantic version.
 * @return Patch component of the library semantic version.
 */
JSONC_API uint8_t JSONC_CALL jsonc_get_library_version_patch(void);

/**
 * @brief Return this thread's most recent diagnostic, or an empty string.
 * @return Pointer to this thread’s diagnostic string (empty if unset); caller does not own it.
 * @note The pointer remains valid until this thread’s diagnostic changes; successful API calls leave it unchanged.
 */
JSONC_API const char* JSONC_CALL jsonc_get_last_error(void);
/**
 * @brief Clear this thread's diagnostic without affecting other threads.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_clear_last_error(void);

/**
 * @brief Get this library instance's current maximum parse nesting depth.
 * @return Maximum number of nested arrays and objects.
 */
JSONC_API size_t JSONC_CALL jsonc_get_max_parse_depth(void);

/**
 * @brief Set this library instance's maximum parse nesting depth.
 * @param depth Positive maximum number of nested arrays and objects.
 * @return True on success, or false for zero, leaving the limit unchanged and setting the last error.
 * @note Concurrent calls are safe; each parse snapshots the limit at its start.
 * @note Excessive limits can exhaust the stack during parsing or later operations.
 */
JSONC_API bool JSONC_CALL jsonc_set_max_parse_depth(size_t depth);

/**
 * @brief Release this thread's pending serialized result, if any.
 * @return No value. The last-error state is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_clear_dump_cache(void);

/**
 * @brief Parse a NUL-terminated JSONC document; returns an owned variant or NULL on failure.
 * @param content NUL-terminated JSONC document to parse; NULL is rejected.
 * @param allow_trailing_comma Whether trailing commas are accepted while parsing.
 * @return Owned variant handle on success, or NULL on invalid input, parse failure, or allocation failure.
 * @note A NULL content pointer returns NULL and sets the thread-local diagnostic.
 * @note The parser reads one value and does not require the entire input to be consumed.
 * @note jsonc_set_max_parse_depth controls the limit for nested arrays and objects (initially 128 unless configured at build time).
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_parse_content(const char* content, bool allow_trailing_comma);

/**
 * @brief Parse one JSONC value from a byte range; returns an owned variant or NULL on failure.
 * @param content Input bytes to parse; may be non-NUL-terminated but must not be NULL. At least @p length bytes must be readable.
 * @param length Number of input bytes available at @p content.
 * @param allow_trailing_comma Whether trailing commas are accepted while parsing.
 * @return Owned variant handle on success, or NULL on invalid input, parse failure, or allocation failure.
 * @note The parser reads one value and does not require the entire range to be consumed.
 * @note A NULL content pointer returns NULL and sets the thread-local diagnostic, including when @p length is zero.
 * @note jsonc_set_max_parse_depth controls the limit for nested arrays and objects (initially 128 unless configured at build time).
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_parse_content_n(const char* content, size_t length, bool allow_trailing_comma);

/**
 * @brief Parse one JSONC value and reject any unconsumed input.
 * @param content NUL-terminated JSONC input; NULL is rejected.
 * @param allow_trailing_comma Whether trailing commas are accepted.
 * @return Owned variant handle on success, or NULL on invalid input, trailing data, or allocation failure.
 * @note Trailing whitespace and comments accepted by the parser are allowed; other remaining bytes cause failure.
 * @note Uses the runtime limit set by jsonc_set_max_parse_depth.
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_parse_content_strict(const char* content, bool allow_trailing_comma);

/**
 * @brief Parse one JSONC value from a byte range and reject any unconsumed input.
 * @param content Input bytes; it must not be NULL, and at least @p length bytes must be readable.
 * @param length Number of input bytes available at @p content.
 * @param allow_trailing_comma Whether trailing commas are accepted.
 * @return Owned variant handle on success, or NULL on invalid input, trailing data, or allocation failure.
 * @note Trailing whitespace and comments accepted by the parser are allowed; other remaining bytes cause failure.
 * @note Uses the runtime limit set by jsonc_set_max_parse_depth.
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_parse_content_n_strict(const char* content, size_t length, bool allow_trailing_comma);

/**
 * @brief Return the type identifier of a variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return The corresponding JSONC_VALUE_TYPE_* identifier.
 */
JSONC_API int JSONC_CALL jsonc_get_variant_type(jsonc_variant_t handle);

/**
 * @brief Read a boolean value from a boolean variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return The boolean value read from the selected variant, object entry, or array element.
 */
JSONC_API bool JSONC_CALL jsonc_variant_to_bool(jsonc_variant_t handle);
/**
 * @brief Read a signed 64-bit value from a compatible integer variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return The requested value converted to the declared C type.
 */
JSONC_API int64_t JSONC_CALL jsonc_variant_to_signed(jsonc_variant_t handle);
/**
 * @brief Read an unsigned 64-bit value from a compatible integer variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return The requested value converted to the declared C type.
 */
JSONC_API uint64_t JSONC_CALL jsonc_variant_to_unsigned(jsonc_variant_t handle);
/**
 * @brief Read a floating-point variant as double.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return The requested value converted to the declared C type.
 */
JSONC_API double JSONC_CALL jsonc_variant_to_float(jsonc_variant_t handle);

/**
 * @brief Return a borrowed NUL-terminated string stored in the variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return Borrowed NUL-terminated string; valid only while its owning value is unchanged and alive.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API const char* JSONC_CALL jsonc_variant_as_string(jsonc_variant_t handle);
/**
 * @brief Copy a string variant's exact bytes, including any embedded NUL bytes.
 * @param handle Valid string variant handle.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return Required payload size in bytes, excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note The returned size includes embedded NUL bytes. On success, the copied payload is followed by a NUL when capacity is nonzero.
 */
JSONC_API size_t JSONC_CALL jsonc_variant_get_string_copy(jsonc_variant_t handle, char* data, size_t length);
/**
 * @brief Return the borrowed exact decimal representation of a big-integer variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return Borrowed NUL-terminated string; valid only while its owning value is unchanged and alive.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API const char* JSONC_CALL jsonc_variant_as_big_int(jsonc_variant_t handle);
/**
 * @brief Return the borrowed exact decimal representation of a high-precision-float variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return Borrowed NUL-terminated string; valid only while its owning value is unchanged and alive.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API const char* JSONC_CALL jsonc_variant_as_high_precision_float(jsonc_variant_t handle);

/**
 * @brief Return a borrowed object view of an object variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API jsonc_object_t JSONC_CALL jsonc_variant_as_object(jsonc_variant_t handle);
/**
 * @brief Return a borrowed array view of an array variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API jsonc_array_t JSONC_CALL jsonc_variant_as_array(jsonc_variant_t handle);
/**
 * @brief Copy comments before a variant; returns the required byte count excluding NUL.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_variant_get_comments_before(jsonc_variant_t handle, char* data, size_t length);
/**
 * @brief Copy comments after a variant; returns the required byte count excluding NUL.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_variant_get_comments_after(jsonc_variant_t handle, char* data, size_t length);
/**
 * @brief Replace comments before a variant; NULL clears the comments.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL has defined clear-comment semantics and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_variant_set_comments_before(jsonc_variant_t handle, const char* comments);
/**
 * @brief Replace comments after a variant; NULL clears the comments.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL has defined clear-comment semantics and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_variant_set_comments_after(jsonc_variant_t handle, const char* comments);
/**
 * @brief Apply an RFC 7396 JSON Merge Patch to lhs.
 * @param lhs Valid destination variant; it may overlap rhs.
 * @param rhs Valid patch variant, copied before lhs is modified.
 * @return True on success; false on exception, with details in the last error.
 * @note Object-patch null members delete keys; arrays and non-object patches replace values.
 * Existing object and key comments are retained except on deletion; patch object/key
 * comments are not merged. Replaced values carry patch comments.
 */
JSONC_API bool JSONC_CALL jsonc_variant_merge_patch(jsonc_variant_t lhs, jsonc_variant_t rhs);
/**
 * @brief Recursively overlay rhs onto lhs, preserving null as a value.
 * @param lhs Valid destination variant; it may overlap rhs.
 * @param rhs Valid source variant, copied before lhs is modified.
 * @param merge_list Append distinct array elements instead of replacing arrays.
 * @return True on success; false on exception, with details in the last error.
 * @note Merged object/key comments remain from lhs; replaced values carry rhs comments.
 * Source object/key comments are not merged into existing objects.
 */
JSONC_API bool JSONC_CALL jsonc_variant_deep_merge(jsonc_variant_t lhs, jsonc_variant_t rhs, bool merge_list);
/**
 * @brief Merge the comments of rhs into lhs without transferring ownership.
 * @param lhs Valid variant operand handle; it must remain alive during the call.
 * @param rhs Valid variant operand handle; it must remain alive during the call.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_variant_merge_comments(jsonc_variant_t lhs, jsonc_variant_t rhs);

/**
 * @brief Serialize a variant into a caller buffer; returns the required byte count excluding NUL.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param indent Spaces per nesting level; negative selects compact output without formatting line breaks.
 * @param ensure_ascii Whether non-ASCII characters in strings and keys are escaped; comments are unchanged.
 * @param ignore_comments Whether comments are omitted; retained comments may contain line breaks even in compact output.
 * @param multi_line_comments_format Whether the serializer uses its multi-line comment formatting.
 * @param sanitize_block_comments Remove block comment terminators when true; otherwise report a serialization error.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on serialization failure, including non-finite numbers.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_variant_dump(
    jsonc_variant_t handle,
    char*           data,
    size_t          length,
    int             indent,
    bool            ensure_ascii,
    bool            ignore_comments,
    bool            multi_line_comments_format,
    bool            sanitize_block_comments
);

/**
 * @brief Check whether an object contains key without inserting a value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if @p key exists; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_object_contains(jsonc_object_t handle, const char* key);
/**
 * @brief Check whether an object contains an exact byte-range key.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return true if the key exists; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_object_contains_n(jsonc_object_t handle, const char* key, size_t key_length);
/**
 * @brief Test whether key holds an integer value, including arbitrary-precision integers.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if the selected value has the requested numeric category; otherwise false.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API bool JSONC_CALL jsonc_object_value_is_any_int_type(jsonc_object_t handle, const char* key);
/**
 * @brief Test whether key holds a floating-point value, including high-precision floats.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if the selected value has the requested numeric category; otherwise false.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API bool JSONC_CALL jsonc_object_value_is_any_float_type(jsonc_object_t handle, const char* key);
/**
 * @brief Test whether key holds any integer or floating-point value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if the selected value has the requested numeric category; otherwise false.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API bool JSONC_CALL jsonc_object_value_is_any_number_type(jsonc_object_t handle, const char* key);
/**
 * @brief Return the JSONC_VALUE_TYPE_* identifier for key.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return The JSONC_VALUE_TYPE_* identifier for the value at @p key, or JSONC_VALUE_TYPE_INVALID on exception.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API int JSONC_CALL jsonc_object_get_type(jsonc_object_t handle, const char* key);
/**
 * @brief Get a borrowed variant view by an exact byte-range key.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return Borrowed value handle, or NULL on failure.
 * @note Reading a missing key inserts a null value. The returned handle is invalidated when the object changes or is destroyed.
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_object_get_variant_n(jsonc_object_t handle, const char* key, size_t key_length);
/**
 * @brief Copy a variant value into an object member identified by an exact byte-range key.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @param value Valid source variant handle; its value is copied.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_variant_n(jsonc_object_t handle, const char* key, size_t key_length, jsonc_variant_t value);
/**
 * @brief Read key as a boolean; key must exist and contain a boolean.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return The boolean value read from the selected variant, object entry, or array element.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API bool JSONC_CALL jsonc_object_get_bool(jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with a boolean value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Boolean value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_bool(jsonc_object_t handle, const char* key, bool value);
/**
 * @brief Create or replace key with JSON null.
 * @param handle Valid object handle.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_null(jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace an exact byte-range key with JSON null.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_null_n(jsonc_object_t handle, const char* key, size_t key_length);
/**
 * @brief Read key as a signed 64-bit integer; key must have a compatible value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return The requested value converted to the declared C type.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API int64_t JSONC_CALL jsonc_object_get_signed(jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with a signed 64-bit integer.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Signed 64-bit integer value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_signed(jsonc_object_t handle, const char* key, int64_t value);
/**
 * @brief Read key as an unsigned 64-bit integer; key must have a compatible value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return The requested value converted to the declared C type.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API uint64_t JSONC_CALL jsonc_object_get_unsigned(jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with an unsigned 64-bit integer.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Unsigned 64-bit integer value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_unsigned(jsonc_object_t handle, const char* key, uint64_t value);
/**
 * @brief Copy key's exact integer text; returns the required byte count excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_any_int(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Parse and set key from integer text; returns false and sets last error for invalid text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated integer text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 * @note Valid input creates or replaces the entry; invalid text leaves it unchanged.
 */
JSONC_API bool JSONC_CALL jsonc_object_set_any_int(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Read key as double; key must contain a compatible floating-point value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return The requested value converted to the declared C type.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API double JSONC_CALL jsonc_object_get_float(jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with a double floating-point value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value double floating-point value to store.
 * @return No value.
 * @note Non-finite values are rejected, leave the object unchanged, and set the thread-local diagnostic.
 */
JSONC_API void JSONC_CALL jsonc_object_set_float(jsonc_object_t handle, const char* key, double value);
/**
 * @brief Copy key's exact floating-point text; returns required bytes excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_any_float(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Parse and set key from floating-point text; reports invalid text through false/last error.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated floating-point text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 * @note Valid input creates or replaces the entry; invalid text leaves it unchanged.
 */
JSONC_API bool JSONC_CALL jsonc_object_set_any_float(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Copy key's exact numeric text; returns required bytes excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_any_number(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Parse and set key from integer or floating-point text; reports invalid text through false/last error.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated integer or floating-point text to parse; NULL or invalid text is rejected and reported through the return value and
 * diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 * @note Valid input creates or replaces the entry; invalid text leaves it unchanged.
 */
JSONC_API bool JSONC_CALL jsonc_object_set_any_number(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Return a borrowed string at key; key must exist and contain a string.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Borrowed NUL-terminated string; valid only while its owning value is unchanged and alive.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API const char* JSONC_CALL jsonc_object_get_string(jsonc_object_t handle, const char* key);
/**
 * @brief Copy a string member's exact bytes, addressed by an exact byte-range key.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return Required payload size in bytes, excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note The returned size includes embedded NUL bytes. On success, the copied payload is followed by a NUL when capacity is nonzero.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_string_copy_n(jsonc_object_t handle, const char* key, size_t key_length, char* data, size_t length);
/**
 * @brief Copy a NUL-terminated string into key; NULL is rejected and leaves the entry unchanged.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated string to copy; NULL is rejected and reported through the diagnostic.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_string(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Store a string using exact byte ranges for both key and value.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param value String bytes; NULL is allowed only when @p value_length is zero.
 * @param value_length Number of value bytes, including embedded NUL bytes.
 * @return No value.
 */
JSONC_API void JSONC_CALL
jsonc_object_set_string_n(jsonc_object_t handle, const char* key, size_t key_length, const char* value, size_t value_length);
/**
 * @brief Return a borrowed nested object view at key; the stored value must be an object.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API jsonc_object_t JSONC_CALL jsonc_object_get_object(jsonc_object_t handle, const char* key);
/**
 * @brief Replace key with a new empty object and return its borrowed view.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The key is replaced by a newly created empty container.
 */
JSONC_API jsonc_object_t JSONC_CALL jsonc_object_add_new_object(jsonc_object_t handle, const char* key);
/**
 * @brief Copy an object into key without transferring ownership.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Source object handle; its value is copied without transferring ownership.
 * @return No value.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_object_set_object(jsonc_object_t handle, const char* key, jsonc_object_t value);
/**
 * @brief Return a borrowed nested array view at key; the stored value must be an array.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API jsonc_array_t JSONC_CALL jsonc_object_get_array(jsonc_object_t handle, const char* key);
/**
 * @brief Replace key with a new empty array and return its borrowed view.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The key is replaced by a newly created empty container.
 */
JSONC_API jsonc_array_t JSONC_CALL jsonc_object_add_new_array(jsonc_object_t handle, const char* key);
/**
 * @brief Copy an array into key without transferring ownership.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Source array handle; its value is copied without transferring ownership.
 * @return No value.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_object_set_array(jsonc_object_t handle, const char* key, jsonc_array_t value);
/**
 * @brief Return the number of key/value entries in the object.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @return Number of entries or elements in the container.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_size(jsonc_object_t handle);
/**
 * @brief Return a borrowed key at insertion-order index; valid until the object changes.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param index Zero-based insertion-order index of an existing object key; must be less than jsonc_object_get_size(@p handle).
 * @return Borrowed NUL-terminated string; valid only while its owning value is unchanged and alive.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API const char* JSONC_CALL jsonc_object_get_key_at_index(jsonc_object_t handle, size_t index);
/**
 * @brief Copy the exact key bytes at insertion-order index.
 * @param handle Valid object handle.
 * @param index Zero-based insertion-order index of an existing key.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return Required key size in bytes, excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note The returned size includes embedded NUL bytes.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_key_at_index_copy(jsonc_object_t handle, size_t index, char* data, size_t length);
/**
 * @brief Create an owned object iterator at the first entry.
 * @param handle Valid object handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return Owned iterator handle, or NULL on allocation failure.
 * @note Release with jsonc_object_iterator_free(); returned iterator/key/value views borrow the object.
 */
JSONC_API jsonc_object_iterator_t JSONC_CALL jsonc_object_iterator_begin(jsonc_object_t handle);
/**
 * @brief Create an owned object end iterator.
 * @param handle Valid object handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return Owned end iterator handle, or NULL on allocation failure.
 * @note Release with jsonc_object_iterator_free(); an end iterator is not valid for key/value access.
 */
JSONC_API jsonc_object_iterator_t JSONC_CALL jsonc_object_iterator_end(jsonc_object_t handle);
/**
 * @brief Return whether an object iterator points to a valid entry.
 * @param iterator Owned or NULL object iterator handle.
 * @return true only when @p iterator is non-NULL and points before the object end.
 * @note NULL, end, and detached/invalid iterators are not valid; mutation can invalidate iterator validity.
 */
JSONC_API bool JSONC_CALL jsonc_object_iterator_valid(jsonc_object_iterator_t iterator);
/**
 * @brief Advance an object iterator once.
 * @param iterator Valid object iterator handle.
 * @return No value.
 * @note Advancing past end is rejected and leaves the iterator at end. NULL is accepted.
 */
JSONC_API void JSONC_CALL jsonc_object_iterator_next(jsonc_object_iterator_t iterator);
/**
 * @brief Return the borrowed key of the current object entry.
 * @param iterator Valid object iterator handle.
 * @return Borrowed NUL-terminated key, or NULL at end or for a NULL iterator.
 * @note The pointer is borrowed and may be invalidated by object mutation or destruction.
 */
JSONC_API const char* JSONC_CALL jsonc_object_iterator_key(jsonc_object_iterator_t iterator);
/**
 * @brief Copy the exact key bytes at the current object iterator position.
 * @param iterator Valid object iterator positioned at an entry.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return Required key size in bytes, excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note The returned size includes embedded NUL bytes.
 */
JSONC_API size_t JSONC_CALL jsonc_object_iterator_key_copy(jsonc_object_iterator_t iterator, char* data, size_t length);
/**
 * @brief Return a borrowed variant view of the current object entry.
 * @param iterator Valid object iterator handle.
 * @return Borrowed variant view, or NULL at end or for a NULL iterator.
 * @note The view is borrowed and may be invalidated by object mutation or destruction; do not free it independently.
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_object_iterator_value(jsonc_object_iterator_t iterator);
/**
 * @brief Release an owned object iterator.
 * @param iterator Owned iterator handle, or NULL.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_iterator_free(jsonc_object_iterator_t iterator);
/**
 * @brief Remove all key/value entries from the object.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_clear(jsonc_object_t handle);
/**
 * @brief Erase key and return true only if it was present.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if @p key existed and was removed; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_object_remove(jsonc_object_t handle, const char* key);
/**
 * @brief Erase an exact byte-range key and return true only if it was present.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return true if the key existed and was removed; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_object_remove_n(jsonc_object_t handle, const char* key, size_t key_length);

/**
 * @brief Serialize an object into a buffer; returns required bytes excluding NUL and honors dump options.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param indent Spaces per nesting level; negative selects compact output without formatting line breaks.
 * @param ensure_ascii Whether non-ASCII characters in strings and keys are escaped; comments are unchanged.
 * @param ignore_comments Whether comments are omitted; retained comments may contain line breaks even in compact output.
 * @param multi_line_comments_format Whether the serializer uses its multi-line comment formatting.
 * @param sanitize_block_comments Remove block comment terminators when true; otherwise report a serialization error.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on serialization failure.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_object_dump(
    jsonc_object_t handle,
    char*          data,
    size_t         length,
    int            indent,
    bool           ensure_ascii,
    bool           ignore_comments,
    bool           multi_line_comments_format,
    bool           sanitize_block_comments
);

/**
 * @brief Copy comments before key text; returns the required byte count excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_key_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments before an exact byte-range object key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @return Required comment bytes excluding the additional terminating NUL, or SIZE_MAX on failure.
 */
JSONC_API size_t JSONC_CALL
jsonc_object_get_key_comments_before_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Copy comments after key text; returns the required byte count excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_key_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments after an exact byte-range object key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @return Required comment bytes excluding the additional terminating NUL, or SIZE_MAX on failure.
 */
JSONC_API size_t JSONC_CALL
jsonc_object_get_key_comments_after_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Copy comments before key's value; returns the required byte count excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_value_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments before the value at an exact byte-range key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @return Required comment bytes excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note Reading a missing key inserts a null value.
 */
JSONC_API size_t JSONC_CALL
jsonc_object_get_value_comments_before_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Copy comments after key's value; returns the required byte count excluding NUL.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 * @note Indexed object lookup inserts a null value if @p key is absent.
 */
JSONC_API size_t JSONC_CALL jsonc_object_get_value_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments after the value at an exact byte-range key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @return Required comment bytes excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note Reading a missing key inserts a null value.
 */
JSONC_API size_t JSONC_CALL
jsonc_object_get_value_comments_after_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Replace comments preceding the key; NULL clears the key comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL clears comments and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_object_set_key_comments_before(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments before an exact byte-range object key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_key_comments_before_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Replace comments following the key; NULL clears the key comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL clears comments and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_object_set_key_comments_after(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments after an exact byte-range object key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_key_comments_after_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Replace comments preceding the value at key; NULL clears the value comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL clears comments and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_object_set_value_comments_before(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments before the value at an exact byte-range key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_value_comments_before_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Replace comments following the value at key; NULL clears the value comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL clears comments and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_object_set_value_comments_after(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments after the value at an exact byte-range key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_set_value_comments_after_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Compare object values for equality.
 * @param lhs Valid object operand handle; it must remain alive during the call.
 * @param rhs Valid object operand handle; it must remain alive during the call.
 * @return true if the objects are equal; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_object_equals(jsonc_object_t lhs, jsonc_object_t rhs);

/**
 * @brief Return the JSONC_VALUE_TYPE_* identifier for the indexed element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return The JSONC_VALUE_TYPE_* identifier for the element.
 */
JSONC_API int JSONC_CALL jsonc_array_get_type(jsonc_array_t handle, size_t index);
/**
 * @brief Test whether the indexed element is an integer, including arbitrary precision.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return true if the selected value has the requested numeric category; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_array_value_is_any_int_type(jsonc_array_t handle, size_t index);
/**
 * @brief Test whether the indexed element is a floating-point number.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return true if the selected value has the requested numeric category; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_array_value_is_any_float_type(jsonc_array_t handle, size_t index);
/**
 * @brief Test whether the indexed element is any supported numeric type.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return true if the selected value has the requested numeric category; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_array_value_is_any_number_type(jsonc_array_t handle, size_t index);
/**
 * @brief Get a borrowed variant view of an in-range array element.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing element.
 * @return Borrowed value handle, or NULL on failure.
 * @note The returned handle is invalidated when the array changes or is destroyed.
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_array_get_variant(jsonc_array_t handle, size_t index);
/**
 * @brief Read an in-range boolean element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return The boolean value read from the selected variant, object entry, or array element.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API bool JSONC_CALL jsonc_array_get_bool(jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with a boolean.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value Boolean value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_set_bool(jsonc_array_t handle, size_t index, bool value);
/**
 * @brief Replace an in-range array element with JSON null.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing element.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_set_null(jsonc_array_t handle, size_t index);
/**
 * @brief Append a boolean element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value Boolean value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_add_bool(jsonc_array_t handle, bool value);
/**
 * @brief Append a JSON null element.
 * @param handle Valid array handle.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_add_null(jsonc_array_t handle);
/**
 * @brief Read an in-range signed 64-bit integer element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return The requested value converted to the declared C type.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API int64_t JSONC_CALL jsonc_array_get_signed(jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with a signed 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value Signed 64-bit integer value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_set_signed(jsonc_array_t handle, size_t index, int64_t value);
/**
 * @brief Append a signed 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value Signed 64-bit integer value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_add_signed(jsonc_array_t handle, int64_t value);
/**
 * @brief Read an in-range unsigned 64-bit integer element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return The requested value converted to the declared C type.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API uint64_t JSONC_CALL jsonc_array_get_unsigned(jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with an unsigned 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value Unsigned 64-bit integer value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_set_unsigned(jsonc_array_t handle, size_t index, uint64_t value);
/**
 * @brief Append an unsigned 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value Unsigned 64-bit integer value to store.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_add_unsigned(jsonc_array_t handle, uint64_t value);
/**
 * @brief Copy the indexed element's exact integer text; returns required bytes excluding NUL.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_any_int(jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Parse and replace an in-range element from integer text; false indicates invalid text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value NUL-terminated integer text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 */
JSONC_API bool JSONC_CALL jsonc_array_set_any_int(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Parse and append an integer from text; false indicates invalid text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated integer text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 */
JSONC_API bool JSONC_CALL jsonc_array_add_any_int(jsonc_array_t handle, const char* value);
/**
 * @brief Read an in-range floating-point element as double.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return The requested value converted to the declared C type.
 * @note The selected value must have a compatible type; wrong types and invalid handles are caller errors, not recoverable API failures.
 */
JSONC_API double JSONC_CALL jsonc_array_get_float(jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with a double floating-point value.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value double floating-point value to store.
 * @return No value.
 * @note Non-finite values are rejected, leave the array unchanged, and set the thread-local diagnostic.
 */
JSONC_API void JSONC_CALL jsonc_array_set_float(jsonc_array_t handle, size_t index, double value);
/**
 * @brief Append a double floating-point value.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value double floating-point value to store.
 * @return No value.
 * @note Non-finite values are rejected and set the thread-local diagnostic; the array is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_array_add_float(jsonc_array_t handle, double value);
/**
 * @brief Copy the indexed element's exact floating-point text; returns required bytes excluding NUL.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_any_float(jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Parse and replace an in-range element from floating-point text; false indicates invalid text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value NUL-terminated floating-point text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 */
JSONC_API bool JSONC_CALL jsonc_array_set_any_float(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Parse and append a floating-point number from text; false indicates invalid text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated floating-point text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 */
JSONC_API bool JSONC_CALL jsonc_array_add_any_float(jsonc_array_t handle, const char* value);
/**
 * @brief Copy the indexed element's exact numeric text; returns required bytes excluding NUL.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_any_number(jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Parse and replace an in-range element from integer or floating-point text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value NUL-terminated integer or floating-point text to parse; NULL or invalid text is rejected and reported through the return value and
 * diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 */
JSONC_API bool JSONC_CALL jsonc_array_set_any_number(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Parse and append an integer or floating-point number from text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated integer or floating-point text to parse; NULL or invalid text is rejected and reported through the return value and
 * diagnostic.
 * @return true if parsing succeeded and the value was stored; false otherwise (failure sets the thread-local diagnostic).
 */
JSONC_API bool JSONC_CALL jsonc_array_add_any_number(jsonc_array_t handle, const char* value);
/**
 * @brief Return a borrowed string at an in-range element; the element must be a string.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Borrowed NUL-terminated string; valid only while its owning value is unchanged and alive.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API const char* JSONC_CALL jsonc_array_get_string(jsonc_array_t handle, size_t index);
/**
 * @brief Copy an array string's exact bytes, including embedded NUL bytes.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing string element.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return Required payload size in bytes, excluding the additional terminating NUL, or SIZE_MAX on failure.
 * @note The returned size includes embedded NUL bytes. On success, the copied payload is followed by a NUL when capacity is nonzero.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_string_copy(jsonc_array_t handle, size_t index, char* data, size_t length);
/**
 * @brief Copy a NUL-terminated string into an in-range element; NULL leaves it unchanged and sets an error.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value NUL-terminated string to copy; NULL is rejected and reported through the diagnostic.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_set_string(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Replace an array string with an exact byte range.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing element.
 * @param value String bytes; NULL is allowed only when @p value_length is zero.
 * @param value_length Number of value bytes, including embedded NUL bytes.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_set_string_n(jsonc_array_t handle, size_t index, const char* value, size_t value_length);
/**
 * @brief Append a copy of a NUL-terminated string; NULL is rejected and appends nothing.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated string to copy; NULL is rejected and reported through the diagnostic.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_add_string(jsonc_array_t handle, const char* value);
/**
 * @brief Append a string from an exact byte range.
 * @param handle Valid array handle.
 * @param value String bytes; NULL is allowed only when @p value_length is zero.
 * @param value_length Number of value bytes, including embedded NUL bytes.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_add_string_n(jsonc_array_t handle, const char* value, size_t value_length);
/**
 * @brief Return a borrowed nested object view from an in-range object element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API jsonc_object_t JSONC_CALL jsonc_array_get_object(jsonc_array_t handle, size_t index);
/**
 * @brief Append a new empty object and return its borrowed view.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API jsonc_object_t JSONC_CALL jsonc_array_add_new_object(jsonc_array_t handle);
/**
 * @brief Copy an object value into an in-range element without transferring ownership.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value Source object handle; its value is copied without transferring ownership.
 * @return No value.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_array_set_object(jsonc_array_t handle, size_t index, jsonc_object_t value);
/**
 * @brief Return a borrowed nested array view from an in-range array element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API jsonc_array_t JSONC_CALL jsonc_array_get_array(jsonc_array_t handle, size_t index);
/**
 * @brief Append a new empty array and return its borrowed view.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @return Borrowed view into the owning value; do not free it independently.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API jsonc_array_t JSONC_CALL jsonc_array_add_new_array(jsonc_array_t handle);
/**
 * @brief Copy an array value into an in-range element without transferring ownership.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param value Source array handle; its value is copied without transferring ownership.
 * @return No value.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_array_set_array(jsonc_array_t handle, size_t index, jsonc_array_t value);
/**
 * @brief Return the number of elements in the array.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @return Number of entries or elements in the container.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_size(jsonc_array_t handle);
/**
 * @brief Create an owned array iterator at the first element.
 * @param handle Valid array handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return Owned iterator handle, or NULL on allocation failure.
 * @note Release with jsonc_array_iterator_free(); returned value views borrow the array.
 */
JSONC_API jsonc_array_iterator_t JSONC_CALL jsonc_array_iterator_begin(jsonc_array_t handle);
/**
 * @brief Create an owned array end iterator.
 * @param handle Valid array handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return Owned end iterator handle, or NULL on allocation failure.
 * @note Release with jsonc_array_iterator_free(); an end iterator is not valid for element access.
 */
JSONC_API jsonc_array_iterator_t JSONC_CALL jsonc_array_iterator_end(jsonc_array_t handle);
/**
 * @brief Return whether an array iterator points to a valid element.
 * @param iterator Owned or NULL array iterator handle.
 * @return true only when @p iterator is non-NULL and points before the array end.
 * @note NULL, end, and detached/invalid iterators are not valid; mutation can invalidate iterator validity.
 */
JSONC_API bool JSONC_CALL jsonc_array_iterator_valid(jsonc_array_iterator_t iterator);
/**
 * @brief Advance an array iterator once.
 * @param iterator Valid array iterator handle.
 * @return No value.
 * @note Advancing past end is rejected and leaves the iterator at end. NULL is accepted.
 */
JSONC_API void JSONC_CALL jsonc_array_iterator_next(jsonc_array_iterator_t iterator);
/**
 * @brief Return a borrowed variant view of the current array element.
 * @param iterator Valid array iterator handle.
 * @return Borrowed variant view, or NULL at end or for a NULL iterator.
 * @note The view is borrowed and may be invalidated by array mutation or destruction; do not free it independently.
 */
JSONC_API jsonc_variant_t JSONC_CALL jsonc_array_iterator_value(jsonc_array_iterator_t iterator);
/**
 * @brief Release an owned array iterator.
 * @param iterator Owned iterator handle, or NULL.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_iterator_free(jsonc_array_iterator_t iterator);
/**
 * @brief Remove all elements from the array.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_clear(jsonc_array_t handle);
/**
 * @brief Erase an in-range element and return true if it was removed.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return true if the element was removed; false if @p index was out of range.
 */
JSONC_API bool JSONC_CALL jsonc_array_remove(jsonc_array_t handle, size_t index);

/**
 * @brief Serialize an array into a buffer; returns required bytes excluding NUL and honors dump options.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param indent Spaces per nesting level; negative selects compact output without formatting line breaks.
 * @param ensure_ascii Whether non-ASCII characters in strings and keys are escaped; comments are unchanged.
 * @param ignore_comments Whether comments are omitted; retained comments may contain line breaks even in compact output.
 * @param multi_line_comments_format Whether the serializer uses its multi-line comment formatting.
 * @param sanitize_block_comments Remove block comment terminators when true; otherwise report a serialization error.
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on serialization failure.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_array_dump(
    jsonc_array_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format,
    bool          sanitize_block_comments
);

/**
 * @brief Copy comments before an indexed element; returns required bytes excluding NUL.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_comments_before(jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Copy comments after an indexed element; returns required bytes excluding NUL.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @return Required output text size in bytes, excluding the terminating NUL, or SIZE_MAX on exception.
 * @note On success, with non-NULL @p data and nonzero @p length, at most @p length - 1 bytes are copied and a terminating NUL is written. NULL or
 * zero capacity performs no write; zero return can mean empty text.
 */
JSONC_API size_t JSONC_CALL jsonc_array_get_comments_after(jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Replace comments before an indexed element; NULL clears the element comments.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL clears comments and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_array_set_comments_before(jsonc_array_t handle, size_t index, const char* comments);
/**
 * @brief Replace comments after an indexed element; NULL clears the element comments.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element; must be less than jsonc_array_get_size(@p handle).
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return No value.
 * @note NULL clears comments and does not change the last-error state.
 */
JSONC_API void JSONC_CALL jsonc_array_set_comments_after(jsonc_array_t handle, size_t index, const char* comments);
/**
 * @brief Compare array values for equality.
 * @param lhs Valid array operand handle; it must remain alive during the call.
 * @param rhs Valid array operand handle; it must remain alive during the call.
 * @return true if the arrays are equal; otherwise false.
 */
JSONC_API bool JSONC_CALL jsonc_array_equals(jsonc_array_t lhs, jsonc_array_t rhs);

/**
 * @brief Create an empty owned object; release it with jsonc_free_object(). NULL indicates allocation failure.
 * @return Owned handle on success, or NULL on failure; release it with jsonc_free_object().
 * @note Allocation failure returns NULL and sets the thread-local diagnostic.
 */
JSONC_API jsonc_object_t JSONC_CALL jsonc_create_object(void);
/**
 * @brief Create an empty owned array; release it with jsonc_free_array(). NULL indicates allocation failure.
 * @return Owned handle on success, or NULL on failure; release it with jsonc_free_array().
 * @note Allocation failure returns NULL and sets the thread-local diagnostic.
 */
JSONC_API jsonc_array_t JSONC_CALL jsonc_create_array(void);

/**
 * @brief Destroy an owned object handle; NULL is accepted, but borrowed views must not be passed.
 * @param handle Owned object handle returned by jsonc_create_object(); NULL is accepted. Borrowed views and handles already freed must not be passed.
 * @return No value.
 * @note NULL is accepted; borrowed views and already-freed handles must not be passed.
 */
JSONC_API void JSONC_CALL jsonc_free_object(jsonc_object_t handle);
/**
 * @brief Destroy an owned array handle; NULL is accepted, but borrowed views must not be passed.
 * @param handle Owned array handle returned by jsonc_create_array(); NULL is accepted. Borrowed views and handles already freed must not be passed.
 * @return No value.
 * @note NULL is accepted; borrowed views and already-freed handles must not be passed.
 */
JSONC_API void JSONC_CALL jsonc_free_array(jsonc_array_t handle);
/**
 * @brief Destroy an owned variant handle; NULL is accepted, but borrowed views must not be passed.
 * @param handle Owned variant handle returned by a parse function; NULL is accepted. Borrowed views and handles already freed must not be
 * passed.
 * @return No value.
 * @note NULL is accepted; borrowed views and already-freed handles must not be passed.
 */
JSONC_API void JSONC_CALL jsonc_free_type_variant(jsonc_variant_t handle);

#ifdef __cplusplus
}
#endif

#endif /* SCULK_CJSONC_JSONC_H */