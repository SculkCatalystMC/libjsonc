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

#ifdef _WIN32
#ifdef JSONC_BUILDING_LIBRARY
#define JSONC_API __declspec(dllexport)
#elif defined(JSONC_DLL)
#define JSONC_API __declspec(dllimport)
#else
#define JSONC_API
#endif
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

typedef struct jsonc_value_handle*          jsonc_value_t;
typedef struct jsonc_object_handle*         jsonc_object_t;
typedef struct jsonc_array_handle*          jsonc_array_t;
typedef struct jsonc_object_iterator_state* jsonc_object_iterator_t;
typedef struct jsonc_array_iterator_state*  jsonc_array_iterator_t;

typedef void*(JSONC_CALL* jsonc_allocate_fn)(size_t size);
typedef void(JSONC_CALL* jsonc_deallocate_fn)(void* pointer);

/**
 * @brief Numeric value-type identifiers returned by jsonc_get_value_type(),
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


#define JSONC_STATUS_OK 0

#define JSONC_ERROR_OUT_OF_MEMORY    1
#define JSONC_ERROR_UNKNOWN_ERROR    2
#define JSONC_ERROR_INVALID_ARGUMENT 3
#define JSONC_TYPE_ERROR             4
#define JSONC_KEY_ERROR              5
#define JSONC_OUT_OF_RANGE           6
#define JSONC_ERROR_BUFFER_TOO_SMALL 7
#define JSONC_ERROR_INVALID_STATE    8

#define JSONC_PARSE_ERROR_EXPECTED_VALUE            100
#define JSONC_PARSE_ERROR_INVALID_LITERAL           101
#define JSONC_PARSE_ERROR_INVALID_NUMBER            102
#define JSONC_PARSE_ERROR_TRAILING_INPUT            103
#define JSONC_PARSE_ERROR_TRAILING_COMMA            104
#define JSONC_PARSE_ERROR_EXPECTED_OBJECT_KEY       105
#define JSONC_PARSE_ERROR_EXPECTED_COLON            106
#define JSONC_PARSE_ERROR_EXPECTED_ARRAY_SEPARATOR  107
#define JSONC_PARSE_ERROR_EXPECTED_OBJECT_SEPARATOR 108
#define JSONC_PARSE_ERROR_UNTERMINATED_ARRAY        109
#define JSONC_PARSE_ERROR_UNTERMINATED_OBJECT       110
#define JSONC_PARSE_ERROR_UNTERMINATED_STRING       111
#define JSONC_PARSE_ERROR_INVALID_ESCAPE            112
#define JSONC_PARSE_ERROR_INVALID_UNICODE_ESCAPE    113
#define JSONC_PARSE_ERROR_INVALID_SURROGATE         114
#define JSONC_PARSE_ERROR_INVALID_COMMENT           115
#define JSONC_PARSE_ERROR_UNTERMINATED_COMMENT      116
#define JSONC_PARSE_ERROR_COMMENTS_NOT_ALLOWED      117
#define JSONC_PARSE_ERROR_UNEXPECTED_END_MARKER     118
#define JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED        119

#define JSONC_SERIALIZATION_ERROR_INVALID_UTF8              200
#define JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER    201
#define JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_CHARACTER 202
#define JSONC_SERIALIZATION_ERROR_NON_FINITE_NUMBER         203

/**
 * @brief C API ownership and error conventions.
 *
 * Windows C API functions use the __cdecl calling convention.
 * The bool, signed, unsigned and float conversion getters accept boolean and
 * numeric values, including big integers and high-precision floats; other
 * types return JSONC_TYPE_ERROR. Boolean conversion yields false for zero and
 * true for nonzero values. Boolean sources convert to numeric zero or one.
 * Floating-point values converted to integers are truncated toward zero after
 * range checking. Negative nonzero values cannot be converted to unsigned.
 * Non-finite values and values outside the supported destination range return
 * JSONC_OUT_OF_RANGE. Floating-point functions use double at the C boundary;
 * conversion can lose precision or underflow to zero. The *_any_float text
 * functions avoid this double conversion; values representable internally may
 * still be stored as native floating point rather than preserving their original text.
 *
 * Fallible functions return a status and write ordinary output parameters
 * only on success. Creation, parsing, and clone functions return owned
 * handles. Clone functions make deep copies, including nested values and their
 * comments; the result shares no data with its source and must be released
 * separately. Object and array views do not include comments attached to their
 * enclosing value. A failure leaves output unchanged and sets the thread-local
 * diagnostic; successful calls
 * preserve the previous diagnostic. Release each owned handle exactly once
 * with its matching free function. Handles obtained from
 * value/object/array accessors are borrowed views into their parent and must
 * not be freed independently. Borrowed handles become invalid when the parent
 * is destroyed or changed. Set-object and set-array functions copy values.
 * The handle types are distinct opaque pointers; callers must not interchange
 * them or dereference them. Their types do not distinguish owned and borrowed handles.
 * String pointers returned by getters are borrowed and remain valid only until
 * the owning value is changed or destroyed.
 *
 * Reading a missing object key never inserts it: status-returning getters
 * return JSONC_KEY_ERROR, while boolean and type queries return false or
 * JSONC_VALUE_TYPE_INVALID. Use jsonc_object_get_or_create() for explicit insertion.
 * Key-comment setters require an existing key. Value-comment setters create
 * a missing key with a null value, even when NULL is passed to clear comments.
 * Array getters report JSONC_OUT_OF_RANGE, or false/JSONC_VALUE_TYPE_INVALID
 * for boolean/type queries.
 * The value, object and array type queries and the numeric-category boolean
 * queries return JSONC_VALUE_TYPE_INVALID or false and set the last-error
 * diagnostic for a NULL handle or NULL object key. A missing object key or
 * out-of-range array index returns JSONC_VALUE_TYPE_INVALID or false without
 * changing the diagnostic.
 *
 * Text-copy functions write a payload byte count excluding the terminating NUL.
 * A NULL destination or zero capacity is a successful size query. If the
 * capacity is insufficient, the buffer is unchanged, the required size is
 * written and JSONC_ERROR_BUFFER_TOO_SMALL is returned. Otherwise the entire
 * payload and terminating NUL are written. Other failures write zero length.
 * Serialization validates emitted text; comments are not ASCII-escaped.
 *
 * Comment getters join stored comment strings with a single '\n' between
 * entries. Setters replace the list by splitting the NUL-terminated input on
 * '\n', retaining empty segments, including leading and trailing ones. NULL
 * clears the list; an empty string instead stores one empty entry. Both an
 * empty list and a single empty entry read back as an empty string. The joined
 * form cannot preserve arbitrary C++ list boundaries, for example when an
 * individual entry contains a newline. Setters cannot accept embedded NUL
 * bytes. Serialization omits empty lines at the edges of a comment list.
 *
 * Status-returning functions report JSONC_ERROR_INVALID_ARGUMENT for a
 * checked invalid argument (including a required NULL pointer). In addition,
 * functions that catch C++ exceptions report JSONC_ERROR_OUT_OF_MEMORY for
 * std::bad_alloc and JSONC_ERROR_UNKNOWN_ERROR for other exceptions. The
 * latter also reports comment-size overflow or an unrecognized internal
 * error category or code. The
 * following status functions do not catch exceptions and cannot return those
 * two codes: jsonc_set_max_parse_depth(), jsonc_object_get_size(),
 * jsonc_object_get_key_at_index(), jsonc_object_iterator_next(),
 * jsonc_object_iterator_key(), jsonc_array_get_size(),
 * jsonc_array_get_value(), jsonc_array_iterator_next(), and
 * jsonc_array_iterator_value(). Other status-returning functions catch
 * exceptions themselves or call a function that does. Each function's
 * @return lists success and its operation-specific statuses in addition to
 * these applicable common statuses.
 *
 * In addition to these common statuses, the four parse functions can return
 * JSONC_PARSE_ERROR_EXPECTED_VALUE, JSONC_PARSE_ERROR_INVALID_LITERAL,
 * JSONC_PARSE_ERROR_INVALID_NUMBER, JSONC_PARSE_ERROR_TRAILING_COMMA,
 * JSONC_PARSE_ERROR_EXPECTED_OBJECT_KEY, JSONC_PARSE_ERROR_EXPECTED_COLON,
 * JSONC_PARSE_ERROR_EXPECTED_ARRAY_SEPARATOR,
 * JSONC_PARSE_ERROR_EXPECTED_OBJECT_SEPARATOR,
 * JSONC_PARSE_ERROR_UNTERMINATED_ARRAY, JSONC_PARSE_ERROR_UNTERMINATED_OBJECT,
 * JSONC_PARSE_ERROR_UNTERMINATED_STRING, JSONC_PARSE_ERROR_INVALID_ESCAPE,
 * JSONC_PARSE_ERROR_INVALID_UNICODE_ESCAPE, JSONC_PARSE_ERROR_INVALID_SURROGATE,
 * JSONC_PARSE_ERROR_INVALID_COMMENT, JSONC_PARSE_ERROR_UNTERMINATED_COMMENT,
 * JSONC_PARSE_ERROR_UNEXPECTED_END_MARKER, and JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED.
 * The strict parse functions can also return JSONC_PARSE_ERROR_TRAILING_INPUT.
 * JSONC_PARSE_ERROR_COMMENTS_NOT_ALLOWED is not produced by these JSONC parsers.
 * Parse and serialization diagnostics exceeding the per-thread buffer are truncated with "...".
 * Last-error state is per-thread
 * and sticky: documented failures replace it, successful calls leave it
 * unchanged, and jsonc_clear_last_error() clears it. Its pointer remains valid
 * until an API call changes that thread's diagnostic.
 * An allocation failure returns JSONC_ERROR_OUT_OF_MEMORY and an unexpected
 * C++ exception returns JSONC_ERROR_UNKNOWN_ERROR.
 *
 * The dump functions retain one serialized result per thread when the
 * destination is NULL or too small. A subsequent matching call can reuse it;
 * a full write releases it. Changing the handle, dump function, or formatting
 * arguments replaces it. C API operations invalidate cached results in all
 * threads before modifying or destroying data, including partial modifications
 * on failure; unrelated
 * modifications can therefore force reserialization. An invalidated result is
 * released on the next dump, jsonc_clear_dump_cache(), or thread exit.
 * The cache does not make concurrent access to the same value safe; callers
 * must synchronize such access. Writes outside the C API cannot be tracked:
 * after such a write, each thread with a pending dump for the changed data
 * must call jsonc_clear_dump_cache() before reusing it, or it may receive
 * stale output.
 *
 * The compiled C API catches allocation and other C++ exceptions at operations
 * that may throw. Allocation failure sets "out of memory"; other exceptions
 * set "unknown error". Direct boolean and type queries return
 * false or JSONC_VALUE_TYPE_INVALID when they cannot produce a result.
 *
 * Mutating operations may have partially modified their input when an exception
 * occurs; no general rollback or continued usability is guaranteed. Explicit
 * aborts and termination inside noexcept functions cannot be caught.
 *
 * Unless explicitly stated otherwise, handles must be live. String inputs must be non-NULL NUL-terminated
 * strings; length-aware variants accept explicit byte ranges and document
 * whether NULL is valid for an empty range. Value/string setters explicitly
 * reject NULL, while comment setters use NULL to clear comments. Invalid handles
 * or wrong value types are reported when they can be checked; dangling pointers
 * remain caller errors.
 */

