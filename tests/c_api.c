/* Copyright © 2026 SculkCatalystMC. All rights reserved.
 * SPDX-License-Identifier: MPL-2.0
 */

#include <sculk/cjsonc/libjsonc.h>

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef int(JSONC_CALL* value_float_fn)(double*, jsonc_value_t);
typedef int(JSONC_CALL* object_get_float_fn)(double*, jsonc_object_t, const char*);
typedef int(JSONC_CALL* object_set_float_fn)(jsonc_object_t, const char*, double);
typedef int(JSONC_CALL* array_get_float_fn)(double*, jsonc_array_t, size_t);
typedef int(JSONC_CALL* array_set_float_fn)(jsonc_array_t, size_t, double);
typedef int(JSONC_CALL* array_add_float_fn)(jsonc_array_t, double);

#ifdef __cplusplus
#include <type_traits>
static_assert(std::is_same_v<decltype(&jsonc_value_to_float), value_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_object_get_float), object_get_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_object_set_float), object_set_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_array_get_float), array_get_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_array_set_float), array_set_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_array_add_float), array_add_float_fn>);
#define CHECK_DISTINCT_HANDLES(A, B) static_assert(!std::is_convertible_v<A, B> && !std::is_convertible_v<B, A>)
CHECK_DISTINCT_HANDLES(jsonc_value_t, jsonc_object_t);
CHECK_DISTINCT_HANDLES(jsonc_value_t, jsonc_array_t);
CHECK_DISTINCT_HANDLES(jsonc_value_t, jsonc_object_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_value_t, jsonc_array_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_object_t, jsonc_array_t);
CHECK_DISTINCT_HANDLES(jsonc_object_t, jsonc_object_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_object_t, jsonc_array_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_array_t, jsonc_object_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_array_t, jsonc_array_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_object_iterator_t, jsonc_array_iterator_t);
#undef CHECK_DISTINCT_HANDLES
#else
_Static_assert(_Generic(&jsonc_value_to_float, value_float_fn: 1, default: 0), "jsonc_value_to_float must use double output");
_Static_assert(_Generic(&jsonc_object_get_float, object_get_float_fn: 1, default: 0), "jsonc_object_get_float must use double");
_Static_assert(_Generic(&jsonc_object_set_float, object_set_float_fn: 1, default: 0), "jsonc_object_set_float must use double");
_Static_assert(_Generic(&jsonc_array_get_float, array_get_float_fn: 1, default: 0), "jsonc_array_get_float must use double");
_Static_assert(_Generic(&jsonc_array_set_float, array_set_float_fn: 1, default: 0), "jsonc_array_set_float must use double");
_Static_assert(_Generic(&jsonc_array_add_float, array_add_float_fn: 1, default: 0), "jsonc_array_add_float must use double");
#define JSONC_HANDLE_KIND(value)                                                                                                                     \
    _Generic((value), jsonc_value_t: 1, jsonc_object_t: 2, jsonc_array_t: 3, jsonc_object_iterator_t: 4, jsonc_array_iterator_t: 5, default: 0)
_Static_assert(JSONC_HANDLE_KIND((jsonc_value_t)0) == 1, "value handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_object_t)0) == 2, "object handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_array_t)0) == 3, "array handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_object_iterator_t)0) == 4, "object iterator handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_array_iterator_t)0) == 5, "array iterator handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((void*)0) == 0, "handles must not be void pointers");
#undef JSONC_HANDLE_KIND
#if defined(_WIN32) && defined(_M_IX86)
_Static_assert(
    _Generic(&jsonc_get_value_type, int(__cdecl*)(jsonc_value_t): 1, default: 0),
    "C API functions must use __cdecl even when the compiler default differs"
);
#endif
#endif

#ifndef JSONC_MAX_PARSE_DEPTH
#define JSONC_MAX_PARSE_DEPTH 128
#endif

static int check(bool condition, const char* message) {
    if (!condition) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        fputs(message, stderr);
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        fputc('\n', stderr);
    }
    return condition ? 0 : 1;
}

static int check_value_construction(void) {
    int            failures = 0;
    jsonc_value_t  value = NULL, object_copy = NULL, array_copy = NULL, borrowed = NULL;
    jsonc_object_t object = NULL, copied_object = NULL;
    jsonc_array_t  array = NULL, copied_array = NULL;
    const char*    string_view = NULL;
    int64_t        number      = 0;
    char           text[8]     = {0};
    size_t         length      = 0;

    if (jsonc_create_value(&value) != JSONC_STATUS_OK || jsonc_create_object(&object) != JSONC_STATUS_OK
        || jsonc_create_array(&array) != JSONC_STATUS_OK) {
        jsonc_free_value(value);
        jsonc_free_object(object);
        jsonc_free_array(array);
        return check(false, "value construction test setup must succeed");
    }
    failures += check(jsonc_get_value_type(value) == JSONC_VALUE_TYPE_NULL, "new value must be null");
    failures += check(
        jsonc_value_set_bool(value, true) == JSONC_STATUS_OK && jsonc_value_set_signed(value, -42) == JSONC_STATUS_OK
            && jsonc_value_to_signed(&number, value) == JSONC_STATUS_OK && number == -42 && jsonc_value_set_unsigned(value, 42) == JSONC_STATUS_OK
            && jsonc_value_set_float(value, 1.5) == JSONC_STATUS_OK,
        "value scalar setters must replace the value"
    );
    failures += check(
        jsonc_value_set_float(value, INFINITY) == JSONC_ERROR_INVALID_ARGUMENT
            && jsonc_value_set_any_int(value, "123456789012345678901234567890") == JSONC_STATUS_OK
            && jsonc_value_set_any_float(value, "1.25") == JSONC_STATUS_OK && jsonc_value_set_any_number(value, "-3") == JSONC_STATUS_OK
            && jsonc_value_set_any_int(value, "invalid") == JSONC_ERROR_INVALID_ARGUMENT && jsonc_value_to_signed(&number, value) == JSONC_STATUS_OK
            && number == -3,
        "numeric setters must validate input without changing the value on failure"
    );
    failures += check(
        jsonc_value_set_string_n(value, "a\0b", 3) == JSONC_STATUS_OK
            && jsonc_value_get_string_copy(&length, value, text, sizeof(text)) == JSONC_STATUS_OK && length == 3 && memcmp(text, "a\0b", 3) == 0
            && jsonc_value_set_string(value, "ok") == JSONC_STATUS_OK && jsonc_value_as_string(&string_view, value) == JSONC_STATUS_OK
            && jsonc_value_set_string(value, string_view) == JSONC_STATUS_OK
            && jsonc_value_get_string_copy(&length, value, text, sizeof(text)) == JSONC_STATUS_OK && strcmp(text, "ok") == 0,
        "value string setters must support embedded NUL"
    );
    failures += check(
        jsonc_object_set_signed(object, "x", 1) == JSONC_STATUS_OK && jsonc_value_from_object(&object_copy, object) == JSONC_STATUS_OK
            && jsonc_object_set_signed(object, "x", 2) == JSONC_STATUS_OK && jsonc_value_as_object(&copied_object, object_copy) == JSONC_STATUS_OK
            && jsonc_object_get_signed(&number, copied_object, "x") == JSONC_STATUS_OK && number == 1,
        "object conversion must make an independent deep copy"
    );
    failures += check(
        jsonc_value_set_object(value, object) == JSONC_STATUS_OK && jsonc_value_as_object(&copied_object, value) == JSONC_STATUS_OK
            && jsonc_value_set_object(value, copied_object) == JSONC_STATUS_OK,
        "setting a value from its own object view must be safe"
    );
    failures += check(
        jsonc_value_set_comments_before(value, "copied") == JSONC_STATUS_OK && jsonc_array_add_value(array, value) == JSONC_STATUS_OK
            && jsonc_array_get_value(&borrowed, array, 0) == JSONC_STATUS_OK && jsonc_array_add_value(array, borrowed) == JSONC_STATUS_OK
            && jsonc_array_get_value(&borrowed, array, 1) == JSONC_STATUS_OK && jsonc_array_set_value(array, 0, borrowed) == JSONC_STATUS_OK
            && jsonc_array_get_value(&borrowed, array, 0) == JSONC_STATUS_OK
            && jsonc_value_get_comments_before(&length, borrowed, text, sizeof(text)) == JSONC_STATUS_OK && strcmp(text, "copied") == 0,
        "array value operations must safely copy aliased values and comments"
    );
    failures += check(
        jsonc_array_set_value(array, 2, value) == JSONC_OUT_OF_RANGE && jsonc_value_from_array(&array_copy, array) == JSONC_STATUS_OK
            && jsonc_array_set_null(array, 0) == JSONC_STATUS_OK && jsonc_value_as_array(&copied_array, array_copy) == JSONC_STATUS_OK
            && jsonc_array_get_type(copied_array, 0) == JSONC_VALUE_TYPE_OBJECT && jsonc_value_set_array(value, array) == JSONC_STATUS_OK
            && jsonc_value_as_array(&copied_array, value) == JSONC_STATUS_OK && jsonc_value_set_array(value, copied_array) == JSONC_STATUS_OK,
        "array conversion must be independent and self-view assignment safe"
    );
    failures += check(
        jsonc_object_set_value(object, "copy", value) == JSONC_STATUS_OK && jsonc_value_set_comments_before(value, "clear me") == JSONC_STATUS_OK
            && jsonc_value_set_null(value) == JSONC_STATUS_OK
            && jsonc_value_get_comments_before(&length, value, text, sizeof(text)) == JSONC_STATUS_OK && length == 0
            && jsonc_object_get_type(object, "copy") == JSONC_VALUE_TYPE_ARRAY,
        "object value setter must copy its source"
    );
    borrowed  = value;
    failures += check(
        jsonc_value_from_object(&borrowed, NULL) == JSONC_ERROR_INVALID_ARGUMENT && borrowed == value
            && jsonc_value_from_array(&borrowed, NULL) == JSONC_ERROR_INVALID_ARGUMENT && borrowed == value
            && jsonc_create_value(NULL) == JSONC_ERROR_INVALID_ARGUMENT,
        "failed constructors must preserve outputs"
    );
    jsonc_free_value(array_copy);
    jsonc_free_value(object_copy);
    jsonc_free_value(value);
    jsonc_free_array(array);
    jsonc_free_object(object);
    return failures;
}

