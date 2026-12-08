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

#ifdef __cplusplus
extern "C" {
#endif

typedef void* jsonc_variant_t;
typedef void* jsonc_object_t;
typedef void* jsonc_array_t;

/**
 * @brief Numeric value-type identifiers returned by jsonc_get_variant_type(),
 * jsonc_object_get_type(), and jsonc_array_get_type().
 *
 * These integer values are stable API identifiers and are not C enum values so
 * callers may use them in switch statements without depending on enum size.
 */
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
 * Creation and parsing functions return owned handles; release each owned
 * handle exactly once with its matching free function. Handles obtained from
 * variant/object/array accessors are borrowed views into their parent and must
 * not be freed independently. Borrowed handles become invalid when the parent
 * is destroyed or changed. Set-object and set-array functions copy values.
 * String pointers returned by getters are borrowed and remain valid only until
 * the owning value is changed or destroyed.
 *
 * Text-copy functions return the required byte count excluding the terminating
 * NUL. If @p data is non-NULL and @p length is nonzero, they copy as much as
 * fits and always NUL-terminate; passing NULL/0 queries the required size.
 * Zero-length text can validly return zero; use each function's documented
 * return value to distinguish it from failure. Last-error state is per-thread
 * and sticky: documented failures replace it, successful calls leave it
 * unchanged, and jsonc_clear_last_error() clears it. Its pointer remains valid
 * until an API call changes that thread's diagnostic.
 *
 * Unless explicitly stated otherwise, handles, keys, and indices must be valid
 * for the requested operation. String inputs must be non-NULL NUL-terminated
 * strings; the string/comment setters explicitly reject NULL. Invalid handles
 * or wrong value types are caller errors and are not converted into recoverable
 * API errors.
 */
/** @brief Get the library version as a stable, static NUL-terminated string. */
JSONC_API const char* jsonc_get_library_version_string(void);

/** @brief Get the major component of the library semantic version. */
JSONC_API uint8_t jsonc_get_library_version_major(void);
/** @brief Get the minor component of the library semantic version. */
JSONC_API uint8_t jsonc_get_library_version_minor(void);
/** @brief Get the patch component of the library semantic version. */
JSONC_API uint8_t jsonc_get_library_version_patch(void);

/** @brief Return this thread's most recent diagnostic, or an empty string. */
JSONC_API const char* jsonc_get_last_error(void);
/** @brief Clear this thread's diagnostic without affecting other threads. */
JSONC_API void jsonc_clear_last_error(void);

/** @brief Parse a NUL-terminated JSONC document; returns an owned variant or NULL on failure.
* A NULL content pointer returns NULL and sets the thread-local diagnostic. */
JSONC_API jsonc_variant_t jsonc_parse_content(const char* content, bool allow_trailing_comma);

/** @brief Return the type identifier of a variant. */
JSONC_API int jsonc_get_variant_type(jsonc_variant_t handle);

/** @brief Read a boolean value from a boolean variant. */
JSONC_API bool        jsonc_variant_to_bool(jsonc_variant_t handle);
/** @brief Read a signed 64-bit value from a compatible integer variant. */
JSONC_API int64_t     jsonc_variant_to_signed(jsonc_variant_t handle);
/** @brief Read an unsigned 64-bit value from a compatible integer variant. */
JSONC_API uint64_t    jsonc_variant_to_unsigned(jsonc_variant_t handle);
/** @brief Read a long-double value from a floating-point variant. */
JSONC_API long double jsonc_variant_to_float(jsonc_variant_t handle);

/** @brief Return a borrowed NUL-terminated string stored in the variant. */
JSONC_API const char* jsonc_variant_as_string(jsonc_variant_t handle);
/** @brief Return the borrowed exact decimal representation of a big-integer variant. */
JSONC_API const char* jsonc_variant_as_big_int(jsonc_variant_t handle);
/** @brief Return the borrowed exact decimal representation of a high-precision-float variant. */
JSONC_API const char* jsonc_variant_as_high_precision_float(jsonc_variant_t handle);

/** @brief Return a borrowed object view of an object variant. */
JSONC_API jsonc_object_t jsonc_variant_as_object(jsonc_variant_t handle);
/** @brief Return a borrowed array view of an array variant. */
JSONC_API jsonc_array_t  jsonc_variant_as_array(jsonc_variant_t handle);
/** @brief Copy comments before a variant; returns the required byte count excluding NUL. */
JSONC_API size_t         jsonc_variant_get_comments_before(jsonc_variant_t handle, char* data, size_t length);
/** @brief Copy comments after a variant; returns the required byte count excluding NUL. */
JSONC_API size_t         jsonc_variant_get_comments_after(jsonc_variant_t handle, char* data, size_t length);
/** @brief Replace comments before a variant; NULL is rejected and recorded as an error. */
JSONC_API void           jsonc_variant_set_comments_before(jsonc_variant_t handle, const char* comments);
/** @brief Replace comments after a variant; NULL is rejected and recorded as an error. */
JSONC_API void           jsonc_variant_set_comments_after(jsonc_variant_t handle, const char* comments);
/** @brief Merge the comments of rhs into lhs. Both variants remain owned by the caller. */
JSONC_API void           jsonc_variant_merge_comments(jsonc_variant_t lhs, jsonc_variant_t rhs);

/** @brief Serialize a variant into a caller buffer; returns the required byte count excluding NUL. */
JSONC_API size_t jsonc_variant_dump(
    jsonc_variant_t handle,
    char*           data,
    size_t          length,
    int             indent,
    bool            ensure_ascii,
    bool            ignore_comments,
    bool            multi_line_comments_format
);

/** @brief Check whether an object contains key without inserting a value. */
JSONC_API bool           jsonc_object_contains(jsonc_object_t handle, const char* key);
/** @brief Test whether key holds an integer value, including arbitrary-precision integers. */
JSONC_API bool           jsonc_object_value_is_any_int_type(jsonc_object_t handle, const char* key);
/** @brief Test whether key holds a floating-point value, including high-precision floats. */
JSONC_API bool           jsonc_object_value_is_any_float_type(jsonc_object_t handle, const char* key);
/** @brief Test whether key holds any integer or floating-point value. */
JSONC_API bool           jsonc_object_value_is_any_number_type(jsonc_object_t handle, const char* key);
/** @brief Return the JSONC_VALUE_TYPE_* identifier for key. */
JSONC_API int            jsonc_object_get_type(jsonc_object_t handle, const char* key);
/** @brief Read key as a boolean; key must exist and contain a boolean. */
JSONC_API bool           jsonc_object_get_bool(jsonc_object_t handle, const char* key);
/** @brief Create or replace key with a boolean value. */
JSONC_API void           jsonc_object_set_bool(jsonc_object_t handle, const char* key, bool value);
/** @brief Read key as a signed 64-bit integer; key must have a compatible value. */
JSONC_API int64_t        jsonc_object_get_signed(jsonc_object_t handle, const char* key);
/** @brief Create or replace key with a signed 64-bit integer. */
JSONC_API void           jsonc_object_set_signed(jsonc_object_t handle, const char* key, int64_t value);
/** @brief Read key as an unsigned 64-bit integer; key must have a compatible value. */
JSONC_API uint64_t       jsonc_object_get_unsigned(jsonc_object_t handle, const char* key);
/** @brief Create or replace key with an unsigned 64-bit integer. */
JSONC_API void           jsonc_object_set_unsigned(jsonc_object_t handle, const char* key, uint64_t value);
/** @brief Copy key's exact integer text; returns the required byte count excluding NUL. */
JSONC_API size_t         jsonc_object_get_any_int(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Parse and set key from integer text; returns false and sets last error for invalid text. */
JSONC_API bool           jsonc_object_set_any_int(jsonc_object_t handle, const char* key, const char* value);
/** @brief Read key as long double; key must contain a compatible floating-point value. */
JSONC_API long double    jsonc_object_get_float(jsonc_object_t handle, const char* key);
/** @brief Create or replace key with a long-double floating-point value. */
JSONC_API void           jsonc_object_set_float(jsonc_object_t handle, const char* key, long double value);
/** @brief Copy key's exact floating-point text; returns required bytes excluding NUL. */
JSONC_API size_t         jsonc_object_get_any_float(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Parse and set key from floating-point text; reports invalid text through false/last error. */
JSONC_API bool           jsonc_object_set_any_float(jsonc_object_t handle, const char* key, const char* value);
/** @brief Copy key's exact numeric text; returns required bytes excluding NUL. */
JSONC_API size_t         jsonc_object_get_any_number(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Parse and set key from integer or floating-point text; reports invalid text through false/last error. */
JSONC_API bool           jsonc_object_set_any_number(jsonc_object_t handle, const char* key, const char* value);
/** @brief Return a borrowed string at key; key must exist and contain a string. */
JSONC_API const char*    jsonc_object_get_string(jsonc_object_t handle, const char* key);
/** @brief Copy a NUL-terminated string into key; NULL is rejected and leaves the entry unchanged. */
JSONC_API void           jsonc_object_set_string(jsonc_object_t handle, const char* key, const char* value);
/** @brief Return a borrowed nested object view at key; the stored value must be an object. */
JSONC_API jsonc_object_t jsonc_object_get_object(jsonc_object_t handle, const char* key);
/** @brief Replace key with a new empty object and return its borrowed view. */
JSONC_API jsonc_object_t jsonc_object_add_new_object(jsonc_object_t handle, const char* key);
/** @brief Copy an object into key; ownership of value remains with the caller. */
JSONC_API void           jsonc_object_set_object(jsonc_object_t handle, const char* key, jsonc_object_t value);
/** @brief Return a borrowed nested array view at key; the stored value must be an array. */
JSONC_API jsonc_array_t  jsonc_object_get_array(jsonc_object_t handle, const char* key);
/** @brief Replace key with a new empty array and return its borrowed view. */
JSONC_API jsonc_array_t  jsonc_object_add_new_array(jsonc_object_t handle, const char* key);
/** @brief Copy an array into key; ownership of value remains with the caller. */
JSONC_API void           jsonc_object_set_array(jsonc_object_t handle, const char* key, jsonc_array_t value);
/** @brief Return the number of key/value entries in the object. */
JSONC_API size_t         jsonc_object_get_size(jsonc_object_t handle);
/** @brief Return a borrowed key at insertion-order index; valid until the object changes. */
JSONC_API const char*    jsonc_object_get_key_at_index(jsonc_object_t handle, size_t index);
/** @brief Remove all key/value entries from the object. */
JSONC_API void           jsonc_object_clear(jsonc_object_t handle);
/** @brief Erase key and return true only if it was present. */
JSONC_API bool           jsonc_object_remove(jsonc_object_t handle, const char* key);

/** @brief Serialize an object into a buffer; returns required bytes excluding NUL and honors dump options. */
JSONC_API size_t jsonc_object_dump(
    jsonc_object_t handle,
    char*          data,
    size_t         length,
    int            indent,
    bool           ensure_ascii,
    bool           ignore_comments,
    bool           multi_line_comments_format
);

/** @brief Copy comments before key text; returns the required byte count excluding NUL. */
JSONC_API size_t jsonc_object_get_key_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Copy comments after key text; returns the required byte count excluding NUL. */
JSONC_API size_t jsonc_object_get_key_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Copy comments before key's value; returns the required byte count excluding NUL. */
JSONC_API size_t jsonc_object_get_value_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Copy comments after key's value; returns the required byte count excluding NUL. */
JSONC_API size_t jsonc_object_get_value_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key);
/** @brief Replace comments preceding the key; NULL is rejected and leaves comments unchanged. */
JSONC_API void   jsonc_object_set_key_comments_before(jsonc_object_t handle, const char* key, const char* comments);
/** @brief Replace comments following the key; NULL is rejected and leaves comments unchanged. */
JSONC_API void   jsonc_object_set_key_comments_after(jsonc_object_t handle, const char* key, const char* comments);
/** @brief Replace comments preceding the value at key; NULL is rejected and leaves comments unchanged. */
JSONC_API void   jsonc_object_set_value_comments_before(jsonc_object_t handle, const char* key, const char* comments);
/** @brief Replace comments following the value at key; NULL is rejected and leaves comments unchanged. */
JSONC_API void   jsonc_object_set_value_comments_after(jsonc_object_t handle, const char* key, const char* comments);
/** @brief Compare object values for equality. */
JSONC_API bool   jsonc_object_equals(jsonc_object_t lhs, jsonc_object_t rhs);

/** @brief Return the JSONC_VALUE_TYPE_* identifier for the indexed element. */
JSONC_API int            jsonc_array_get_type(jsonc_array_t handle, size_t index);
/** @brief Test whether the indexed element is an integer, including arbitrary precision. */
JSONC_API bool           jsonc_array_value_is_any_int_type(jsonc_array_t handle, size_t index);
/** @brief Test whether the indexed element is a floating-point number. */
JSONC_API bool           jsonc_array_value_is_any_float_type(jsonc_array_t handle, size_t index);
/** @brief Test whether the indexed element is any supported numeric type. */
JSONC_API bool           jsonc_array_value_is_any_number_type(jsonc_array_t handle, size_t index);
/** @brief Read an in-range boolean element. */
JSONC_API bool           jsonc_array_get_bool(jsonc_array_t handle, size_t index);
/** @brief Replace an in-range element with a boolean. */
JSONC_API void           jsonc_array_set_bool(jsonc_array_t handle, size_t index, bool value);
/** @brief Append a boolean element. */
JSONC_API void           jsonc_array_add_bool(jsonc_array_t handle, bool value);
/** @brief Read an in-range signed 64-bit integer element. */
JSONC_API int64_t        jsonc_array_get_signed(jsonc_array_t handle, size_t index);
/** @brief Replace an in-range element with a signed 64-bit integer. */
JSONC_API void           jsonc_array_set_signed(jsonc_array_t handle, size_t index, int64_t value);
/** @brief Append a signed 64-bit integer. */
JSONC_API void           jsonc_array_add_signed(jsonc_array_t handle, int64_t value);
/** @brief Read an in-range unsigned 64-bit integer element. */
JSONC_API uint64_t       jsonc_array_get_unsigned(jsonc_array_t handle, size_t index);
/** @brief Replace an in-range element with an unsigned 64-bit integer. */
JSONC_API void           jsonc_array_set_unsigned(jsonc_array_t handle, size_t index, uint64_t value);
/** @brief Append an unsigned 64-bit integer. */
JSONC_API void           jsonc_array_add_unsigned(jsonc_array_t handle, uint64_t value);
/** @brief Copy the indexed element's exact integer text; returns required bytes excluding NUL. */
JSONC_API size_t         jsonc_array_get_any_int(jsonc_array_t handle, char* data, size_t length, size_t index);
/** @brief Parse and replace an in-range element from integer text; false indicates invalid text. */
JSONC_API bool           jsonc_array_set_any_int(jsonc_array_t handle, size_t index, const char* value);
/** @brief Parse and append an integer from text; false indicates invalid text. */
JSONC_API bool           jsonc_array_add_any_int(jsonc_array_t handle, const char* value);
/** @brief Read an in-range floating-point element as long double. */
JSONC_API long double    jsonc_array_get_float(jsonc_array_t handle, size_t index);
/** @brief Replace an in-range element with a long-double floating-point value. */
JSONC_API void           jsonc_array_set_float(jsonc_array_t handle, size_t index, long double value);
/** @brief Append a long-double floating-point value. */
JSONC_API void           jsonc_array_add_float(jsonc_array_t handle, long double value);
/** @brief Copy the indexed element's exact floating-point text; returns required bytes excluding NUL. */
JSONC_API size_t         jsonc_array_get_any_float(jsonc_array_t handle, char* data, size_t length, size_t index);
/** @brief Parse and replace an in-range element from floating-point text; false indicates invalid text. */
JSONC_API bool           jsonc_array_set_any_float(jsonc_array_t handle, size_t index, const char* value);
/** @brief Parse and append a floating-point number from text; false indicates invalid text. */
JSONC_API bool           jsonc_array_add_any_float(jsonc_array_t handle, const char* value);
/** @brief Copy the indexed element's exact numeric text; returns required bytes excluding NUL. */
JSONC_API size_t         jsonc_array_get_any_number(jsonc_array_t handle, char* data, size_t length, size_t index);
/** @brief Parse and replace an in-range element from integer or floating-point text. */
JSONC_API bool           jsonc_array_set_any_number(jsonc_array_t handle, size_t index, const char* value);
/** @brief Parse and append an integer or floating-point number from text. */
JSONC_API bool           jsonc_array_add_any_number(jsonc_array_t handle, const char* value);
/** @brief Return a borrowed string at an in-range element; the element must be a string. */
JSONC_API const char*    jsonc_array_get_string(jsonc_array_t handle, size_t index);
/** @brief Copy a NUL-terminated string into an in-range element; NULL leaves it unchanged and sets an error. */
JSONC_API void           jsonc_array_set_string(jsonc_array_t handle, size_t index, const char* value);
/** @brief Append a copy of a NUL-terminated string; NULL is rejected and appends nothing. */
JSONC_API void           jsonc_array_add_string(jsonc_array_t handle, const char* value);
/** @brief Return a borrowed nested object view from an in-range object element. */
JSONC_API jsonc_object_t jsonc_array_get_object(jsonc_array_t handle, size_t index);
/** @brief Append a new empty object and return its borrowed view. */
JSONC_API jsonc_object_t jsonc_array_add_new_object(jsonc_array_t handle);
/** @brief Copy an object value into an in-range element; ownership remains with the caller. */
JSONC_API void           jsonc_array_set_object(jsonc_array_t handle, size_t index, jsonc_object_t value);
/** @brief Return a borrowed nested array view from an in-range array element. */
JSONC_API jsonc_array_t  jsonc_array_get_array(jsonc_array_t handle, size_t index);
/** @brief Append a new empty array and return its borrowed view. */
JSONC_API jsonc_array_t  jsonc_array_add_new_array(jsonc_array_t handle);
/** @brief Copy an array value into an in-range element; ownership remains with the caller. */
JSONC_API void           jsonc_array_set_array(jsonc_array_t handle, size_t index, jsonc_array_t value);
/** @brief Return the number of elements in the array. */
JSONC_API size_t         jsonc_array_get_size(jsonc_array_t handle);
/** @brief Remove all elements from the array. */
JSONC_API void           jsonc_array_clear(jsonc_array_t handle);
/** @brief Erase an in-range element and return true if it was removed. */
JSONC_API bool           jsonc_array_remove(jsonc_array_t handle, size_t index);

/** @brief Serialize an array into a buffer; returns required bytes excluding NUL and honors dump options. */
JSONC_API size_t jsonc_array_dump(
    jsonc_array_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format
);

/** @brief Copy comments before an indexed element; returns required bytes excluding NUL. */
JSONC_API size_t jsonc_array_get_comments_before(jsonc_array_t handle, char* data, size_t length, size_t index);
/** @brief Copy comments after an indexed element; returns required bytes excluding NUL. */
JSONC_API size_t jsonc_array_get_comments_after(jsonc_array_t handle, char* data, size_t length, size_t index);
/** @brief Replace comments before an indexed element; NULL is rejected and leaves comments unchanged. */
JSONC_API void   jsonc_array_set_comments_before(jsonc_array_t handle, size_t index, const char* comments);
/** @brief Replace comments after an indexed element; NULL is rejected and leaves comments unchanged. */
JSONC_API void   jsonc_array_set_comments_after(jsonc_array_t handle, size_t index, const char* comments);
/** @brief Compare array values for equality. */
JSONC_API bool   jsonc_array_equals(jsonc_array_t lhs, jsonc_array_t rhs);

/** @brief Create an empty owned object; release it with jsonc_free_object(). NULL indicates allocation failure. */
JSONC_API jsonc_object_t jsonc_create_object(void);
/** @brief Create an empty owned array; release it with jsonc_free_array(). NULL indicates allocation failure. */
JSONC_API jsonc_array_t  jsonc_create_array(void);

/** @brief Destroy an owned object handle; NULL is accepted, but borrowed views must not be passed. */
JSONC_API void jsonc_free_object(jsonc_object_t handle);
/** @brief Destroy an owned array handle; NULL is accepted, but borrowed views must not be passed. */
JSONC_API void jsonc_free_array(jsonc_array_t handle);
/** @brief Destroy an owned variant handle; NULL is accepted, but borrowed views must not be passed. */
JSONC_API void jsonc_free_type_variant(jsonc_variant_t handle);

#ifdef __cplusplus
}
#endif

#endif /* SCULK_CJSONC_JSONC_H */