/* In C, (void) declares a function with no parameters, unlike (). */
/* NOLINTBEGIN(modernize-redundant-void-arg) */

/**
 * @brief Select the allocator used by this C API library instance.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT for a NULL callback,
 * or JSONC_ERROR_INVALID_STATE if the allocator has already been selected.
 * @note Call before the first C API allocation. Otherwise malloc/free are selected.
 * The first successful call or allocation permanently selects the allocator.
 * Failed calls do not select it. Callbacks must be thread-safe, must not throw
 * or call this library recursively, and must remain valid until all library
 * allocations, including per-thread dump caches, have been released.
 * allocate must return NULL on failure and provide malloc-compatible alignment;
 * deallocate must accept pointers returned by allocate.
 */
JSONC_API int JSONC_CALL jsonc_set_allocator(jsonc_allocate_fn allocate, jsonc_deallocate_fn deallocate);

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
 * @return JSONC_STATUS_OK, or JSONC_ERROR_INVALID_ARGUMENT for zero.
 * @note Concurrent calls are safe; each parse snapshots the limit at its start.
 * @note Excessive limits can exhaust the stack during parsing or later operations.
 */
JSONC_API int JSONC_CALL jsonc_set_max_parse_depth(size_t depth);

/**
 * @brief Release this thread's pending serialized result, if any.
 * @return No value. The last-error state is unchanged.
 */
JSONC_API void JSONC_CALL jsonc_clear_dump_cache(void);
/* NOLINTEND(modernize-redundant-void-arg) */

/**
 * @brief Parse a NUL-terminated JSONC document.
 * @param content NUL-terminated JSONC document to parse; NULL is rejected.
 * @param allow_trailing_comma Whether trailing commas are accepted while parsing.
 * @param out Receives the owned value handle on success; unchanged on failure.
 * @return JSONC_STATUS_OK or a non-strict parse error listed in the C API error conventions.
 * @note NULL content or output is rejected with JSONC_ERROR_INVALID_ARGUMENT.
 * @note The parser reads one value and does not require the entire input to be consumed.
 * @note jsonc_set_max_parse_depth controls the limit for nested arrays and objects (initially 128 unless configured at build time).
 */
JSONC_API int JSONC_CALL jsonc_parse_content(jsonc_value_t* out, const char* content, bool allow_trailing_comma);

/**
 * @brief Parse one JSONC value from a byte range.
 * @param content Input bytes to parse; may be non-NUL-terminated but must not be NULL. At least @p length bytes must be readable.
 * @param length Number of input bytes available at @p content.
 * @param allow_trailing_comma Whether trailing commas are accepted while parsing.
 * @param out Receives the owned value handle on success; unchanged on failure.
 * @return JSONC_STATUS_OK or a non-strict parse error listed in the C API error conventions.
 * @note The parser reads one value and does not require the entire range to be consumed.
 * @note NULL content is rejected, including when @p length is zero.
 * @note jsonc_set_max_parse_depth controls the limit for nested arrays and objects (initially 128 unless configured at build time).
 */
JSONC_API int JSONC_CALL jsonc_parse_content_n(jsonc_value_t* out, const char* content, size_t length, bool allow_trailing_comma);

/**
 * @brief Parse one JSONC value and reject any unconsumed input.
 * @param content NUL-terminated JSONC input; NULL is rejected.
 * @param allow_trailing_comma Whether trailing commas are accepted.
 * @param out Receives the owned value handle on success; unchanged on failure.
 * @return JSONC_STATUS_OK, a parse error listed in the C API error conventions, or JSONC_PARSE_ERROR_TRAILING_INPUT.
 * @note Trailing whitespace and comments accepted by the parser are allowed; other remaining bytes cause failure.
 * @note Uses the runtime limit set by jsonc_set_max_parse_depth.
 */
JSONC_API int JSONC_CALL jsonc_parse_content_strict(jsonc_value_t* out, const char* content, bool allow_trailing_comma);

/**
 * @brief Parse one JSONC value from a byte range and reject any unconsumed input.
 * @param content Input bytes; it must not be NULL, and at least @p length bytes must be readable.
 * @param length Number of input bytes available at @p content.
 * @param allow_trailing_comma Whether trailing commas are accepted.
 * @param out Receives the owned value handle on success; unchanged on failure.
 * @return JSONC_STATUS_OK, a parse error listed in the C API error conventions, or JSONC_PARSE_ERROR_TRAILING_INPUT.
 * @note Trailing whitespace and comments accepted by the parser are allowed; other remaining bytes cause failure.
 * @note Uses the runtime limit set by jsonc_set_max_parse_depth.
 */