static int check_handle_clones(void) {
    int            failures             = 0;
    jsonc_value_t  root                 = NULL;
    jsonc_value_t  borrowed_value       = NULL;
    jsonc_value_t  value_copy           = NULL;
    jsonc_object_t root_object          = NULL;
    jsonc_object_t borrowed_object      = NULL;
    jsonc_object_t object_copy          = NULL;
    jsonc_object_t value_copy_object    = NULL;
    jsonc_object_t object_copy_nested   = NULL;
    jsonc_object_t source_nested        = NULL;
    jsonc_object_t array_copy_element   = NULL;
    jsonc_object_t source_array_element = NULL;
    jsonc_array_t  borrowed_array       = NULL;
    jsonc_array_t  array_copy           = NULL;
    int            status               = jsonc_parse_content(&root, "{\"object\":{\"nested\":{\"n\":1}},\"array\":[{\"n\":2}]}", false);
    if (status != JSONC_STATUS_OK) { return check(false, "clone test input must parse"); }

    status = jsonc_value_as_object(&root_object, root);
    if (status == JSONC_STATUS_OK) { status = jsonc_object_get_value(&borrowed_value, root_object, "object"); }
    if (status == JSONC_STATUS_OK) { status = jsonc_object_get_object(&borrowed_object, root_object, "object"); }
    if (status == JSONC_STATUS_OK) { status = jsonc_object_get_array(&borrowed_array, root_object, "array"); }
    if (status != JSONC_STATUS_OK) {
        jsonc_free_value(root);
        return check(false, "clone test borrowed handles must be available");
    }

    jsonc_value_t  unchanged_value   = root;
    jsonc_object_t unchanged_object  = root_object;
    jsonc_array_t  unchanged_array   = borrowed_array;
    failures                        += check(
        jsonc_value_clone(&unchanged_value, NULL) == JSONC_ERROR_INVALID_ARGUMENT && unchanged_value == root,
        "failed value clone must preserve output"
    );
    failures += check(
        jsonc_object_clone(&unchanged_object, NULL) == JSONC_ERROR_INVALID_ARGUMENT && unchanged_object == root_object,
        "failed object clone must preserve output"
    );
    failures += check(
        jsonc_array_clone(&unchanged_array, NULL) == JSONC_ERROR_INVALID_ARGUMENT && unchanged_array == borrowed_array,
        "failed array clone must preserve output"
    );
    failures += check(
        jsonc_value_clone(NULL, borrowed_value) == JSONC_ERROR_INVALID_ARGUMENT
            && jsonc_object_clone(NULL, borrowed_object) == JSONC_ERROR_INVALID_ARGUMENT
            && jsonc_array_clone(NULL, borrowed_array) == JSONC_ERROR_INVALID_ARGUMENT,
        "clone functions must reject NULL output pointers"
    );

    failures += check(
        jsonc_value_set_comments_before(borrowed_value, "value comment") == JSONC_STATUS_OK
            && jsonc_object_set_key_comments_before(borrowed_object, "nested", "key comment") == JSONC_STATUS_OK
            && jsonc_array_set_comments_before(borrowed_array, 0, "element comment") == JSONC_STATUS_OK,
        "clone source comments must be set"
    );
    failures += check(jsonc_value_clone(&value_copy, borrowed_value) == JSONC_STATUS_OK, "borrowed value must clone");
    failures += check(jsonc_object_clone(&object_copy, borrowed_object) == JSONC_STATUS_OK, "borrowed object must clone");
    failures += check(jsonc_array_clone(&array_copy, borrowed_array) == JSONC_STATUS_OK, "borrowed array must clone");
    if (value_copy == NULL || object_copy == NULL || array_copy == NULL) {
        jsonc_free_value(value_copy);
        jsonc_free_object(object_copy);
        jsonc_free_array(array_copy);
        jsonc_free_value(root);
        return failures + check(false, "successful clones must return owned handles");
    }

    failures += check(jsonc_object_set_signed(object_copy, "object-copy", 20) == JSONC_STATUS_OK, "object clone must be mutable");
    status    = jsonc_value_as_object(&value_copy_object, value_copy);
    if (status == JSONC_STATUS_OK) { status = jsonc_object_get_object(&object_copy_nested, object_copy, "nested"); }
    if (status == JSONC_STATUS_OK) { status = jsonc_object_get_object(&source_nested, borrowed_object, "nested"); }
    if (status == JSONC_STATUS_OK) { status = jsonc_array_get_object(&array_copy_element, array_copy, 0); }
    if (status == JSONC_STATUS_OK) { status = jsonc_array_get_object(&source_array_element, borrowed_array, 0); }
    if (status != JSONC_STATUS_OK) {
        jsonc_free_value(value_copy);
        jsonc_free_object(object_copy);
        jsonc_free_array(array_copy);
        jsonc_free_value(root);
        return failures + check(false, "clone test nested handles must be available");
    }

    failures += check(jsonc_object_set_signed(value_copy_object, "value-copy", 10) == JSONC_STATUS_OK, "value clone must be mutable");
    failures += check(jsonc_object_set_signed(object_copy_nested, "n", 11) == JSONC_STATUS_OK, "object clone must deep-copy nested values");
    failures += check(jsonc_object_set_signed(array_copy_element, "n", 22) == JSONC_STATUS_OK, "array clone must deep-copy nested values");

    int64_t number  = 0;
    failures       += check(
        jsonc_object_get_signed(&number, borrowed_object, "value-copy") == JSONC_KEY_ERROR
            && jsonc_object_get_signed(&number, borrowed_object, "object-copy") == JSONC_KEY_ERROR,
        "mutating clones must not change the source object"
    );
    failures += check(
        jsonc_object_get_signed(&number, source_nested, "n") == JSONC_STATUS_OK && number == 1,
        "mutating an object clone must not change its nested source"
    );
    failures += check(
        jsonc_object_get_signed(&number, source_array_element, "n") == JSONC_STATUS_OK && number == 2,
        "mutating an array clone must not change its nested source"
    );
    failures += check(
        jsonc_object_get_signed(&number, object_copy_nested, "n") == JSONC_STATUS_OK && number == 11,
        "object clone must retain its independent nested mutation"
    );
    failures += check(
        jsonc_object_get_signed(&number, array_copy_element, "n") == JSONC_STATUS_OK && number == 22,
        "array clone must retain its independent nested mutation"
    );
    failures += check(jsonc_object_set_signed(source_nested, "n", 99) == JSONC_STATUS_OK, "source nested value must be mutable");
    failures += check(
        jsonc_object_get_signed(&number, object_copy_nested, "n") == JSONC_STATUS_OK && number == 11,
        "mutating the source must not change its clone"
    );

    jsonc_free_value(root);
    failures += check(
        jsonc_object_get_signed(&number, value_copy_object, "value-copy") == JSONC_STATUS_OK && number == 10,
        "value clone must remain valid after its source is freed"
    );
    failures += check(
        jsonc_object_get_signed(&number, object_copy_nested, "n") == JSONC_STATUS_OK && number == 11,
        "object clone must remain valid after its source is freed"
    );
    failures += check(
        jsonc_object_get_signed(&number, array_copy_element, "n") == JSONC_STATUS_OK && number == 22,
        "array clone must remain valid after its source is freed"
    );
    char   comments[64];
    size_t comment_length  = 0;
    failures              += check(
        jsonc_value_get_comments_before(&comment_length, value_copy, comments, sizeof(comments)) == JSONC_STATUS_OK
            && strcmp(comments, "value comment") == 0,
        "value clone must preserve comments"
    );
    failures += check(
        jsonc_object_get_key_comments_before(&comment_length, object_copy, comments, sizeof(comments), "nested") == JSONC_STATUS_OK
            && strcmp(comments, "key comment") == 0,
        "object clone must preserve key comments"
    );
    failures += check(
        jsonc_array_get_comments_before(&comment_length, array_copy, comments, sizeof(comments), 0) == JSONC_STATUS_OK
            && strcmp(comments, "element comment") == 0,
        "array clone must preserve element comments"
    );
    jsonc_value_t  owned_value_copy   = NULL;
    jsonc_object_t owned_object_copy  = NULL;
    jsonc_array_t  owned_array_copy   = NULL;
    failures                         += check(jsonc_value_clone(&owned_value_copy, value_copy) == JSONC_STATUS_OK, "owned value must clone");
    failures                         += check(jsonc_object_clone(&owned_object_copy, object_copy) == JSONC_STATUS_OK, "owned object must clone");
    failures                         += check(jsonc_array_clone(&owned_array_copy, array_copy) == JSONC_STATUS_OK, "owned array must clone");
    jsonc_free_value(value_copy);
    jsonc_free_object(object_copy);
    jsonc_free_array(array_copy);
    failures += check(
        owned_value_copy != NULL && jsonc_value_as_object(&value_copy_object, owned_value_copy) == JSONC_STATUS_OK
            && jsonc_object_get_signed(&number, value_copy_object, "value-copy") == JSONC_STATUS_OK && number == 10,
        "value clone of an owned handle must outlive its source"
    );
    failures += check(
        owned_object_copy != NULL && jsonc_object_get_signed(&number, owned_object_copy, "object-copy") == JSONC_STATUS_OK && number == 20,
        "object clone of an owned handle must outlive its source"
    );
    failures += check(
        owned_array_copy != NULL && jsonc_array_get_object(&array_copy_element, owned_array_copy, 0) == JSONC_STATUS_OK
            && jsonc_object_get_signed(&number, array_copy_element, "n") == JSONC_STATUS_OK && number == 22,
        "array clone of an owned handle must outlive its source"
    );
    jsonc_free_value(owned_value_copy);
    jsonc_free_object(owned_object_copy);
    jsonc_free_array(owned_array_copy);
    return failures;
}

static int check_query_diagnostics(void) {
    typedef bool(JSONC_CALL * object_query)(jsonc_object_t, const char*);
    typedef bool(JSONC_CALL * array_query)(jsonc_array_t, size_t);
    const object_query object_queries[] =
        {jsonc_object_value_is_any_int_type, jsonc_object_value_is_any_float_type, jsonc_object_value_is_any_number_type};
    const array_query array_queries[] =
        {jsonc_array_value_is_any_int_type, jsonc_array_value_is_any_float_type, jsonc_array_value_is_any_number_type};
    jsonc_object_t object   = NULL;
    jsonc_array_t  array    = NULL;
    int            failures = 0;
    if (jsonc_create_object(&object) != JSONC_STATUS_OK || jsonc_create_array(&array) != JSONC_STATUS_OK) {
        jsonc_free_object(object);
        jsonc_free_array(array);
        return check(false, "query test setup must succeed");
    }
    for (size_t i = 0; i < sizeof(object_queries) / sizeof(object_queries[0]); ++i) {
        jsonc_clear_last_error();
        failures += check(!object_queries[i](NULL, "key") && jsonc_get_last_error()[0] != '\0', "null object query must report a diagnostic");
        jsonc_clear_last_error();
        failures += check(!object_queries[i](object, NULL) && jsonc_get_last_error()[0] != '\0', "null key query must report a diagnostic");
        jsonc_clear_last_error();
        failures += check(!object_queries[i](object, "missing") && jsonc_get_last_error()[0] == '\0', "missing key query is not an error");
    }
    for (size_t i = 0; i < sizeof(array_queries) / sizeof(array_queries[0]); ++i) {
        jsonc_clear_last_error();
        failures += check(!array_queries[i](NULL, 0) && jsonc_get_last_error()[0] != '\0', "null array query must report a diagnostic");
        jsonc_clear_last_error();
        failures += check(!array_queries[i](array, 0) && jsonc_get_last_error()[0] == '\0', "out-of-range array query is not an error");
    }
    jsonc_clear_last_error();
    failures += check(
        jsonc_object_get_type(NULL, "key") == JSONC_VALUE_TYPE_INVALID && jsonc_get_last_error()[0] != '\0',
        "null object type query must report a diagnostic"
    );
    jsonc_clear_last_error();
    failures += check(
        jsonc_object_get_type(object, NULL) == JSONC_VALUE_TYPE_INVALID && jsonc_get_last_error()[0] != '\0',
        "null key type query must report a diagnostic"
    );
    jsonc_clear_last_error();
    failures += check(
        jsonc_object_get_type(object, "missing") == JSONC_VALUE_TYPE_INVALID && jsonc_get_last_error()[0] == '\0',
        "missing key type query is not an error"
    );
    jsonc_clear_last_error();
    failures += check(
        jsonc_array_get_type(NULL, 0) == JSONC_VALUE_TYPE_INVALID && jsonc_get_last_error()[0] != '\0',
        "null array type query must report a diagnostic"
    );
    jsonc_clear_last_error();
    failures += check(
        jsonc_array_get_type(array, 0) == JSONC_VALUE_TYPE_INVALID && jsonc_get_last_error()[0] == '\0',
        "out-of-range array type query is not an error"
    );
    jsonc_clear_last_error();
    failures += check(
        jsonc_get_value_type(NULL) == JSONC_VALUE_TYPE_INVALID && jsonc_get_last_error()[0] != '\0',
        "null value type query must report a diagnostic"
    );
    jsonc_clear_last_error();
    jsonc_free_object(object);
    jsonc_free_array(array);
    return failures;
}