JSONC_API int JSONC_CALL jsonc_parse_content_n_strict(jsonc_value_t* out, const char* content, size_t length, bool allow_trailing_comma);

/**
 * @brief Return the type identifier of a variant.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @return The corresponding JSONC_VALUE_TYPE_* identifier.
 */
JSONC_API int JSONC_CALL jsonc_get_value_type(jsonc_value_t handle);

/**
 * @brief Convert a value to bool; output is unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_value_to_bool(bool* out, jsonc_value_t handle);
/**
 * @brief Convert a value to int64_t; output is unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_value_to_signed(int64_t* out, jsonc_value_t handle);
/**
 * @brief Convert a value to uint64_t; output is unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_value_to_unsigned(uint64_t* out, jsonc_value_t handle);
/**
 * @brief Convert a value to double; output is unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_value_to_float(double* out, jsonc_value_t handle);

/**
 * @brief Read a borrowed NUL-terminated string from a value.
 * @param out Receives the string on success; unchanged on failure.
 * @param handle Value handle.
 * @return JSONC_STATUS_OK or JSONC_TYPE_ERROR.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API int JSONC_CALL jsonc_value_as_string(const char** out, jsonc_value_t handle);
/**
 * @brief Copy a string value's exact bytes, including embedded NUL bytes.
 * @param out_length Receives the number of payload bytes, excluding the terminating NUL.
 * @param handle String value.
 * @param data Buffer, or NULL to query the required size.
 * @param length Buffer capacity, including the terminating NUL; zero queries size.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note An undersized buffer is unchanged and out_length receives the required size.
 * Other failures write zero to out_length when it is non-NULL.
 */
JSONC_API int JSONC_CALL jsonc_value_get_string_copy(size_t* out_length, jsonc_value_t handle, char* data, size_t length);
/**
 * @brief Read a borrowed decimal representation of a big integer.
 * @param out Receives the string on success; unchanged on failure.
 * @param handle Value handle.
 * @return JSONC_STATUS_OK or JSONC_TYPE_ERROR.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API int JSONC_CALL jsonc_value_as_big_int(const char** out, jsonc_value_t handle);
/**
 * @brief Read a borrowed decimal representation of a high-precision float.
 * @param out Receives the string on success; unchanged on failure.
 * @param handle Value handle.
 * @return JSONC_STATUS_OK or JSONC_TYPE_ERROR.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API int JSONC_CALL jsonc_value_as_high_precision_float(const char** out, jsonc_value_t handle);

/**
 * @brief Read a borrowed object view.
 * @param out Receives the view on success; unchanged on failure.
 * @param handle Value handle.
 * @return JSONC_STATUS_OK or JSONC_TYPE_ERROR.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API int JSONC_CALL jsonc_value_as_object(jsonc_object_t* out, jsonc_value_t handle);
/**
 * @brief Read a borrowed array view.
 * @param out Receives the view on success; unchanged on failure.
 * @param handle Value handle.
 * @return JSONC_STATUS_OK or JSONC_TYPE_ERROR.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API int JSONC_CALL jsonc_value_as_array(jsonc_array_t* out, jsonc_value_t handle);

/**
 * @brief Replace a value with JSON null.
 * @param handle Live owned or borrowed value to replace.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Replacement clears value-level comments and invalidates borrowed views of the previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_null(jsonc_value_t handle);
/**
 * @brief Replace a value with a boolean.
 * @param handle Live owned or borrowed value to replace.
 * @param value Boolean to store.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Clears value-level comments and invalidates borrowed views of previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_bool(jsonc_value_t handle, bool value);
/**
 * @brief Replace a value with a signed integer.
 * @param handle Live owned or borrowed value to replace.
 * @param value Integer to store.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Clears value-level comments and invalidates borrowed views of previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_signed(jsonc_value_t handle, int64_t value);
/**
 * @brief Replace a value with an unsigned integer.
 * @param handle Live owned or borrowed value to replace.
 * @param value Integer to store.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Clears value-level comments and invalidates borrowed views of previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_unsigned(jsonc_value_t handle, uint64_t value);
/**
 * @brief Replace a value with a finite floating-point number.
 * @param handle Live owned or borrowed value to replace.
 * @param value Finite number to store; NaN and infinity are rejected.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Clears value-level comments and invalidates borrowed views of previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_float(jsonc_value_t handle, double value);
/**
 * @brief Replace a value with a complete JSON integer, including arbitrary precision.
 * @param handle Live owned or borrowed value to replace.
 * @param value NUL-terminated integer text; must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Invalid text leaves the value unchanged. Successful replacement clears value-level comments and invalidates borrowed views.
 */
JSONC_API int JSONC_CALL jsonc_value_set_any_int(jsonc_value_t handle, const char* value);
/**
 * @brief Replace a value with a complete JSON floating-point number, preserving precision when needed.
 * @param handle Live owned or borrowed value to replace.
 * @param value NUL-terminated floating-point text; must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Invalid text leaves the value unchanged. Successful replacement clears value-level comments and invalidates borrowed views.
 */
JSONC_API int JSONC_CALL jsonc_value_set_any_float(jsonc_value_t handle, const char* value);
/**
 * @brief Replace a value with a complete JSON integer or floating-point number.
 * @param handle Live owned or borrowed value to replace.
 * @param value NUL-terminated numeric text; must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Invalid text leaves the value unchanged. Successful replacement clears value-level comments and invalidates borrowed views.
 */
JSONC_API int JSONC_CALL jsonc_value_set_any_number(jsonc_value_t handle, const char* value);
/**
 * @brief Replace a value with a copy of a NUL-terminated string.
 * @param handle Live owned or borrowed value to replace.
 * @param value String to copy; must not be NULL and may refer to the current value.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Clears value-level comments and invalidates borrowed views of previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_string(jsonc_value_t handle, const char* value);
/**
 * @brief Replace a value with a copy of a byte-range string.
 * @param handle Live owned or borrowed value to replace.
 * @param value String bytes, which may contain NUL and may refer to the current value; NULL is allowed only for zero length.
 * @param length Number of bytes to copy.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Clears value-level comments and invalidates borrowed views of previous contents.
 */
JSONC_API int JSONC_CALL jsonc_value_set_string_n(jsonc_value_t handle, const char* value, size_t length);
/**
 * @brief Replace a value with a deep copy of an object.
 * @param handle Live owned or borrowed value to replace.
 * @param value Live owned or borrowed source, including a view of the destination; ownership is unchanged.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested comments are copied; destination value-level comments are cleared and previous borrowed views invalidated.
 */
JSONC_API int JSONC_CALL jsonc_value_set_object(jsonc_value_t handle, jsonc_object_t value);
/**
 * @brief Replace a value with a deep copy of an array.
 * @param handle Live owned or borrowed value to replace.
 * @param value Live owned or borrowed source, including a view of the destination; ownership is unchanged.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested comments are copied; destination value-level comments are cleared and previous borrowed views invalidated.
 */
JSONC_API int JSONC_CALL jsonc_value_set_array(jsonc_value_t handle, jsonc_array_t value);
/**
 * @brief Copy comments before a value.
 * @param out_length Receives bytes written or required, excluding NUL.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @return JSONC_STATUS_OK or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note NULL or zero capacity queries size; insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL jsonc_value_get_comments_before(size_t* out_length, jsonc_value_t handle, char* data, size_t length);
/**
 * @brief Copy comments after a value.
 * @param out_length Receives bytes written or required, excluding NUL.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @return JSONC_STATUS_OK or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note NULL or zero capacity queries size; insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL jsonc_value_get_comments_after(size_t* out_length, jsonc_value_t handle, char* data, size_t length);
/**
 * @brief Replace comments before a variant; NULL clears the comments.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK.
 * @note NULL has defined clear-comment semantics and does not change the last-error state.
 */
JSONC_API int JSONC_CALL jsonc_value_set_comments_before(jsonc_value_t handle, const char* comments);
/**
 * @brief Replace comments after a variant; NULL clears the comments.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK.
 * @note NULL has defined clear-comment semantics and does not change the last-error state.
 */
JSONC_API int JSONC_CALL jsonc_value_set_comments_after(jsonc_value_t handle, const char* comments);
/**
 * @brief Apply an RFC 7396 JSON Merge Patch to lhs.
 * @param lhs Valid destination variant; it may overlap rhs.
 * @param rhs Valid patch variant, copied before lhs is modified.
 * @return JSONC_STATUS_OK.
 * @note Object-patch null members delete keys; arrays and non-object patches replace values.
 * Existing object and key comments are retained except on deletion; patch object/key
 * comments are not merged. Replaced values carry patch comments.
 */
JSONC_API int JSONC_CALL jsonc_value_merge_patch(jsonc_value_t lhs, jsonc_value_t rhs);
/**
 * @brief Recursively overlay rhs onto lhs, preserving null as a value.
 * @param lhs Valid destination variant; it may overlap rhs.
 * @param rhs Valid source variant, copied before lhs is modified.
 * @param merge_list Append distinct array elements instead of replacing arrays.
 * @return JSONC_STATUS_OK.
 * @note Merged object/key comments remain from lhs; replaced values carry rhs comments.
 * Source object/key comments are not merged into existing objects.
 */
JSONC_API int JSONC_CALL jsonc_value_deep_merge(jsonc_value_t lhs, jsonc_value_t rhs, bool merge_list);
/**
 * @brief Merge the comments of rhs into lhs without transferring ownership.
 * @param lhs Valid variant operand handle; it must remain alive during the call.
 * @param rhs Valid variant operand handle; it must remain alive during the call.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_value_merge_comments(jsonc_value_t lhs, jsonc_value_t rhs);

/**
 * @brief Serialize a value into a caller buffer.
 * @param out_length Receives bytes written or required, excluding NUL; zero on other failure.
 * @param handle Valid variant handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param indent Spaces per nesting level; negative selects compact output without formatting line breaks.
 * @param ensure_ascii Whether non-ASCII characters in strings and keys are escaped; comments are unchanged.
 * @param ignore_comments Whether comments are omitted; retained comments may contain line breaks even in compact output.
 * @param multi_line_comments_format Whether the serializer uses its multi-line comment formatting.
 * @param sanitize_block_comments Remove block comment terminators when true; otherwise report a serialization error.
 * @return JSONC_STATUS_OK, JSONC_ERROR_BUFFER_TOO_SMALL,
 * JSONC_SERIALIZATION_ERROR_INVALID_UTF8, JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER,
 * JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_CHARACTER, or JSONC_SERIALIZATION_ERROR_NON_FINITE_NUMBER.
 * @note NULL or zero capacity queries size. Insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL jsonc_value_dump(
    size_t*       out_length,
    jsonc_value_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format,
    bool          sanitize_block_comments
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
 * @note This query does not insert a missing key.
 */
JSONC_API bool JSONC_CALL jsonc_object_value_is_any_int_type(jsonc_object_t handle, const char* key);
/**
 * @brief Test whether key holds a floating-point value, including high-precision floats.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if the selected value has the requested numeric category; otherwise false.
 * @note This query does not insert a missing key.
 */
JSONC_API bool JSONC_CALL jsonc_object_value_is_any_float_type(jsonc_object_t handle, const char* key);
/**
 * @brief Test whether key holds any integer or floating-point value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return true if the selected value has the requested numeric category; otherwise false.
 * @note This query does not insert a missing key.
 */
JSONC_API bool JSONC_CALL jsonc_object_value_is_any_number_type(jsonc_object_t handle, const char* key);
/**
 * @brief Return the JSONC_VALUE_TYPE_* identifier for key.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return The JSONC_VALUE_TYPE_* identifier for the value at @p key, or JSONC_VALUE_TYPE_INVALID if absent or on exception.
 * @note This query does not insert a missing key.
 */
JSONC_API int JSONC_CALL jsonc_object_get_type(jsonc_object_t handle, const char* key);
/**
 * @brief Get a borrowed value by an exact byte-range key without insertion.
 * @param out Receives the borrowed value on success; unchanged on failure.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR.
 * @note The returned handle is invalidated when the object changes or is destroyed.
 */
JSONC_API int JSONC_CALL jsonc_object_get_value_n(jsonc_value_t* out, jsonc_object_t handle, const char* key, size_t key_length);
/**
 * @brief Get a borrowed value by NUL-terminated key without insertion.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR.
 */
JSONC_API int JSONC_CALL jsonc_object_get_value(jsonc_value_t* out, jsonc_object_t handle, const char* key);
/**
 * Get a borrowed value, inserting null if absent. Output is unchanged on failure.
 * A NULL key is accepted only when key_length is zero.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 */
JSONC_API int JSONC_CALL jsonc_object_get_or_create_n(jsonc_value_t* out, jsonc_object_t handle, const char* key, size_t key_length);
/**
 * @brief Get a borrowed value by NUL-terminated key, inserting null if absent.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 */