static int check_float_api(void) {
    int            failures = 0;
    jsonc_object_t object   = NULL;
    jsonc_array_t  array    = NULL;
    (void)jsonc_create_object(&object);
    (void)jsonc_create_array(&array);
    if (object == NULL || array == NULL) {
        jsonc_free_object(object);
        jsonc_free_array(array);
        return check(false, "float test setup must succeed");
    }

    jsonc_clear_last_error();
    failures               += check(jsonc_object_set_float(object, "value", 1.25) == JSONC_STATUS_OK, "object float setter must succeed");
    double converted_float  = 0;
    failures               += check(
        jsonc_object_get_float(&converted_float, object, "value") == JSONC_STATUS_OK && converted_float == 1.25,
        "object float must round-trip"
    );
    jsonc_value_t float_value  = NULL;
    failures                  += check(
        jsonc_object_get_value_n(&float_value, object, "value", 5) == JSONC_STATUS_OK
            && jsonc_value_to_float(&converted_float, float_value) == JSONC_STATUS_OK && converted_float == 1.25,
        "variant float must round-trip"
    );
    failures += check(jsonc_array_add_float(array, -2.5) == JSONC_STATUS_OK, "array float append must succeed");
    failures +=
        check(jsonc_array_get_float(&converted_float, array, 0) == JSONC_STATUS_OK && converted_float == -2.5, "appended float must round-trip");
    failures += check(jsonc_array_set_float(array, 0, DBL_MAX) == JSONC_STATUS_OK, "array float set must succeed");
    failures +=
        check(jsonc_array_get_float(&converted_float, array, 0) == JSONC_STATUS_OK && converted_float == DBL_MAX, "maximum double must round-trip");
    failures += check(jsonc_array_set_float(array, 0, DBL_TRUE_MIN) == JSONC_STATUS_OK, "small float set must succeed");
    failures += check(
        jsonc_array_get_float(&converted_float, array, 0) == JSONC_STATUS_OK && converted_float == DBL_TRUE_MIN,
        "minimum positive double must round-trip"
    );
    failures += check(jsonc_array_set_float(array, 0, -0.0) == JSONC_STATUS_OK, "negative zero set must succeed");
    failures +=
        check(jsonc_array_get_float(&converted_float, array, 0) == JSONC_STATUS_OK && signbit(converted_float) != 0, "negative zero must round-trip");
    failures += check(jsonc_get_last_error()[0] == '\0', "valid float operations must not set an error");

    jsonc_clear_last_error();
    failures += check(jsonc_object_set_float(object, "value", NAN) == JSONC_ERROR_INVALID_ARGUMENT, "object setter must report NaN");
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "object setter must reject NaN");
    failures += check(
        jsonc_object_get_float(&converted_float, object, "value") == JSONC_STATUS_OK && converted_float == 1.25,
        "rejected NaN must leave the object unchanged"
    );
    jsonc_clear_last_error();
    failures += check(jsonc_object_set_float(object, "value", INFINITY) == JSONC_ERROR_INVALID_ARGUMENT, "object setter must report infinity");
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "object setter must reject infinity");
    failures += check(
        jsonc_object_get_float(&converted_float, object, "value") == JSONC_STATUS_OK && converted_float == 1.25,
        "rejected infinity must leave the object unchanged"
    );

    jsonc_clear_last_error();
    failures += check(jsonc_array_set_float(array, 0, -INFINITY) == JSONC_ERROR_INVALID_ARGUMENT, "array setter must report infinity");
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "array setter must reject infinity");
    failures += check(
        jsonc_array_get_float(&converted_float, array, 0) == JSONC_STATUS_OK && signbit(converted_float) != 0,
        "rejected infinity must leave the array unchanged"
    );
    jsonc_clear_last_error();
    failures          += check(jsonc_array_add_float(array, NAN) == JSONC_ERROR_INVALID_ARGUMENT, "array append must report NaN");
    failures          += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "array append must reject NaN");
    size_t array_size  = 0;
    failures +=
        check(jsonc_array_get_size(&array_size, array) == JSONC_STATUS_OK && array_size == 1, "rejected NaN must not append an array element");

    jsonc_value_t precise = NULL;
    (void)jsonc_parse_content_strict(&precise, "1.2345678901234567890123456789012345678901234567890123456789", false);
    failures += check(precise != NULL, "high-precision float setup must succeed");
    if (precise != NULL) {
        failures += check(jsonc_get_value_type(precise) == JSONC_VALUE_TYPE_HIGH_PRECISION_FLOAT, "high-precision float must retain its text");
        failures += check(
            jsonc_value_to_float(&converted_float, precise) == JSONC_STATUS_OK && converted_float == 1.2345678901234567,
            "high-precision float must convert to double"
        );
        jsonc_free_value(precise);
    }

    failures += check(jsonc_object_set_any_float(object, "value", "1e309") == JSONC_STATUS_OK, "large float setup must succeed");
    jsonc_clear_last_error();
    converted_float  = 7;
    failures        += check(
        jsonc_object_get_float(&converted_float, object, "value") == JSONC_OUT_OF_RANGE && converted_float == 7,
        "out-of-range object float must leave output unchanged"
    );
    failures += check(
        strstr(jsonc_get_last_error(), "outside the destination floating-point range") != NULL,
        "out-of-range object float must report its cause"
    );
    jsonc_clear_last_error();
    converted_float  = 7;
    failures        += check(
        jsonc_object_get_value_n(&float_value, object, "value", 5) == JSONC_STATUS_OK
            && jsonc_value_to_float(&converted_float, float_value) == JSONC_OUT_OF_RANGE && converted_float == 7,
        "out-of-range value float must leave output unchanged"
    );
    failures += check(
        strstr(jsonc_get_last_error(), "outside the destination floating-point range") != NULL,
        "out-of-range variant float must report its cause"
    );

    failures += check(jsonc_array_set_any_float(array, 0, "-1e309") == JSONC_STATUS_OK, "negative large float setup must succeed");
    jsonc_clear_last_error();
    converted_float  = 7;
    failures        += check(
        jsonc_array_get_float(&converted_float, array, 0) == JSONC_OUT_OF_RANGE && converted_float == 7,
        "out-of-range array float must leave output unchanged"
    );
    failures += check(
        strstr(jsonc_get_last_error(), "outside the destination floating-point range") != NULL,
        "out-of-range array float must report its cause"
    );
    failures += check(jsonc_array_set_any_float(array, 0, "1e-99999") == JSONC_STATUS_OK, "tiny high-precision float setup must succeed");
    jsonc_clear_last_error();
    failures +=
        check(jsonc_array_get_float(&converted_float, array, 0) == JSONC_STATUS_OK && converted_float == 0.0, "tiny float must underflow to zero");
    failures           += check(jsonc_get_last_error()[0] == '\0', "underflow must follow the C++ conversion semantics");
    char   text[32]     = {0};
    size_t text_length  = 0;
    failures           += check(
        jsonc_array_get_any_float(&text_length, array, text, sizeof(text), 0) == JSONC_STATUS_OK && text_length == strlen("1e-99999")
            && strcmp(text, "1e-99999") == 0,
        "text interface must preserve a float outside the native range"
    );

    jsonc_free_object(object);
    jsonc_free_array(array);
    return failures;
}