JSONC_API int JSONC_CALL jsonc_object_get_or_create(jsonc_value_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Copy a value into an object member identified by an exact byte-range key.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @param value Valid source value handle; its value is copied.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_value_n(jsonc_object_t handle, const char* key, size_t key_length, jsonc_value_t value);
/**
 * @brief Copy a value into an object member identified by a NUL-terminated key.
 * @param handle Live object to modify.
 * @param key NUL-terminated member key; must not be NULL.
 * @param value Live owned or borrowed source value; copied without transferring ownership.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note The value and its comments are copied before mutation, including when the source belongs to the destination.
 */
JSONC_API int JSONC_CALL jsonc_object_set_value(jsonc_object_t handle, const char* key, jsonc_value_t value);
/**
 * @brief Convert the value at key to a boolean.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_object_get_bool(bool* out, jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with a boolean value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Boolean value to store.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_bool(jsonc_object_t handle, const char* key, bool value);
/**
 * @brief Create or replace key with JSON null.
 * @param handle Valid object handle.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_null(jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace an exact byte-range key with JSON null.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_null_n(jsonc_object_t handle, const char* key, size_t key_length);
/**
 * @brief Read key as a signed 64-bit integer; key must have a compatible value.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_object_get_signed(int64_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with a signed 64-bit integer.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Signed 64-bit integer value to store.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_signed(jsonc_object_t handle, const char* key, int64_t value);
/**
 * @brief Read key as an unsigned 64-bit integer; key must have a compatible value.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_object_get_unsigned(uint64_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with an unsigned 64-bit integer.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Unsigned 64-bit integer value to store.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_unsigned(jsonc_object_t handle, const char* key, uint64_t value);
/**
 * @brief Copy key's exact integer text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL jsonc_object_get_any_int(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Parse and set key from integer text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated integer text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 * @note Valid input creates or replaces the entry; invalid text leaves it unchanged.
 */
JSONC_API int JSONC_CALL jsonc_object_set_any_int(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Convert key's boolean or numeric value to double.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_object_get_float(double* out, jsonc_object_t handle, const char* key);
/**
 * @brief Create or replace key with a double floating-point value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value double floating-point value to store.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for a non-finite value.
 * @note Non-finite values are rejected, leave the object unchanged, and set the thread-local diagnostic.
 */
JSONC_API int JSONC_CALL jsonc_object_set_float(jsonc_object_t handle, const char* key, double value);
/**
 * @brief Copy key's exact floating-point text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL jsonc_object_get_any_float(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Parse and set key from floating-point text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated floating-point text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 * @note Valid input creates or replaces the entry; invalid text leaves it unchanged.
 */
JSONC_API int JSONC_CALL jsonc_object_set_any_float(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Copy key's exact numeric text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL jsonc_object_get_any_number(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Parse and set key from integer or floating-point text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated integer or floating-point text to parse; NULL or invalid text is rejected and reported through the return value and
 * diagnostic.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 * @note Valid input creates or replaces the entry; invalid text leaves it unchanged.
 */
JSONC_API int JSONC_CALL jsonc_object_set_any_number(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Return a borrowed string at key; key must exist and contain a string.
 * @param out Receives the borrowed pointer on success; unchanged on failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_TYPE_ERROR.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API int JSONC_CALL jsonc_object_get_string(const char** out, jsonc_object_t handle, const char* key);
/**
 * @brief Copy a string member's exact bytes, addressed by an exact byte-range key.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A NULL buffer or zero capacity queries the size. Insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL
jsonc_object_get_string_copy_n(size_t* out_length, jsonc_object_t handle, const char* key, size_t key_length, char* data, size_t length);
/**
 * @brief Copy a NUL-terminated string into key; NULL is rejected and leaves the entry unchanged.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value NUL-terminated string to copy; NULL is rejected and reported through the diagnostic.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_string(jsonc_object_t handle, const char* key, const char* value);
/**
 * @brief Store a string using exact byte ranges for both key and value.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param value String bytes; NULL is allowed only when @p value_length is zero.
 * @param value_length Number of value bytes, including embedded NUL bytes.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_set_string_n(jsonc_object_t handle, const char* key, size_t key_length, const char* value, size_t value_length);
/**
 * @brief Return a borrowed nested object view at key; the stored value must be an object.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_TYPE_ERROR.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API int JSONC_CALL jsonc_object_get_object(jsonc_object_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Replace key with a new empty object and return its borrowed view.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The key is replaced by a newly created empty container.
 */
JSONC_API int JSONC_CALL jsonc_object_add_new_object(jsonc_object_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Copy an object into key without transferring ownership.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Source object handle; its value is copied without transferring ownership.
 * @return JSONC_STATUS_OK.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API int JSONC_CALL jsonc_object_set_object(jsonc_object_t handle, const char* key, jsonc_object_t value);
/**
 * @brief Return a borrowed nested array view at key; the stored value must be an array.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_TYPE_ERROR.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API int JSONC_CALL jsonc_object_get_array(jsonc_array_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Replace key with a new empty array and return its borrowed view.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The key is replaced by a newly created empty container.
 */
JSONC_API int JSONC_CALL jsonc_object_add_new_array(jsonc_array_t* out, jsonc_object_t handle, const char* key);
/**
 * @brief Copy an array into key without transferring ownership.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param value Source array handle; its value is copied without transferring ownership.
 * @return JSONC_STATUS_OK.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API int JSONC_CALL jsonc_object_set_array(jsonc_object_t handle, const char* key, jsonc_array_t value);
/**
 * @brief Return the number of key/value entries in the object.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param out Receives the number of entries on success; unchanged on failure.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT.
 */
JSONC_API int JSONC_CALL jsonc_object_get_size(size_t* out, jsonc_object_t handle);
/**
 * @brief Return a borrowed key at insertion-order index; valid until the object changes.
 * @param out Receives the borrowed key on success; unchanged on failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param index Zero-based insertion-order index of an existing object key.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API int JSONC_CALL jsonc_object_get_key_at_index(const char** out, jsonc_object_t handle, size_t index);
/**
 * @brief Copy the exact key bytes at insertion-order index.
 * @param out_length Receives the written or required byte count, excluding NUL.
 * @param handle Valid object handle.
 * @param index Zero-based insertion-order index of an existing key.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A short buffer is unchanged; other failures write zero to out_length when non-NULL.
 */
JSONC_API int JSONC_CALL jsonc_object_get_key_at_index_copy(size_t* out_length, jsonc_object_t handle, size_t index, char* data, size_t length);
/**
 * @brief Create an owned object iterator at the first entry.
 * @param out Receives the iterator on success; unchanged on failure.
 * @param handle Valid object handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return JSONC_STATUS_OK.
 * @note Release with jsonc_object_iterator_free(); returned iterator/key/value views borrow the object.
 */
JSONC_API int JSONC_CALL jsonc_object_iterator_begin(jsonc_object_iterator_t* out, jsonc_object_t handle);
/**
 * @brief Create an owned object end iterator.
 * @param out Receives the iterator on success; unchanged on failure.
 * @param handle Valid object handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return JSONC_STATUS_OK.
 * @note Release with jsonc_object_iterator_free(); an end iterator is not valid for key/value access.
 */
JSONC_API int JSONC_CALL jsonc_object_iterator_end(jsonc_object_iterator_t* out, jsonc_object_t handle);
/**
 * @brief Return whether an object iterator points to a valid entry.
 * @param iterator Owned or NULL object iterator handle.
 * @return true only when @p iterator is non-NULL and points before the object end.
 * @note NULL and end iterators return false. This function cannot detect a
 * dangling iterator or destroyed or modified object; do not use it to test
 * whether a dangling or invalidated iterator is safe.
 */
JSONC_API bool JSONC_CALL jsonc_object_iterator_valid(jsonc_object_iterator_t iterator);
/**
 * @brief Advance an object iterator once.
 * @param iterator Valid object iterator handle.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE at end, or JSONC_ERROR_INVALID_ARGUMENT.
 */
JSONC_API int JSONC_CALL jsonc_object_iterator_next(jsonc_object_iterator_t iterator);
/**
 * @brief Return the borrowed key of the current object entry.
 * @param out Receives the borrowed key on success; unchanged on failure.
 * @param iterator Valid object iterator handle.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE at end, or JSONC_ERROR_INVALID_ARGUMENT.
 * @note The pointer is borrowed and may be invalidated by object mutation or destruction.
 */
JSONC_API int JSONC_CALL jsonc_object_iterator_key(const char** out, jsonc_object_iterator_t iterator);
/**
 * @brief Copy the exact key bytes at the current object iterator position.
 * @param out_length Receives the written or required byte count, excluding NUL.
 * @param iterator Valid object iterator positioned at an entry.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A short buffer is unchanged; other failures write zero to out_length when non-NULL.
 */
JSONC_API int JSONC_CALL jsonc_object_iterator_key_copy(size_t* out_length, jsonc_object_iterator_t iterator, char* data, size_t length);
/**
 * @brief Return a borrowed value view of the current object entry.
 * @param out Receives the view on success; unchanged on failure.
 * @param iterator Valid object iterator handle.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE at end, JSONC_KEY_ERROR if lookup fails, or JSONC_ERROR_INVALID_ARGUMENT.
 * @note The view is borrowed and may be invalidated by object mutation or destruction; do not free it independently.
 */
JSONC_API int JSONC_CALL jsonc_object_iterator_value(jsonc_value_t* out, jsonc_object_iterator_t iterator);
/**
 * @brief Release an owned object iterator.
 * @param iterator Owned iterator handle, or NULL.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_object_iterator_free(jsonc_object_iterator_t iterator);
/**
 * @brief Remove all key/value entries from the object.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_clear(jsonc_object_t handle);
/**
 * @brief Erase a key.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if absent.
 */
JSONC_API int JSONC_CALL jsonc_object_remove(jsonc_object_t handle, const char* key);
/**
 * @brief Erase an exact byte-range key.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes, including any embedded NUL bytes.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if absent.
 */
JSONC_API int JSONC_CALL jsonc_object_remove_n(jsonc_object_t handle, const char* key, size_t key_length);

/**
 * @brief Serialize an object into a buffer.
 * @param out_length Receives bytes written or required, excluding NUL; zero on other failure.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param indent Spaces per nesting level; negative selects compact output without formatting line breaks.
 * @param ensure_ascii Whether non-ASCII characters in strings and keys are escaped; comments are unchanged.
 * @param ignore_comments Whether comments are omitted; retained comments may contain line breaks even in compact output.
 * @param multi_line_comments_format Whether the serializer uses its multi-line comment formatting.
 * @param sanitize_block_comments Remove block comment terminators when true; otherwise report a serialization error.
 * @return JSONC_STATUS_OK, JSONC_ERROR_BUFFER_TOO_SMALL,
 * JSONC_SERIALIZATION_ERROR_INVALID_UTF8, JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER,
 * JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_CHARACTER, or JSONC_SERIALIZATION_ERROR_NON_FINITE_NUMBER.
 * @note NULL or zero capacity queries size. Insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL jsonc_object_dump(
    size_t*        out_length,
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
 * @brief Copy comments before key text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_object_get_key_comments_before(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments before an exact byte-range object key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL
jsonc_object_get_key_comments_before_n(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Copy comments after key text.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_object_get_key_comments_after(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments after an exact byte-range object key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL
jsonc_object_get_key_comments_after_n(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Copy comments before key's value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL
jsonc_object_get_value_comments_before(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments before the value at an exact byte-range key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL
jsonc_object_get_value_comments_before_n(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Copy comments after key's value.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL jsonc_object_get_value_comments_after(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key);
/**
 * @brief Copy comments after the value at an exact byte-range key.
 * @param handle Valid object handle.
 * @param data Destination buffer, or NULL to query required size.
 * @param length Capacity of @p data in bytes.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_KEY_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A missing key returns JSONC_KEY_ERROR without insertion.
 */
JSONC_API int JSONC_CALL
jsonc_object_get_value_comments_after_n(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length);
/**
 * @brief Replace comments preceding the key; NULL clears the key comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR.
 * @note NULL clears comments and does not change the last-error state on success.
 */
JSONC_API int JSONC_CALL jsonc_object_set_key_comments_before(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments before an exact byte-range object key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR.
 */
JSONC_API int JSONC_CALL jsonc_object_set_key_comments_before_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Replace comments following the key; NULL clears the key comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR.
 * @note NULL clears comments and does not change the last-error state on success.
 */
JSONC_API int JSONC_CALL jsonc_object_set_key_comments_after(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments after an exact byte-range object key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR.
 */
JSONC_API int JSONC_CALL jsonc_object_set_key_comments_after_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Replace comments preceding the value at key; NULL clears the value comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 * @note A missing key is created with a null value, including when comments is NULL.
 * @note NULL clears comments and does not change the last-error state on success.
 */
JSONC_API int JSONC_CALL jsonc_object_set_value_comments_before(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments before the value at an exact byte-range key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 * @note A missing key is created with a null value, including when comments is NULL.
 */
JSONC_API int JSONC_CALL jsonc_object_set_value_comments_before_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Replace comments following the value at key; NULL clears the value comments.
 * @param handle Valid object handle to read or modify; it must remain alive during the call.
 * @param key NUL-terminated object key; it must not be NULL.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 * @note A missing key is created with a null value, including when comments is NULL.
 * @note NULL clears comments and does not change the last-error state on success.
 */
JSONC_API int JSONC_CALL jsonc_object_set_value_comments_after(jsonc_object_t handle, const char* key, const char* comments);
/**
 * @brief Set comments after the value at an exact byte-range key; NULL clears them.
 * @param handle Valid object handle.
 * @param key Key bytes; NULL is allowed only when @p key_length is zero.
 * @param key_length Number of key bytes.
 * @param comments NUL-terminated comment text, or NULL to clear.
 * @return JSONC_STATUS_OK or JSONC_KEY_ERROR if lookup fails.
 * @note A missing key is created with a null value, including when comments is NULL.
 */
JSONC_API int JSONC_CALL jsonc_object_set_value_comments_after_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments);
/**
 * @brief Compare object values for equality.
 * @param out Receives the equality result on success; unchanged on failure.
 * @param lhs Valid object operand handle; it must remain alive during the call.
 * @param rhs Valid object operand handle; it must remain alive during the call.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_object_equals(bool* out, jsonc_object_t lhs, jsonc_object_t rhs);

/**
 * @brief Return the JSONC_VALUE_TYPE_* identifier for the indexed element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based array index.
 * @return The JSONC_VALUE_TYPE_* identifier for the element, or JSONC_VALUE_TYPE_INVALID if out of range.
 */
JSONC_API int JSONC_CALL jsonc_array_get_type(jsonc_array_t handle, size_t index);
/**
 * @brief Test whether the indexed element is an integer, including arbitrary precision.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based array index.
 * @return true if the selected value has the requested numeric category; false if out of range or a different type.
 */
JSONC_API bool JSONC_CALL jsonc_array_value_is_any_int_type(jsonc_array_t handle, size_t index);
/**
 * @brief Test whether the indexed element is a floating-point number.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based array index.
 * @return true if the selected value has the requested numeric category; false if out of range or a different type.
 */
JSONC_API bool JSONC_CALL jsonc_array_value_is_any_float_type(jsonc_array_t handle, size_t index);
/**
 * @brief Test whether the indexed element is any supported numeric type.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based array index.
 * @return true if the selected value has the requested numeric category; false if out of range or a different type.
 */
JSONC_API bool JSONC_CALL jsonc_array_value_is_any_number_type(jsonc_array_t handle, size_t index);
/**
 * @brief Get a borrowed value view of an in-range array element.
 * @param out Receives the borrowed value on success; unchanged on failure.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing element.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 * @note The returned handle is invalidated when the array changes or is destroyed.
 */
JSONC_API int JSONC_CALL jsonc_array_get_value(jsonc_value_t* out, jsonc_array_t handle, size_t index);
/**
 * @brief Copy a value, including its comments, into an existing array element.
 * @param handle Live array to modify.
 * @param index Index of an existing element.
 * @param value Live owned or borrowed source, including from the destination array; ownership is unchanged.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, JSONC_ERROR_INVALID_ARGUMENT,
 * JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note The source is copied before mutation; borrowed array views may be invalidated.
 */
JSONC_API int JSONC_CALL jsonc_array_set_value(jsonc_array_t handle, size_t index, jsonc_value_t value);
/**
 * @brief Append a deep copy of a value, including its comments.
 * @param handle Live array to modify.
 * @param value Live owned or borrowed source, including from the destination array; ownership is unchanged.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note The source is copied before mutation; borrowed array views may be invalidated.
 */
JSONC_API int JSONC_CALL jsonc_array_add_value(jsonc_array_t handle, jsonc_value_t value);
/**
 * @brief Convert an in-range element to a boolean.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_get_bool(bool* out, jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with a boolean.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value Boolean value to store.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_set_bool(jsonc_array_t handle, size_t index, bool value);
/**
 * @brief Replace an in-range array element with JSON null.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing element.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_set_null(jsonc_array_t handle, size_t index);
/**
 * @brief Append a boolean element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value Boolean value to store.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_add_bool(jsonc_array_t handle, bool value);
/**
 * @brief Append a JSON null element.
 * @param handle Valid array handle.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_add_null(jsonc_array_t handle);
/**
 * @brief Read an in-range signed 64-bit integer element.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_get_signed(int64_t* out, jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with a signed 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value Signed 64-bit integer value to store.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_set_signed(jsonc_array_t handle, size_t index, int64_t value);
/**
 * @brief Append a signed 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value Signed 64-bit integer value to store.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_add_signed(jsonc_array_t handle, int64_t value);
/**
 * @brief Read an in-range unsigned 64-bit integer element.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_get_unsigned(uint64_t* out, jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with an unsigned 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value Unsigned 64-bit integer value to store.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_set_unsigned(jsonc_array_t handle, size_t index, uint64_t value);
/**
 * @brief Append an unsigned 64-bit integer.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value Unsigned 64-bit integer value to store.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_add_unsigned(jsonc_array_t handle, uint64_t value);
/**
 * @brief Copy the indexed element's exact integer text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_array_get_any_int(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Parse and replace an in-range element from integer text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value NUL-terminated integer text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 */
JSONC_API int JSONC_CALL jsonc_array_set_any_int(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Parse and append an integer from text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated integer text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 */
JSONC_API int JSONC_CALL jsonc_array_add_any_int(jsonc_array_t handle, const char* value);
/**
 * @brief Read an in-range floating-point element as double.
 * @param out Receives the result on success; unchanged on failure.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_get_float(double* out, jsonc_array_t handle, size_t index);
/**
 * @brief Replace an in-range element with a double floating-point value.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value double floating-point value to store.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_INVALID_ARGUMENT for a non-finite value.
 * @note Non-finite values are rejected, leave the array unchanged, and set the thread-local diagnostic.
 */
JSONC_API int JSONC_CALL jsonc_array_set_float(jsonc_array_t handle, size_t index, double value);
/**
 * @brief Append a double floating-point value.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value double floating-point value to store.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for a non-finite value.
 * @note Non-finite values are rejected and set the thread-local diagnostic; the array is unchanged.
 */
JSONC_API int JSONC_CALL jsonc_array_add_float(jsonc_array_t handle, double value);
/**
 * @brief Copy the indexed element's exact floating-point text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_array_get_any_float(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Parse and replace an in-range element from floating-point text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value NUL-terminated floating-point text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 */
JSONC_API int JSONC_CALL jsonc_array_set_any_float(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Parse and append a floating-point number from text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated floating-point text to parse; NULL or invalid text is rejected and reported through the return value and diagnostic.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 */
JSONC_API int JSONC_CALL jsonc_array_add_any_float(jsonc_array_t handle, const char* value);
/**
 * @brief Copy the indexed element's exact numeric text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_array_get_any_number(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Parse and replace an in-range element from integer or floating-point text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value NUL-terminated integer or floating-point text to parse; NULL or invalid text is rejected and reported through the return value and
 * diagnostic.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 */
JSONC_API int JSONC_CALL jsonc_array_set_any_number(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Parse and append an integer or floating-point number from text.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated integer or floating-point text to parse; NULL or invalid text is rejected and reported through the return value and
 * diagnostic.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT for invalid text.
 */
JSONC_API int JSONC_CALL jsonc_array_add_any_number(jsonc_array_t handle, const char* value);
/**
 * @brief Return a borrowed string at an in-range element; the element must be a string.
 * @param out Receives the borrowed pointer on success; unchanged on failure.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @return JSONC_STATUS_OK, JSONC_TYPE_ERROR, or JSONC_OUT_OF_RANGE.
 * @note The pointer is borrowed and may be invalidated by mutation or destruction of its owner.
 */
JSONC_API int JSONC_CALL jsonc_array_get_string(const char** out, jsonc_array_t handle, size_t index);
/**
 * @brief Copy an array string's exact bytes, including embedded NUL bytes.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing string element.
 * @param data Destination buffer, or NULL to query the required size.
 * @param length Capacity of @p data in bytes.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, JSONC_TYPE_ERROR, or JSONC_ERROR_BUFFER_TOO_SMALL.
 * @note A NULL buffer or zero capacity queries the size. Insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL jsonc_array_get_string_copy(size_t* out_length, jsonc_array_t handle, size_t index, char* data, size_t length);
/**
 * @brief Copy a NUL-terminated string into an in-range element; NULL leaves it unchanged and sets an error.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value NUL-terminated string to copy; NULL is rejected and reported through the diagnostic.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_set_string(jsonc_array_t handle, size_t index, const char* value);
/**
 * @brief Replace an array string with an exact byte range.
 * @param handle Valid array handle.
 * @param index Zero-based index of an existing element.
 * @param value String bytes; NULL is allowed only when @p value_length is zero.
 * @param value_length Number of value bytes, including embedded NUL bytes.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_set_string_n(jsonc_array_t handle, size_t index, const char* value, size_t value_length);
/**
 * @brief Append a copy of a NUL-terminated string; NULL is rejected and appends nothing.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param value NUL-terminated string to copy; NULL is rejected and reported through the diagnostic.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_add_string(jsonc_array_t handle, const char* value);
/**
 * @brief Append a string from an exact byte range.
 * @param handle Valid array handle.
 * @param value String bytes; NULL is allowed only when @p value_length is zero.
 * @param value_length Number of value bytes, including embedded NUL bytes.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_add_string_n(jsonc_array_t handle, const char* value, size_t value_length);
/**
 * @brief Return a borrowed nested object view from an in-range object element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_TYPE_ERROR.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API int JSONC_CALL jsonc_array_get_object(jsonc_object_t* out, jsonc_array_t handle, size_t index);
/**
 * @brief Append a new empty object and return its borrowed view.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API int JSONC_CALL jsonc_array_add_new_object(jsonc_object_t* out, jsonc_array_t handle);
/**
 * @brief Copy an object value into an in-range element without transferring ownership.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value Source object handle; its value is copied without transferring ownership.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API int JSONC_CALL jsonc_array_set_object(jsonc_array_t handle, size_t index, jsonc_object_t value);
/**
 * @brief Return a borrowed nested array view from an in-range array element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_TYPE_ERROR.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 * @note The selected value must have the corresponding container type.
 */
JSONC_API int JSONC_CALL jsonc_array_get_array(jsonc_array_t* out, jsonc_array_t handle, size_t index);
/**
 * @brief Append a new empty array and return its borrowed view.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param out Receives the borrowed view on success; unchanged on failure.
 * @return JSONC_STATUS_OK.
 * @note The returned handle is borrowed and may be invalidated when the owning value changes or is destroyed; do not pass it to a free function.
 */
JSONC_API int JSONC_CALL jsonc_array_add_new_array(jsonc_array_t* out, jsonc_array_t handle);
/**
 * @brief Copy an array value into an in-range element without transferring ownership.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param value Source array handle; its value is copied without transferring ownership.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 * @note The source handle may be owned or borrowed; its ownership is unchanged.
 */
JSONC_API int JSONC_CALL jsonc_array_set_array(jsonc_array_t handle, size_t index, jsonc_array_t value);
/**
 * @brief Return the number of elements in the array.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param out Receives the number of elements on success; unchanged on failure.
 * @return JSONC_STATUS_OK or JSONC_ERROR_INVALID_ARGUMENT.
 */
JSONC_API int JSONC_CALL jsonc_array_get_size(size_t* out, jsonc_array_t handle);
/**
 * @brief Create an owned array iterator at the first element.
 * @param out Receives the iterator on success; unchanged on failure.
 * @param handle Valid array handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return JSONC_STATUS_OK.
 * @note Release with jsonc_array_iterator_free(); returned value views borrow the array.
 */
JSONC_API int JSONC_CALL jsonc_array_iterator_begin(jsonc_array_iterator_t* out, jsonc_array_t handle);
/**
 * @brief Create an owned array end iterator.
 * @param out Receives the iterator on success; unchanged on failure.
 * @param handle Valid array handle to iterate; it must remain alive and unchanged while the iterator is used.
 * @return JSONC_STATUS_OK.
 * @note Release with jsonc_array_iterator_free(); an end iterator is not valid for element access.
 */
JSONC_API int JSONC_CALL jsonc_array_iterator_end(jsonc_array_iterator_t* out, jsonc_array_t handle);
/**
 * @brief Return whether an array iterator points to a valid element.
 * @param iterator Owned or NULL array iterator handle.
 * @return true only when @p iterator is non-NULL and points before the array end.
 * @note NULL and end iterators return false. This function cannot detect a
 * dangling iterator or destroyed or modified array; do not use it to test
 * whether a dangling or invalidated iterator is safe.
 */
JSONC_API bool JSONC_CALL jsonc_array_iterator_valid(jsonc_array_iterator_t iterator);
/**
 * @brief Advance an array iterator once.
 * @param iterator Valid array iterator handle.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE at end, or JSONC_ERROR_INVALID_ARGUMENT.
 */
JSONC_API int JSONC_CALL jsonc_array_iterator_next(jsonc_array_iterator_t iterator);
/**
 * @brief Return a borrowed value view of the current array element.
 * @param out Receives the view on success; unchanged on failure.
 * @param iterator Valid array iterator handle.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE at end, or JSONC_ERROR_INVALID_ARGUMENT.
 * @note The view is borrowed and may be invalidated by array mutation or destruction; do not free it independently.
 */
JSONC_API int JSONC_CALL jsonc_array_iterator_value(jsonc_value_t* out, jsonc_array_iterator_t iterator);
/**
 * @brief Release an owned array iterator.
 * @param iterator Owned iterator handle, or NULL.
 * @return No value.
 */
JSONC_API void JSONC_CALL jsonc_array_iterator_free(jsonc_array_iterator_t iterator);
/**
 * @brief Remove all elements from the array.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_clear(jsonc_array_t handle);
/**
 * @brief Erase an in-range element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 */
JSONC_API int JSONC_CALL jsonc_array_remove(jsonc_array_t handle, size_t index);

/**
 * @brief Serialize an array into a buffer.
 * @param out_length Receives bytes written or required, excluding NUL; zero on other failure.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param indent Spaces per nesting level; negative selects compact output without formatting line breaks.
 * @param ensure_ascii Whether non-ASCII characters in strings and keys are escaped; comments are unchanged.
 * @param ignore_comments Whether comments are omitted; retained comments may contain line breaks even in compact output.
 * @param multi_line_comments_format Whether the serializer uses its multi-line comment formatting.
 * @param sanitize_block_comments Remove block comment terminators when true; otherwise report a serialization error.
 * @return JSONC_STATUS_OK, JSONC_ERROR_BUFFER_TOO_SMALL,
 * JSONC_SERIALIZATION_ERROR_INVALID_UTF8, JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER,
 * JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_CHARACTER, or JSONC_SERIALIZATION_ERROR_NON_FINITE_NUMBER.
 * @note NULL or zero capacity queries size. Insufficient capacity leaves the buffer unchanged.
 */
JSONC_API int JSONC_CALL jsonc_array_dump(
    size_t*       out_length,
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
 * @brief Copy comments before an indexed element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_array_get_comments_before(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Copy comments after an indexed element.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param data Destination buffer for copied text, or NULL to query its required size.
 * @param length Capacity of @p data in bytes, including the terminating NUL.
 * @param index Zero-based index of an existing array element.
 * @param out_length Receives the payload size, excluding the terminating NUL; zero on errors other than insufficient capacity.
 * @return JSONC_STATUS_OK, JSONC_OUT_OF_RANGE, or JSONC_ERROR_BUFFER_TOO_SMALL.
 */
JSONC_API int JSONC_CALL jsonc_array_get_comments_after(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index);
/**
 * @brief Replace comments before an indexed element; NULL clears the element comments.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 * @note NULL clears comments and does not change the last-error state on success.
 */
JSONC_API int JSONC_CALL jsonc_array_set_comments_before(jsonc_array_t handle, size_t index, const char* comments);
/**
 * @brief Replace comments after an indexed element; NULL clears the element comments.
 * @param handle Valid array handle to read or modify; it must remain alive during the call.
 * @param index Zero-based index of an existing array element.
 * @param comments NUL-terminated replacement comment text, or NULL to clear comments.
 * @return JSONC_STATUS_OK or JSONC_OUT_OF_RANGE.
 * @note NULL clears comments and does not change the last-error state on success.
 */
JSONC_API int JSONC_CALL jsonc_array_set_comments_after(jsonc_array_t handle, size_t index, const char* comments);
/**
 * @brief Compare array values for equality.
 * @param out Receives the equality result on success; unchanged on failure.
 * @param lhs Valid array operand handle; it must remain alive during the call.
 * @param rhs Valid array operand handle; it must remain alive during the call.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_array_equals(bool* out, jsonc_array_t lhs, jsonc_array_t rhs);

/**
 * @brief Deep-copy a value handle into a new independently owned value.
 * @param out Receives the owned copy on success; unchanged on failure.
 * @param handle Live owned or borrowed value handle to copy.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested values and comments are copied. The result shares no data with the source and must be released with
 * jsonc_free_value().
 */
JSONC_API int JSONC_CALL jsonc_value_clone(jsonc_value_t* out, jsonc_value_t handle);
/**
 * @brief Deep-copy an object handle into a new independently owned object.
 * @param out Receives the owned copy on success; unchanged on failure.
 * @param handle Live owned or borrowed object handle to copy.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested values and comments are copied. The result shares no data with the source and must be released with
 * jsonc_free_object().
 * @note A borrowed object view does not include comments attached to its enclosing value; clone that value to retain them.
 */
JSONC_API int JSONC_CALL jsonc_object_clone(jsonc_object_t* out, jsonc_object_t handle);
/**
 * @brief Deep-copy an array handle into a new independently owned array.
 * @param out Receives the owned copy on success; unchanged on failure.
 * @param handle Live owned or borrowed array handle to copy.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested values and comments are copied. The result shares no data with the source and must be released with
 * jsonc_free_array().
 * @note A borrowed array view does not include comments attached to its enclosing value; clone that value to retain them.
 */
JSONC_API int JSONC_CALL jsonc_array_clone(jsonc_array_t* out, jsonc_array_t handle);

/**
 * @brief Create an independently owned null value.
 * @param out Receives the owned handle on success; unchanged on failure.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Release the result with jsonc_free_value().
 */
JSONC_API int JSONC_CALL jsonc_create_value(jsonc_value_t* out);
/**
 * @brief Deep-copy an object into an independently owned value.
 * @param out Receives the owned handle on success; unchanged on failure.
 * @param handle Live owned or borrowed source object; ownership is unchanged.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested comments are copied, but comments attached to an enclosing value are not.
 * Release the result with jsonc_free_value().
 */
JSONC_API int JSONC_CALL jsonc_value_from_object(jsonc_value_t* out, jsonc_object_t handle);
/**
 * @brief Deep-copy an array into an independently owned value.
 * @param out Receives the owned handle on success; unchanged on failure.
 * @param handle Live owned or borrowed source array; ownership is unchanged.
 * @return JSONC_STATUS_OK, JSONC_ERROR_INVALID_ARGUMENT, JSONC_ERROR_OUT_OF_MEMORY, or JSONC_ERROR_UNKNOWN_ERROR.
 * @note Nested comments are copied, but comments attached to an enclosing value are not.
 * Release the result with jsonc_free_value().
 */
JSONC_API int JSONC_CALL jsonc_value_from_array(jsonc_value_t* out, jsonc_array_t handle);

/**
 * @brief Create an empty owned object; release it with jsonc_free_object().
 * @param out Receives the owned object on success; unchanged on failure.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_create_object(jsonc_object_t* out);
/**
 * @brief Create an empty owned array; release it with jsonc_free_array().
 * @param out Receives the owned array on success; unchanged on failure.
 * @return JSONC_STATUS_OK.
 */
JSONC_API int JSONC_CALL jsonc_create_array(jsonc_array_t* out);

/**
 * @brief Destroy an owned object handle; NULL is accepted, but borrowed views must not be passed.
 * @param handle Owned object handle returned by jsonc_create_object() or jsonc_object_clone(); NULL is accepted.
 * Borrowed views and handles already freed must not be passed.
 * @return No value.
 * @note NULL is accepted; borrowed views and already-freed handles must not be passed.
 */
JSONC_API void JSONC_CALL jsonc_free_object(jsonc_object_t handle);
/**
 * @brief Destroy an owned array handle; NULL is accepted, but borrowed views must not be passed.
 * @param handle Owned array handle returned by jsonc_create_array() or jsonc_array_clone(); NULL is accepted.
 * Borrowed views and handles already freed must not be passed.
 * @return No value.
 * @note NULL is accepted; borrowed views and already-freed handles must not be passed.
 */
JSONC_API void JSONC_CALL jsonc_free_array(jsonc_array_t handle);
/**
 * @brief Destroy an owned variant handle; NULL is accepted, but borrowed views must not be passed.
 * @param handle Owned variant handle returned by a parse, create, conversion, or clone function; NULL is accepted. Borrowed views and handles already
 * freed must not be passed.
 * @return No value.
 * @note NULL is accepted; borrowed views and already-freed handles must not be passed.
 */
JSONC_API void JSONC_CALL jsonc_free_value(jsonc_value_t handle);

#ifdef __cplusplus
}
#endif

#endif /* SCULK_CJSONC_JSONC_H */