int main(void) {
    int failures  = check_float_api();
    failures     += check_value_construction();
    failures     += check_query_diagnostics();
    failures     += check_handle_clones();
    failures     += check(
        jsonc_get_library_version_major() == JSONC_TEST_VERSION_MAJOR && jsonc_get_library_version_minor() == JSONC_TEST_VERSION_MINOR
            && jsonc_get_library_version_patch() == JSONC_TEST_VERSION_PATCH
            && strcmp(jsonc_get_library_version_string(), JSONC_TEST_VERSION_STRING) == 0,
        "C API version must match the configured project version"
    );
    jsonc_clear_last_error();
    jsonc_value_t failed_value  = NULL;
    failures                   += check(jsonc_parse_content(&failed_value, NULL, false) == JSONC_ERROR_INVALID_ARGUMENT, "NULL input must fail");
    failures                   += check(strlen(jsonc_get_last_error()) != 0, "failure must set a diagnostic");

    char deep[2 * (JSONC_MAX_PARSE_DEPTH + 1) + 2];
    for (size_t i = 0; i < JSONC_MAX_PARSE_DEPTH + 1; ++i) { deep[i] = '['; }
    deep[JSONC_MAX_PARSE_DEPTH + 1] = '0';
    for (size_t i = JSONC_MAX_PARSE_DEPTH + 2; i < sizeof(deep) - 1; ++i) { deep[i] = ']'; }
    deep[sizeof(deep) - 1] = '\0';
    failures += check(jsonc_parse_content(&failed_value, deep, false) == JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED, "excessive nesting must fail");
    failures += check(strstr(jsonc_get_last_error(), "maximum nesting depth") != NULL, "excessive nesting must report its cause");

    const size_t initial_depth  = jsonc_get_max_parse_depth();
    failures                   += check(initial_depth == JSONC_MAX_PARSE_DEPTH, "C API initial limit must match its configured default");
    failures                   += check(jsonc_set_max_parse_depth(0) == JSONC_ERROR_INVALID_ARGUMENT, "C API must reject a zero depth limit");
    failures                   += check(jsonc_get_max_parse_depth() == initial_depth, "invalid C depth limit must leave the setting unchanged");
    failures                   += check(strstr(jsonc_get_last_error(), "positive") != NULL, "invalid C depth limit must report its cause");
    failures                   += check(jsonc_set_max_parse_depth(1) == JSONC_STATUS_OK, "C API must accept positive depth limits");
    failures                   += check(
        jsonc_parse_content(&failed_value, "[{}]", false) == JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED,
        "regular C parse must reject excessive depth"
    );
    failures += check(
        jsonc_parse_content_n(&failed_value, "[{}]", 4, false) == JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED,
        "length-based C parse must use the runtime limit"
    );
    failures += check(
        jsonc_parse_content_strict(&failed_value, "[{}]", false) == JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED,
        "strict C parse must use the runtime limit"
    );
    failures += check(
        jsonc_parse_content_n_strict(&failed_value, "[{}]", 4, false) == JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED,
        "strict length-based C parse must use the runtime limit"
    );
    failures                  += check(jsonc_set_max_parse_depth(2) == JSONC_STATUS_OK, "C API must accept an increased depth limit");
    jsonc_value_t depth_value  = NULL;
    (void)jsonc_parse_content_n_strict(&depth_value, "[{}]", 4, false);
    failures += check(depth_value != NULL, "mixed nesting must succeed at the runtime limit");
    if (depth_value != NULL) { jsonc_free_value(depth_value); }
    failures    += check(jsonc_set_max_parse_depth(JSONC_MAX_PARSE_DEPTH + 1) == JSONC_STATUS_OK, "C API must allow a limit above its build default");
    depth_value  = NULL;
    (void)jsonc_parse_content(&depth_value, deep, false);
    failures += check(depth_value != NULL, "C API must accept nesting above the build default when configured");
    if (depth_value != NULL) { jsonc_free_value(depth_value); }
    failures += check(jsonc_set_max_parse_depth(initial_depth) == JSONC_STATUS_OK, "C API must restore the initial limit");

    const char    input_without_terminator[] = {'t', 'r', 'u', 'e'};
    jsonc_value_t length_parsed              = NULL;
    (void)jsonc_parse_content_n(&length_parsed, input_without_terminator, sizeof(input_without_terminator), false);
    failures += check(length_parsed != NULL, "length-based parse must accept a non-NUL-terminated range");
    if (length_parsed != NULL) {
        bool converted = false;
        failures +=
            check(jsonc_value_to_bool(&converted, length_parsed) == JSONC_STATUS_OK && converted, "length-based parse must parse the supplied range");
        jsonc_free_value(length_parsed);
    }
    failures += check(
        jsonc_parse_content_n(&failed_value, input_without_terminator, 3, false) != JSONC_STATUS_OK,
        "length-based parse must respect the supplied length"
    );
    failures += check(strlen(jsonc_get_last_error()) != 0, "length-based parse failure must set a diagnostic");
    failures +=
        check(jsonc_parse_content_n(&failed_value, NULL, 0, false) == JSONC_ERROR_INVALID_ARGUMENT, "length-based parse must reject a NULL input");
    const char*   strict_comment = "true /* accepted trailing comment */";
    jsonc_value_t strict_value   = NULL;
    (void)jsonc_parse_content_strict(&strict_value, strict_comment, false);
    bool strict_bool  = false;
    failures         += check(
        strict_value != NULL && jsonc_value_to_bool(&strict_bool, strict_value) == JSONC_STATUS_OK && strict_bool,
        "strict parse must allow trailing whitespace and comments"
    );
    jsonc_free_value(strict_value);
    const char strict_without_terminator[] = {'t', 'r', 'u', 'e'};
    strict_value                           = NULL;
    (void)jsonc_parse_content_n_strict(&strict_value, strict_without_terminator, sizeof(strict_without_terminator), false);
    strict_bool  = false;
    failures    += check(
        strict_value != NULL && jsonc_value_to_bool(&strict_bool, strict_value) == JSONC_STATUS_OK && strict_bool,
        "strict length-based parse must accept a complete range"
    );
    jsonc_free_value(strict_value);
    const char strict_with_trailing[]  = {'t', 'r', 'u', 'e', ' ', 'x'};
    failures                          += check(
        jsonc_parse_content_n_strict(&failed_value, strict_with_trailing, sizeof(strict_with_trailing), false) == JSONC_PARSE_ERROR_TRAILING_INPUT,
        "strict length-based parse must reject trailing bytes"
    );
    failures += check(strstr(jsonc_get_last_error(), "trailing input") != NULL, "strict parse must report unconsumed input");

    jsonc_value_t merge_target = NULL;
    jsonc_value_t merge_source = NULL;
    (void)jsonc_parse_content_strict(&merge_target, "{\"a\":1,\"b\":[1,2]}", false);
    (void)jsonc_parse_content_strict(&merge_source, "{\"a\":null,\"b\":[2,3]}", false);
    failures += check(merge_target != NULL && merge_source != NULL, "merge operands must parse");
    if (merge_target != NULL && merge_source != NULL) {
        char   merge_output[128]  = {0};
        size_t merge_length       = 0;
        failures                 += check(
            jsonc_value_dump(&merge_length, merge_target, NULL, 0, -1, false, true, true, true) == JSONC_STATUS_OK,
            "merge size query must succeed"
        );
        failures += check(jsonc_value_deep_merge(merge_target, merge_source, true) == JSONC_STATUS_OK, "C deep merge must succeed");
        failures += check(
            jsonc_value_dump(&merge_length, merge_target, merge_output, sizeof(merge_output), -1, false, true, true, true) == JSONC_STATUS_OK,
            "deep merge dump must succeed"
        );
        failures += check(strcmp(merge_output, "{\"a\":null,\"b\":[1,2,3]}") == 0, "C deep merge must preserve null and union arrays");
        failures += check(jsonc_value_merge_patch(merge_target, merge_source) == JSONC_STATUS_OK, "C merge patch must succeed");
        failures += check(
            jsonc_value_dump(&merge_length, merge_target, merge_output, sizeof(merge_output), -1, false, true, true, true) == JSONC_STATUS_OK,
            "merge patch dump must succeed"
        );
        failures += check(strcmp(merge_output, "{\"b\":[2,3]}") == 0, "C merge patch must remove null keys and replace arrays");
    }
    if (merge_target != NULL) { jsonc_free_value(merge_target); }
    if (merge_source != NULL) { jsonc_free_value(merge_source); }

    merge_target = NULL;
    (void)jsonc_parse_content_strict(&merge_target, "{\"nested\":{\"nested\":null,\"value\":1}}", false);
    failures += check(merge_target != NULL, "aliased merge source must parse");
    if (merge_target != NULL) {
        jsonc_value_t  nested        = NULL;
        jsonc_object_t merge_object  = NULL;
        failures                    += check(jsonc_value_as_object(&merge_object, merge_target) == JSONC_STATUS_OK, "merge target must be an object");
        failures                    += check(
            jsonc_object_get_value_n(&nested, merge_object, "nested", 6) == JSONC_STATUS_OK && nested != NULL,
            "aliased merge source must be accessible"
        );
        if (nested != NULL) {
            char   merge_output[128]  = {0};
            size_t merge_length       = 0;
            failures                 += check(jsonc_value_merge_patch(merge_target, nested) == JSONC_STATUS_OK, "aliased C merge patch must succeed");
            failures                 += check(
                jsonc_value_dump(&merge_length, merge_target, merge_output, sizeof(merge_output), -1, false, true, true, true) == JSONC_STATUS_OK,
                "aliased merge dump must succeed"
            );
            failures += check(strcmp(merge_output, "{\"value\":1}") == 0, "aliased C patch must use a source snapshot");
        }
        jsonc_free_value(merge_target);
    }

    const char*   precise_scientific = "1.2345678901234567890123456789012345678901234567890123456789e2";
    jsonc_value_t precise_value      = NULL;
    (void)jsonc_parse_content_strict(&precise_value, precise_scientific, false);
    failures += check(precise_value != NULL, "high-precision scientific number must parse through C API");
    if (precise_value != NULL) {
        char   precise_output[128]  = {0};
        size_t precise_length       = 0;
        failures                   += check(
            jsonc_value_dump(&precise_length, precise_value, precise_output, sizeof(precise_output), -1, false, false, true, true) == JSONC_STATUS_OK,
            "precise value dump must succeed"
        );
        failures += check(
            precise_length == strlen(precise_scientific) && strcmp(precise_output, precise_scientific) == 0,
            "C API must preserve an inexact scientific number"
        );
        jsonc_free_value(precise_value);
    }

    failures += check(
        jsonc_parse_content(&failed_value, "{\"a\":[0,{\"b\":\"\\uZZZZ\"}]}", false) == JSONC_PARSE_ERROR_INVALID_UNICODE_ESCAPE,
        "invalid nested Unicode must fail"
    );
    failures += check(
        strstr(jsonc_get_last_error(), "byte offset 16") != NULL && strstr(jsonc_get_last_error(), "expected four hexadecimal digits") != NULL,
        "nested parse failure must preserve its location and diagnostic"
    );

    jsonc_value_t value = NULL;
    (void)jsonc_parse_content(&value, "{\"a\":1,\"b\":2}", false);
    failures += check(value != NULL, "valid input must parse");
    if (value == NULL) { return 1; }
    failures += check(strlen(jsonc_get_last_error()) != 0, "successful parse must preserve the diagnostic");
    jsonc_clear_last_error();
    failures += check(strlen(jsonc_get_last_error()) == 0, "clearing the diagnostic must leave it empty");

    size_t required = 0;
    failures += check(jsonc_value_dump(&required, value, NULL, 0, -1, false, false, true, true) == JSONC_STATUS_OK, "dump size query must succeed");
    char   buffer[5]  = {'x', 'x', 'x', 'x', 'x'};
    size_t truncated  = 0;
    failures         += check(
        jsonc_value_dump(&truncated, value, buffer, sizeof(buffer), -1, false, false, true, true) == JSONC_ERROR_BUFFER_TOO_SMALL
            && required > sizeof(buffer) - 1 && truncated == required,
        "short dump must report required size"
    );
    failures += check(memcmp(buffer, "xxxxx", sizeof(buffer)) == 0, "short dump must not modify the destination");

    char          full_buffer[64] = {0};
    jsonc_value_t other           = NULL;
    (void)jsonc_parse_content(&other, "[1]", false);
    failures += check(other != NULL, "second variant must parse");
    if (other != NULL) {
        size_t written  = 0;
        failures       += check(
            jsonc_value_dump(&written, value, full_buffer, sizeof(full_buffer), -1, false, true, true, true) == JSONC_STATUS_OK,
            "first value dump must succeed"
        );
        failures += check(strcmp(full_buffer, "{\"a\":1,\"b\":2}") == 0, "first variant must serialize correctly");
        failures += check(
            jsonc_value_dump(&written, other, full_buffer, sizeof(full_buffer), -1, false, true, true, true) == JSONC_STATUS_OK,
            "second value dump must succeed"
        );
        failures                  += check(strcmp(full_buffer, "[1]") == 0, "successive dumps must serialize the requested variant");
        jsonc_array_t other_array  = NULL;
        failures +=
            check(jsonc_value_as_array(&other_array, other) == JSONC_STATUS_OK && other_array != NULL, "array value must expose an array view");
        if (other_array != NULL) { jsonc_array_set_signed(other_array, 0, 3); }
        failures += check(
            jsonc_value_dump(&written, other, full_buffer, sizeof(full_buffer), -1, false, true, true, true) == JSONC_STATUS_OK,
            "mutated value dump must succeed"
        );
        failures += check(strcmp(full_buffer, "[3]") == 0, "dump must reflect mutations");
        failures += check(
            jsonc_value_dump(&written, other, full_buffer, sizeof(full_buffer), 2, false, true, true, true) == JSONC_STATUS_OK,
            "formatted value dump must succeed"
        );
        failures += check(strchr(full_buffer, '\n') != NULL, "dump must reflect formatting options");
        jsonc_free_value(other);
    }

    buffer[0]               = 'x';
    size_t comments_length  = 1;
    failures               += check(
        jsonc_value_get_comments_before(&comments_length, value, buffer, sizeof(buffer)) == JSONC_STATUS_OK && comments_length == 0
            && buffer[0] == '\0',
        "empty comments must produce an empty string"
    );
    jsonc_object_t object  = NULL;
    failures              += check(jsonc_value_as_object(&object, value) == JSONC_STATUS_OK && object != NULL, "value must expose an object view");
    if (object == NULL) {
        jsonc_free_value(value);
        return 1;
    }
    failures += check(jsonc_object_remove(object, "a") == JSONC_STATUS_OK, "existing object key must be removed");
    failures += check(jsonc_object_remove(object, "a") == JSONC_KEY_ERROR, "missing object key must not be reported as removed");

    jsonc_value_t iter_value = NULL;
    (void)jsonc_parse_content(&iter_value, "{\"a\":1,\"b\":2}", false);
    failures += check(iter_value != NULL, "iterator test document must parse");
    if (iter_value != NULL) {
        jsonc_object_t iter_object  = NULL;
        failures                   += check(jsonc_value_as_object(&iter_object, iter_value) == JSONC_STATUS_OK, "iterator value must be an object");
        failures += check(jsonc_value_set_comments_before(iter_value, "value comment") == JSONC_STATUS_OK, "setting comments must succeed");
        failures += check(
            jsonc_value_get_comments_before(&comments_length, iter_value, NULL, 0) == JSONC_STATUS_OK && comments_length > 0,
            "variant comment setter must store comments"
        );
        failures += check(jsonc_value_set_comments_before(iter_value, NULL) == JSONC_STATUS_OK, "clearing comments must succeed");
        failures += check(
            jsonc_value_get_comments_before(&comments_length, iter_value, NULL, 0) == JSONC_STATUS_OK && comments_length == 0,
            "NULL variant comments must clear comments"
        );
        jsonc_object_set_key_comments_before(iter_object, "a", "key comment");
        jsonc_object_set_value_comments_before(iter_object, "a", "value comment");
        failures += check(
            jsonc_object_get_key_comments_before(&comments_length, iter_object, NULL, 0, "a") == JSONC_STATUS_OK && comments_length > 0
                && jsonc_object_get_value_comments_before(&comments_length, iter_object, NULL, 0, "a") == JSONC_STATUS_OK && comments_length > 0,
            "object comment setters must store comments"
        );
        jsonc_object_set_key_comments_before(iter_object, "a", NULL);
        jsonc_object_set_value_comments_before(iter_object, "a", NULL);
        failures += check(
            jsonc_object_get_key_comments_before(&comments_length, iter_object, NULL, 0, "a") == JSONC_STATUS_OK && comments_length == 0
                && jsonc_object_get_value_comments_before(&comments_length, iter_object, NULL, 0, "a") == JSONC_STATUS_OK && comments_length == 0,
            "NULL object comments must clear comments"
        );
        jsonc_object_iterator_t it   = NULL;
        jsonc_object_iterator_t end  = NULL;
        failures                    += check(jsonc_object_iterator_begin(&it, iter_object) == JSONC_STATUS_OK, "object iterator begin must succeed");
        failures                    += check(jsonc_object_iterator_end(&end, iter_object) == JSONC_STATUS_OK, "object iterator end must succeed");
        size_t visited               = 0;
        while (jsonc_object_iterator_valid(it)) {
            const char*   key     = NULL;
            jsonc_value_t member  = NULL;
            failures             += check(jsonc_object_iterator_key(&key, it) == JSONC_STATUS_OK, "iterator key must succeed");
            failures             += check(jsonc_object_iterator_value(&member, it) == JSONC_STATUS_OK, "iterator value must succeed");
            failures             += check(key != NULL && member != NULL, "object iterator must expose a key and borrowed value");
            int member_type       = jsonc_get_value_type(member);
            failures             += check(
                member_type == JSONC_VALUE_TYPE_SIGNED || member_type == JSONC_VALUE_TYPE_UNSIGNED,
                "object iterator value must expose an integer member type"
            );
            ++visited;
            failures += check(jsonc_object_iterator_next(it) == JSONC_STATUS_OK, "object iterator advance must succeed");
        }
        failures                  += check(visited == 2 && !jsonc_object_iterator_valid(end), "object iterator must visit all entries once");
        const char* unchanged_key  = "unchanged";
        failures                  += check(
            jsonc_object_iterator_key(&unchanged_key, end) == JSONC_OUT_OF_RANGE && strcmp(unchanged_key, "unchanged") == 0,
            "object end key must preserve output"
        );
        failures += check(jsonc_object_iterator_next(end) == JSONC_OUT_OF_RANGE, "object end advance must fail");
        jsonc_object_iterator_free(it);
        jsonc_object_iterator_free(end);
        jsonc_free_value(iter_value);
    }

    jsonc_value_t array_value = NULL;
    (void)jsonc_parse_content(&array_value, "[1,true,\"x\"]", false);
    failures += check(array_value != NULL, "array iterator test document must parse");
    if (array_value != NULL) {
        jsonc_array_t array  = NULL;
        failures            += check(jsonc_value_as_array(&array, array_value) == JSONC_STATUS_OK, "iterator value must be an array");
        jsonc_array_set_comments_before(array, 0, "array comment");
        failures += check(
            jsonc_array_get_comments_before(&comments_length, array, NULL, 0, 0) == JSONC_STATUS_OK && comments_length > 0,
            "array comment setter must store comments"
        );
        jsonc_array_set_comments_before(array, 0, NULL);
        failures += check(
            jsonc_array_get_comments_before(&comments_length, array, NULL, 0, 0) == JSONC_STATUS_OK && comments_length == 0,
            "NULL array comments must clear comments"
        );
        jsonc_array_iterator_t it   = NULL;
        jsonc_array_iterator_t end  = NULL;
        failures                   += check(jsonc_array_iterator_begin(&it, array) == JSONC_STATUS_OK, "array iterator begin must succeed");
        failures                   += check(jsonc_array_iterator_end(&end, array) == JSONC_STATUS_OK, "array iterator end must succeed");
        size_t visited              = 0;
        while (jsonc_array_iterator_valid(it)) {
            jsonc_value_t element  = NULL;
            failures              += check(jsonc_array_iterator_value(&element, it) == JSONC_STATUS_OK, "array iterator value must succeed");
            failures              += check(element != NULL, "array iterator must expose a borrowed value");
            ++visited;
            failures += check(jsonc_array_iterator_next(it) == JSONC_STATUS_OK, "array iterator advance must succeed");
        }
        failures                      += check(visited == 3 && !jsonc_array_iterator_valid(end), "array iterator must visit all elements once");
        jsonc_value_t unchanged_value  = array_value;
        failures                      += check(
            jsonc_array_iterator_value(&unchanged_value, end) == JSONC_OUT_OF_RANGE && unchanged_value == array_value,
            "array end value must preserve output"
        );
        failures += check(jsonc_array_iterator_next(end) == JSONC_OUT_OF_RANGE, "array end advance must fail");
        jsonc_array_iterator_free(it);
        jsonc_array_iterator_free(end);
        jsonc_free_value(array_value);
    }

    jsonc_object_t owned_object = NULL;
    jsonc_array_t  owned_array  = NULL;
    (void)jsonc_create_object(&owned_object);
    (void)jsonc_create_array(&owned_array);
    failures += check(owned_object != NULL && owned_array != NULL, "owned containers must be created");
    if (owned_object != NULL && owned_array != NULL) {
        uint64_t unsigned_number  = 0;
        failures                 += check(
            jsonc_array_add_unsigned(owned_array, UINT64_MAX) == JSONC_STATUS_OK
                && jsonc_array_get_unsigned(&unsigned_number, owned_array, 0) == JSONC_STATUS_OK && unsigned_number == UINT64_MAX,
            "array append must preserve the maximum unsigned value"
        );
        failures             += check(jsonc_array_remove(owned_array, 0) == JSONC_STATUS_OK, "remove unsigned array value");
        jsonc_object_t child  = NULL;
        failures             += check(jsonc_object_add_new_object(&child, owned_object, "child") == JSONC_STATUS_OK, "child object creation");
        jsonc_object_set_signed(child, "number", 42);
        jsonc_array_t list      = NULL;
        failures               += check(jsonc_object_add_new_array(&list, owned_object, "list") == JSONC_STATUS_OK, "list creation");
        jsonc_object_t element  = NULL;
        failures               += check(jsonc_array_add_new_object(&element, list) == JSONC_STATUS_OK, "element creation");
        jsonc_object_set_bool(element, "flag", true);
        jsonc_array_t nested  = NULL;
        failures             += check(jsonc_array_add_new_array(&nested, list) == JSONC_STATUS_OK, "nested array creation");
        jsonc_array_add_signed(nested, 9);
        int64_t object_number  = 0;
        int64_t array_number   = 0;
        bool    object_flag    = false;
        failures              += check(
            jsonc_object_get_object(&child, owned_object, "child") == JSONC_STATUS_OK
                && jsonc_object_get_signed(&object_number, child, "number") == JSONC_STATUS_OK && object_number == 42
                && jsonc_object_get_array(&list, owned_object, "list") == JSONC_STATUS_OK
                && jsonc_array_get_object(&element, list, 0) == JSONC_STATUS_OK
                && jsonc_object_get_bool(&object_flag, element, "flag") == JSONC_STATUS_OK && object_flag
                && jsonc_array_get_array(&nested, list, 1) == JSONC_STATUS_OK && jsonc_array_get_signed(&array_number, nested, 0) == JSONC_STATUS_OK
                && array_number == 9,
            "borrowed object and array handles must refer to their nested values"
        );
        failures += check(jsonc_array_add_new_object(&element, owned_array) == JSONC_STATUS_OK, "copied object creation");
        failures += check(jsonc_array_set_object(owned_array, 0, child) == JSONC_STATUS_OK, "copy object into array");
        failures += check(jsonc_array_set_array(list, 1, nested) == JSONC_STATUS_OK, "copy overlapping nested array");
        failures += check(
            jsonc_array_get_array(&nested, list, 1) == JSONC_STATUS_OK && jsonc_array_get_signed(&array_number, nested, 0) == JSONC_STATUS_OK
                && array_number == 9,
            "overlapping array copy must preserve its contents"
        );
        failures      += check(jsonc_object_set_array(owned_object, "copy", owned_array) == JSONC_STATUS_OK, "copy array into object");
        object_number  = 0;
        failures      += check(
            jsonc_object_get_array(&list, owned_object, "copy") == JSONC_STATUS_OK && jsonc_array_get_object(&element, list, 0) == JSONC_STATUS_OK
                && jsonc_object_get_signed(&object_number, element, "number") == JSONC_STATUS_OK && object_number == 42,
            "container setters must copy values from typed handles"
        );
    }
    jsonc_free_array(owned_array);
    jsonc_free_object(owned_object);
    jsonc_free_value(NULL);
    jsonc_free_object(NULL);
    jsonc_free_array(NULL);
    jsonc_object_iterator_free(NULL);
    jsonc_array_iterator_free(NULL);

    failures += check(jsonc_object_set_any_int(object, "b", "invalid") == JSONC_ERROR_INVALID_ARGUMENT, "invalid integer must fail");
    failures += check(strlen(jsonc_get_last_error()) != 0, "invalid integer must set a diagnostic");
    size_t size_before_invalid_number = 0;
    failures += check(jsonc_object_get_size(&size_before_invalid_number, object) == JSONC_STATUS_OK, "object size query must succeed");
    failures += check(jsonc_object_set_any_int(object, "empty-int", "") == JSONC_ERROR_INVALID_ARGUMENT, "empty integer text must fail");
    failures += check(jsonc_object_set_any_number(object, "empty-number", "") == JSONC_ERROR_INVALID_ARGUMENT, "empty numeric text must fail");
    size_t size_after_invalid_number  = 0;
    failures                         += check(
        jsonc_object_get_size(&size_after_invalid_number, object) == JSONC_STATUS_OK && size_after_invalid_number == size_before_invalid_number,
        "invalid empty numeric input must not insert object members"
    );

    const char     binary_key[]   = {'k', '\0', 'x'};
    const char     binary_value[] = {'a', '\0', 'b'};
    jsonc_object_t binary_object  = NULL;
    (void)jsonc_create_object(&binary_object);
    failures += check(binary_object != NULL, "binary-key object must be created");
    if (binary_object != NULL) {
        failures += check(
            !jsonc_object_contains_n(binary_object, NULL, 1) && strcmp(jsonc_get_last_error(), "key must not be NULL") == 0,
            "length-aware object APIs must reject NULL keys with nonzero length"
        );
        failures += check(
            jsonc_object_set_string_n(binary_object, binary_key, sizeof(binary_key), binary_value, sizeof(binary_value)) == JSONC_STATUS_OK,
            "binary object string must be set"
        );
        failures += check(
            jsonc_object_contains_n(binary_object, binary_key, sizeof(binary_key)),
            "length-aware object lookup must preserve embedded NUL key bytes"
        );
        char   binary_output[8]    = {0};
        size_t binary_copy_length  = 0;
        failures                  += check(
            jsonc_object_get_string_copy_n(&binary_copy_length, binary_object, binary_key, sizeof(binary_key), binary_output, sizeof(binary_output))
                    == JSONC_STATUS_OK
                && binary_copy_length == sizeof(binary_value) && memcmp(binary_output, binary_value, sizeof(binary_value)) == 0
                && binary_output[sizeof(binary_value)] == '\0',
            "length-aware object string copy must preserve embedded NUL value bytes"
        );
        jsonc_value_t binary_member  = NULL;
        failures                    += check(
            jsonc_object_get_value_n(&binary_member, binary_object, binary_key, sizeof(binary_key)) == JSONC_STATUS_OK,
            "binary member must be readable"
        );
        binary_output[0]      = 'x';
        size_t binary_length  = 0;
        failures             += check(
            jsonc_value_get_string_copy(&binary_length, binary_member, binary_output, sizeof(binary_output)) == JSONC_STATUS_OK
                && binary_length == sizeof(binary_value) && memcmp(binary_output, binary_value, sizeof(binary_value)) == 0,
            "borrowed variant string copy must preserve embedded NUL bytes"
        );
        char   key_output[8]  = {0};
        size_t key_bytes      = 0;
        failures             += check(
            jsonc_object_get_key_at_index_copy(&key_bytes, binary_object, 0, key_output, sizeof(key_output)) == JSONC_STATUS_OK
                && key_bytes == sizeof(binary_key) && memcmp(key_output, binary_key, sizeof(binary_key)) == 0,
            "key copy must preserve embedded NUL bytes"
        );
        char      binary_dump[128] = {0};
        size_t    binary_dump_size = 0;
        const int binary_dump_status =
            jsonc_object_dump(&binary_dump_size, binary_object, binary_dump, sizeof(binary_dump), -1, false, false, true, true);
        jsonc_value_t binary_roundtrip = NULL;
        if (binary_dump_status == JSONC_STATUS_OK) { (void)jsonc_parse_content_n_strict(&binary_roundtrip, binary_dump, binary_dump_size, false); }
        failures += check(binary_roundtrip != NULL, "length-aware strict parse must round-trip embedded NUL strings and keys");
        if (binary_roundtrip != NULL) {
            char           roundtrip_output[8] = {0};
            size_t         roundtrip_length    = 0;
            jsonc_object_t roundtrip_object    = NULL;
            failures += check(jsonc_value_as_object(&roundtrip_object, binary_roundtrip) == JSONC_STATUS_OK, "round-tripped value must be an object");
            failures += check(
                jsonc_object_get_string_copy_n(
                    &roundtrip_length,
                    roundtrip_object,
                    binary_key,
                    sizeof(binary_key),
                    roundtrip_output,
                    sizeof(roundtrip_output)
                ) == JSONC_STATUS_OK
                    && roundtrip_length == sizeof(binary_value) && memcmp(roundtrip_output, binary_value, sizeof(binary_value)) == 0,
                "serialized embedded NUL values must parse back without loss"
            );
            jsonc_free_value(binary_roundtrip);
        }
        jsonc_object_iterator_t binary_iterator = NULL;
        failures += check(jsonc_object_iterator_begin(&binary_iterator, binary_object) == JSONC_STATUS_OK, "binary object iterator must be created");
        key_output[0]      = 'x';
        size_t key_length  = 0;
        failures          += check(
            jsonc_object_iterator_key_copy(&key_length, binary_iterator, key_output, sizeof(key_output)) == JSONC_STATUS_OK
                && key_length == sizeof(binary_key) && memcmp(key_output, binary_key, sizeof(binary_key)) == 0,
            "iterator key copy must preserve embedded NUL bytes"
        );
        jsonc_object_iterator_free(binary_iterator);
        jsonc_object_set_key_comments_before_n(binary_object, binary_key, sizeof(binary_key), "key comment");
        failures += check(
            jsonc_object_get_key_comments_before_n(&comments_length, binary_object, NULL, 0, binary_key, sizeof(binary_key)) == JSONC_STATUS_OK
                && comments_length > 0,
            "length-aware key comment access must find embedded NUL keys"
        );
        jsonc_object_set_key_comments_after_n(binary_object, binary_key, sizeof(binary_key), "key after");
        jsonc_object_set_value_comments_before_n(binary_object, binary_key, sizeof(binary_key), "value before");
        jsonc_object_set_value_comments_after_n(binary_object, binary_key, sizeof(binary_key), "value after");
        failures += check(
            jsonc_object_get_key_comments_after_n(&comments_length, binary_object, NULL, 0, binary_key, sizeof(binary_key)) == JSONC_STATUS_OK
                && comments_length > 0
                && jsonc_object_get_value_comments_before_n(&comments_length, binary_object, NULL, 0, binary_key, sizeof(binary_key))
                       == JSONC_STATUS_OK
                && comments_length > 0
                && jsonc_object_get_value_comments_after_n(&comments_length, binary_object, NULL, 0, binary_key, sizeof(binary_key))
                       == JSONC_STATUS_OK
                && comments_length > 0,
            "length-aware comment access must handle embedded NUL keys"
        );
        jsonc_value_t replacement = NULL;
        (void)jsonc_parse_content_strict(&replacement, "42", false);
        failures += check(replacement != NULL, "strict parser must create a replacement value");
        if (replacement != NULL) {
            failures += check(
                jsonc_object_set_value_n(binary_object, binary_key, sizeof(binary_key), replacement) == JSONC_STATUS_OK,
                "length-aware generic setter must succeed"
            );
            jsonc_value_t replaced  = NULL;
            failures               += check(
                jsonc_object_get_value_n(&replaced, binary_object, binary_key, sizeof(binary_key)) == JSONC_STATUS_OK,
                "replaced member must be readable"
            );
            int64_t converted  = 0;
            failures          += check(
                replaced != NULL && jsonc_value_to_signed(&converted, replaced) == JSONC_STATUS_OK && converted == 42,
                "length-aware generic setter must replace the exact key"
            );
            jsonc_free_value(replacement);
        }
        jsonc_object_set_null_n(binary_object, binary_key, sizeof(binary_key));
        jsonc_value_t null_member  = NULL;
        failures                  += check(
            jsonc_object_get_value_n(&null_member, binary_object, binary_key, sizeof(binary_key)) == JSONC_STATUS_OK
                && jsonc_get_value_type(null_member) == JSONC_VALUE_TYPE_NULL,
            "length-aware null setter must store JSON null"
        );
        failures += check(
            jsonc_object_remove_n(binary_object, binary_key, sizeof(binary_key)) == JSONC_STATUS_OK
                && !jsonc_object_contains_n(binary_object, binary_key, sizeof(binary_key)),
            "length-aware remove must erase the exact key"
        );
        jsonc_object_set_null(binary_object, "plain");
        failures += check(jsonc_object_get_type(binary_object, "plain") == JSONC_VALUE_TYPE_NULL, "object null setter must store JSON null");
        jsonc_free_object(binary_object);
    }

    jsonc_array_t binary_array = NULL;
    (void)jsonc_create_array(&binary_array);
    failures += check(binary_array != NULL, "binary string array must be created");
    if (binary_array != NULL) {
        jsonc_array_add_string_n(binary_array, NULL, 1);
        failures += check(
            jsonc_array_get_size(&size_after_invalid_number, binary_array) == JSONC_STATUS_OK && size_after_invalid_number == 0
                && strcmp(jsonc_get_last_error(), "value must not be NULL") == 0,
            "length-aware array APIs must reject NULL values with nonzero length"
        );
        jsonc_array_add_string_n(binary_array, binary_value, sizeof(binary_value));
        char   binary_output[8]   = {0};
        size_t array_copy_length  = 0;
        failures                 += check(
            jsonc_array_get_string_copy(&array_copy_length, binary_array, 0, binary_output, sizeof(binary_output)) == JSONC_STATUS_OK
                && array_copy_length == sizeof(binary_value) && memcmp(binary_output, binary_value, sizeof(binary_value)) == 0,
            "array string copy must preserve embedded NUL bytes"
        );
        jsonc_array_set_string_n(binary_array, 0, binary_value, sizeof(binary_value));
        jsonc_array_add_string_n(binary_array, NULL, 0);
        binary_output[0]  = 'x';
        failures         += check(
            jsonc_array_get_string_copy(&array_copy_length, binary_array, 1, binary_output, sizeof(binary_output)) == JSONC_STATUS_OK
                && array_copy_length == 0 && binary_output[0] == '\0',
            "length-aware array setter must accept an empty string"
        );
        jsonc_array_set_null(binary_array, 0);
        jsonc_array_set_null(binary_array, 1);
        jsonc_array_add_null(binary_array);
        jsonc_value_t first  = NULL;
        failures            += check(
            jsonc_array_get_value(&first, binary_array, 0) == JSONC_STATUS_OK && jsonc_get_value_type(first) == JSONC_VALUE_TYPE_NULL
                && jsonc_array_get_type(binary_array, 1) == JSONC_VALUE_TYPE_NULL && jsonc_array_get_type(binary_array, 2) == JSONC_VALUE_TYPE_NULL,
            "array null setters must store JSON null"
        );
        jsonc_free_array(binary_array);
    }

    jsonc_free_value(value);
    return failures == 0 ? 0 : 1;
}
