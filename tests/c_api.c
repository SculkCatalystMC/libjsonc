/* Copyright © 2026 SculkCatalystMC. All rights reserved.
 * SPDX-License-Identifier: MPL-2.0
 */

#include <sculk/cjsonc/libjsonc.h>

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef double(JSONC_CALL* variant_float_fn)(jsonc_variant_t);
typedef double(JSONC_CALL* object_get_float_fn)(jsonc_object_t, const char*);
typedef void(JSONC_CALL* object_set_float_fn)(jsonc_object_t, const char*, double);
typedef double(JSONC_CALL* array_get_float_fn)(jsonc_array_t, size_t);
typedef void(JSONC_CALL* array_set_float_fn)(jsonc_array_t, size_t, double);
typedef void(JSONC_CALL* array_add_float_fn)(jsonc_array_t, double);

#ifdef __cplusplus
#include <type_traits>
static_assert(std::is_same_v<decltype(&jsonc_variant_to_float), variant_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_object_get_float), object_get_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_object_set_float), object_set_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_array_get_float), array_get_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_array_set_float), array_set_float_fn>);
static_assert(std::is_same_v<decltype(&jsonc_array_add_float), array_add_float_fn>);
#define CHECK_DISTINCT_HANDLES(A, B) static_assert(!std::is_convertible_v<A, B> && !std::is_convertible_v<B, A>)
CHECK_DISTINCT_HANDLES(jsonc_variant_t, jsonc_object_t);
CHECK_DISTINCT_HANDLES(jsonc_variant_t, jsonc_array_t);
CHECK_DISTINCT_HANDLES(jsonc_variant_t, jsonc_object_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_variant_t, jsonc_array_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_object_t, jsonc_array_t);
CHECK_DISTINCT_HANDLES(jsonc_object_t, jsonc_object_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_object_t, jsonc_array_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_array_t, jsonc_object_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_array_t, jsonc_array_iterator_t);
CHECK_DISTINCT_HANDLES(jsonc_object_iterator_t, jsonc_array_iterator_t);
#undef CHECK_DISTINCT_HANDLES
#else
_Static_assert(_Generic(&jsonc_variant_to_float, variant_float_fn: 1, default: 0), "jsonc_variant_to_float must use double");
_Static_assert(_Generic(&jsonc_object_get_float, object_get_float_fn: 1, default: 0), "jsonc_object_get_float must use double");
_Static_assert(_Generic(&jsonc_object_set_float, object_set_float_fn: 1, default: 0), "jsonc_object_set_float must use double");
_Static_assert(_Generic(&jsonc_array_get_float, array_get_float_fn: 1, default: 0), "jsonc_array_get_float must use double");
_Static_assert(_Generic(&jsonc_array_set_float, array_set_float_fn: 1, default: 0), "jsonc_array_set_float must use double");
_Static_assert(_Generic(&jsonc_array_add_float, array_add_float_fn: 1, default: 0), "jsonc_array_add_float must use double");
#define JSONC_HANDLE_KIND(value)                                                                                                                     \
    _Generic((value), jsonc_variant_t: 1, jsonc_object_t: 2, jsonc_array_t: 3, jsonc_object_iterator_t: 4, jsonc_array_iterator_t: 5, default: 0)
_Static_assert(JSONC_HANDLE_KIND((jsonc_variant_t)0) == 1, "variant handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_object_t)0) == 2, "object handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_array_t)0) == 3, "array handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_object_iterator_t)0) == 4, "object iterator handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((jsonc_array_iterator_t)0) == 5, "array iterator handles must be distinct");
_Static_assert(JSONC_HANDLE_KIND((void*)0) == 0, "handles must not be void pointers");
#undef JSONC_HANDLE_KIND
#if defined(_WIN32) && defined(_M_IX86)
_Static_assert(
    _Generic(&jsonc_get_variant_type, int(__cdecl*)(jsonc_variant_t): 1, default: 0),
    "C API functions must use __cdecl even when the compiler default differs"
);
#endif
#endif

#ifndef JSONC_MAX_PARSE_DEPTH
#define JSONC_MAX_PARSE_DEPTH 128
#endif

static int check(bool condition, const char* message) {
    if (!condition) {
        fputs(message, stderr);
        fputc('\n', stderr);
    }
    return condition ? 0 : 1;
}

static int check_float_api(void) {
    int            failures = 0;
    jsonc_object_t object   = jsonc_create_object();
    jsonc_array_t  array    = jsonc_create_array();
    if (object == NULL || array == NULL) {
        jsonc_free_object(object);
        jsonc_free_array(array);
        return check(false, "float test setup must succeed");
    }

    jsonc_clear_last_error();
    jsonc_object_set_float(object, "value", 1.25);
    failures += check(jsonc_object_get_float(object, "value") == 1.25, "object float must round-trip");
    failures += check(jsonc_variant_to_float(jsonc_object_get_variant_n(object, "value", 5)) == 1.25, "variant float must round-trip");
    jsonc_array_add_float(array, -2.5);
    failures += check(jsonc_array_get_float(array, 0) == -2.5, "appended float must round-trip");
    jsonc_array_set_float(array, 0, DBL_MAX);
    failures += check(jsonc_array_get_float(array, 0) == DBL_MAX, "maximum double must round-trip");
    jsonc_array_set_float(array, 0, DBL_TRUE_MIN);
    failures += check(jsonc_array_get_float(array, 0) == DBL_TRUE_MIN, "minimum positive double must round-trip");
    jsonc_array_set_float(array, 0, -0.0);
    failures += check(signbit(jsonc_array_get_float(array, 0)) != 0, "negative zero must round-trip");
    failures += check(jsonc_get_last_error()[0] == '\0', "valid float operations must not set an error");

    jsonc_clear_last_error();
    jsonc_object_set_float(object, "value", NAN);
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "object setter must reject NaN");
    failures += check(jsonc_object_get_float(object, "value") == 1.25, "rejected NaN must leave the object unchanged");
    jsonc_clear_last_error();
    jsonc_object_set_float(object, "value", INFINITY);
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "object setter must reject infinity");
    failures += check(jsonc_object_get_float(object, "value") == 1.25, "rejected infinity must leave the object unchanged");

    jsonc_clear_last_error();
    jsonc_array_set_float(array, 0, -INFINITY);
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "array setter must reject infinity");
    failures += check(signbit(jsonc_array_get_float(array, 0)) != 0, "rejected infinity must leave the array unchanged");
    jsonc_clear_last_error();
    jsonc_array_add_float(array, NAN);
    failures += check(strstr(jsonc_get_last_error(), "must be finite") != NULL, "array append must reject NaN");
    failures += check(jsonc_array_get_size(array) == 1, "rejected NaN must not append an array element");

    jsonc_variant_t precise  = jsonc_parse_content_strict("1.2345678901234567890123456789012345678901234567890123456789", false);
    failures                += check(precise != NULL, "high-precision float setup must succeed");
    if (precise != NULL) {
        failures += check(jsonc_get_variant_type(precise) == JSONC_VALUE_TYPE_HIGH_PRECISION_FLOAT, "high-precision float must retain its text");
        failures += check(jsonc_variant_to_float(precise) == 1.2345678901234567, "high-precision float must convert to double");
        jsonc_free_type_variant(precise);
    }

    failures += check(jsonc_object_set_any_float(object, "value", "1e309"), "large float setup must succeed");
    jsonc_clear_last_error();
    failures += check(jsonc_object_get_float(object, "value") == 0.0, "out-of-range object float must return zero");
    failures += check(strstr(jsonc_get_last_error(), "out of range for double") != NULL, "out-of-range object float must report its cause");
    jsonc_clear_last_error();
    failures += check(jsonc_variant_to_float(jsonc_object_get_variant_n(object, "value", 5)) == 0.0, "out-of-range variant float must return zero");
    failures += check(strstr(jsonc_get_last_error(), "out of range for double") != NULL, "out-of-range variant float must report its cause");

    failures += check(jsonc_array_set_any_float(array, 0, "-1e309"), "negative large float setup must succeed");
    jsonc_clear_last_error();
    failures += check(jsonc_array_get_float(array, 0) == 0.0, "out-of-range array float must return zero");
    failures += check(strstr(jsonc_get_last_error(), "out of range for double") != NULL, "out-of-range array float must report its cause");
    failures += check(jsonc_array_set_any_float(array, 0, "1e-99999"), "tiny high-precision float setup must succeed");
    jsonc_clear_last_error();
    failures      += check(jsonc_array_get_float(array, 0) == 0.0, "unconvertible tiny float must return zero");
    failures      += check(strstr(jsonc_get_last_error(), "out of range for double") != NULL, "unconvertible tiny float must report its cause");
    char text[32]  = {0};
    failures      += check(
        jsonc_array_get_any_float(array, text, sizeof(text), 0) == strlen("1e-99999") && strcmp(text, "1e-99999") == 0,
        "text interface must preserve a float outside the native range"
    );

    jsonc_free_object(object);
    jsonc_free_array(array);
    return failures;
}

int main(void) {
    int failures  = check_float_api();
    failures     += check(
        jsonc_get_library_version_major() == 2 && jsonc_get_library_version_minor() == 0 && jsonc_get_library_version_patch() == 1
            && strcmp(jsonc_get_library_version_string(), "v2.0.1") == 0,
        "C API version must match 2.0.1"
    );
    jsonc_clear_last_error();
    failures += check(jsonc_parse_content(NULL, false) == NULL, "NULL input must fail");
    failures += check(strlen(jsonc_get_last_error()) != 0, "failure must set a diagnostic");

    char deep[2 * (JSONC_MAX_PARSE_DEPTH + 1) + 2];
    for (size_t i = 0; i < JSONC_MAX_PARSE_DEPTH + 1; ++i) { deep[i] = '['; }
    deep[JSONC_MAX_PARSE_DEPTH + 1] = '0';
    for (size_t i = JSONC_MAX_PARSE_DEPTH + 2; i < sizeof(deep) - 1; ++i) { deep[i] = ']'; }
    deep[sizeof(deep) - 1]  = '\0';
    failures               += check(jsonc_parse_content(deep, false) == NULL, "excessive nesting must fail");
    failures               += check(strstr(jsonc_get_last_error(), "maximum nesting depth") != NULL, "excessive nesting must report its cause");

    const size_t initial_depth  = jsonc_get_max_parse_depth();
    failures                   += check(initial_depth == JSONC_MAX_PARSE_DEPTH, "C API initial limit must match its configured default");
    failures                   += check(!jsonc_set_max_parse_depth(0), "C API must reject a zero depth limit");
    failures                   += check(jsonc_get_max_parse_depth() == initial_depth, "invalid C depth limit must leave the setting unchanged");
    failures                   += check(strstr(jsonc_get_last_error(), "positive") != NULL, "invalid C depth limit must report its cause");
    failures                   += check(jsonc_set_max_parse_depth(1), "C API must accept positive depth limits");
    failures                   += check(jsonc_parse_content("[{}]", false) == NULL, "regular C parse must reject excessive depth");
    failures                   += check(jsonc_parse_content_n("[{}]", 4, false) == NULL, "length-based C parse must use the runtime limit");
    failures                   += check(jsonc_parse_content_strict("[{}]", false) == NULL, "strict C parse must use the runtime limit");
    failures += check(jsonc_parse_content_n_strict("[{}]", 4, false) == NULL, "strict length-based C parse must use the runtime limit");
    failures += check(jsonc_set_max_parse_depth(2), "C API must accept an increased depth limit");
    jsonc_variant_t depth_value  = jsonc_parse_content_n_strict("[{}]", 4, false);
    failures                    += check(depth_value != NULL, "mixed nesting must succeed at the runtime limit");
    if (depth_value != NULL) { jsonc_free_type_variant(depth_value); }
    failures    += check(jsonc_set_max_parse_depth(JSONC_MAX_PARSE_DEPTH + 1), "C API must allow a limit above its build default");
    depth_value  = jsonc_parse_content(deep, false);
    failures    += check(depth_value != NULL, "C API must accept nesting above the build default when configured");
    if (depth_value != NULL) { jsonc_free_type_variant(depth_value); }
    failures += check(jsonc_set_max_parse_depth(initial_depth), "C API must restore the initial limit");

    const char      input_without_terminator[]  = {'t', 'r', 'u', 'e'};
    jsonc_variant_t length_parsed               = jsonc_parse_content_n(input_without_terminator, sizeof(input_without_terminator), false);
    failures                                   += check(length_parsed != NULL, "length-based parse must accept a non-NUL-terminated range");
    if (length_parsed != NULL) {
        failures += check(jsonc_variant_to_bool(length_parsed), "length-based parse must parse the supplied range");
        jsonc_free_type_variant(length_parsed);
    }
    failures += check(jsonc_parse_content_n(input_without_terminator, 3, false) == NULL, "length-based parse must respect the supplied length");
    failures += check(strlen(jsonc_get_last_error()) != 0, "length-based parse failure must set a diagnostic");
    failures += check(jsonc_parse_content_n(NULL, 0, false) == NULL, "length-based parse must reject a NULL input");
    const char*     strict_comment = "true /* accepted trailing comment */";
    jsonc_variant_t strict_value   = jsonc_parse_content_strict(strict_comment, false);
    failures += check(strict_value != NULL && jsonc_variant_to_bool(strict_value), "strict parse must allow trailing whitespace and comments");
    jsonc_free_type_variant(strict_value);
    const char strict_without_terminator[] = {'t', 'r', 'u', 'e'};
    strict_value                           = jsonc_parse_content_n_strict(strict_without_terminator, sizeof(strict_without_terminator), false);
    failures += check(strict_value != NULL && jsonc_variant_to_bool(strict_value), "strict length-based parse must accept a complete range");
    jsonc_free_type_variant(strict_value);
    const char strict_with_trailing[]  = {'t', 'r', 'u', 'e', ' ', 'x'};
    failures                          += check(
        jsonc_parse_content_n_strict(strict_with_trailing, sizeof(strict_with_trailing), false) == NULL,
        "strict length-based parse must reject trailing bytes"
    );
    failures += check(strcmp(jsonc_get_last_error(), "trailing input after JSONC value") == 0, "strict parse must report unconsumed input");

    jsonc_variant_t merge_target  = jsonc_parse_content_strict("{\"a\":1,\"b\":[1,2]}", false);
    jsonc_variant_t merge_source  = jsonc_parse_content_strict("{\"a\":null,\"b\":[2,3]}", false);
    failures                     += check(merge_target != NULL && merge_source != NULL, "merge operands must parse");
    if (merge_target != NULL && merge_source != NULL) {
        char merge_output[128] = {0};
        jsonc_variant_dump(merge_target, NULL, 0, -1, false, true, true, true);
        failures += check(jsonc_variant_deep_merge(merge_target, merge_source, true), "C deep merge must succeed");
        jsonc_variant_dump(merge_target, merge_output, sizeof(merge_output), -1, false, true, true, true);
        failures += check(strcmp(merge_output, "{\"a\":null,\"b\":[1,2,3]}") == 0, "C deep merge must preserve null and union arrays");
        failures += check(jsonc_variant_merge_patch(merge_target, merge_source), "C merge patch must succeed");
        jsonc_variant_dump(merge_target, merge_output, sizeof(merge_output), -1, false, true, true, true);
        failures += check(strcmp(merge_output, "{\"b\":[2,3]}") == 0, "C merge patch must remove null keys and replace arrays");
    }
    if (merge_target != NULL) { jsonc_free_type_variant(merge_target); }
    if (merge_source != NULL) { jsonc_free_type_variant(merge_source); }

    merge_target  = jsonc_parse_content_strict("{\"nested\":{\"nested\":null,\"value\":1}}", false);
    failures     += check(merge_target != NULL, "aliased merge source must parse");
    if (merge_target != NULL) {
        jsonc_variant_t nested  = jsonc_object_get_variant_n(jsonc_variant_as_object(merge_target), "nested", 6);
        failures               += check(nested != NULL, "aliased merge source must be accessible");
        if (nested != NULL) {
            char merge_output[128]  = {0};
            failures               += check(jsonc_variant_merge_patch(merge_target, nested), "aliased C merge patch must succeed");
            jsonc_variant_dump(merge_target, merge_output, sizeof(merge_output), -1, false, true, true, true);
            failures += check(strcmp(merge_output, "{\"value\":1}") == 0, "aliased C patch must use a source snapshot");
        }
        jsonc_free_type_variant(merge_target);
    }

    const char*     precise_scientific  = "1.2345678901234567890123456789012345678901234567890123456789e2";
    jsonc_variant_t precise_value       = jsonc_parse_content_strict(precise_scientific, false);
    failures                           += check(precise_value != NULL, "high-precision scientific number must parse through C API");
    if (precise_value != NULL) {
        char         precise_output[128]  = {0};
        const size_t precise_length       = jsonc_variant_dump(precise_value, precise_output, sizeof(precise_output), -1, false, false, true, true);
        failures                         += check(
            precise_length == strlen(precise_scientific) && strcmp(precise_output, precise_scientific) == 0,
            "C API must preserve an inexact scientific number"
        );
        jsonc_free_type_variant(precise_value);
    }

    failures += check(jsonc_parse_content("{\"a\":[0,{\"b\":\"\\uZZZZ\"}]}", false) == NULL, "invalid nested Unicode must fail");
    failures += check(
        strstr(jsonc_get_last_error(), "byte offset 16") != NULL && strstr(jsonc_get_last_error(), "expected four hexadecimal digits") != NULL,
        "nested parse failure must preserve its location and diagnostic"
    );

    jsonc_variant_t value  = jsonc_parse_content("{\"a\":1,\"b\":2}", false);
    failures              += check(value != NULL, "valid input must parse");
    if (value == NULL) { return 1; }
    failures += check(strlen(jsonc_get_last_error()) != 0, "successful parse must preserve the diagnostic");
    jsonc_clear_last_error();
    failures += check(strlen(jsonc_get_last_error()) == 0, "clearing the diagnostic must leave it empty");

    size_t required   = jsonc_variant_dump(value, NULL, 0, -1, false, false, true, true);
    char   buffer[5]  = {'x', 'x', 'x', 'x', 'x'};
    size_t truncated  = jsonc_variant_dump(value, buffer, sizeof(buffer), -1, false, false, true, true);
    failures         += check(required > sizeof(buffer) - 1 && truncated == required, "dump must report full size after truncation");
    failures         += check(buffer[sizeof(buffer) - 1] == '\0', "truncated output must be NUL-terminated");
    failures         += check(strncmp(buffer, "{\"a\"", sizeof(buffer) - 1) == 0, "truncated output must contain the prefix");

    char            full_buffer[64]  = {0};
    jsonc_variant_t other            = jsonc_parse_content("[1]", false);
    failures                        += check(other != NULL, "second variant must parse");
    if (other != NULL) {
        jsonc_variant_dump(value, full_buffer, sizeof(full_buffer), -1, false, true, true, true);
        failures += check(strcmp(full_buffer, "{\"a\":1,\"b\":2}") == 0, "first variant must serialize correctly");
        jsonc_variant_dump(other, full_buffer, sizeof(full_buffer), -1, false, true, true, true);
        failures += check(strcmp(full_buffer, "[1]") == 0, "successive dumps must serialize the requested variant");
        jsonc_array_set_signed(jsonc_variant_as_array(other), 0, 3);
        jsonc_variant_dump(other, full_buffer, sizeof(full_buffer), -1, false, true, true, true);
        failures += check(strcmp(full_buffer, "[3]") == 0, "dump must reflect mutations");
        jsonc_variant_dump(other, full_buffer, sizeof(full_buffer), 2, false, true, true, true);
        failures += check(strchr(full_buffer, '\n') != NULL, "dump must reflect formatting options");
        jsonc_free_type_variant(other);
    }

    buffer[0]  = 'x';
    failures  += check(
        jsonc_variant_get_comments_before(value, buffer, sizeof(buffer)) == 0 && buffer[0] == '\0',
        "empty comments must produce an empty string"
    );
    jsonc_object_t object  = jsonc_variant_as_object(value);
    failures              += check(jsonc_object_remove(object, "a"), "existing object key must be removed");
    failures              += check(!jsonc_object_remove(object, "a"), "missing object key must not be reported as removed");

    jsonc_variant_t iter_value  = jsonc_parse_content("{\"a\":1,\"b\":2}", false);
    failures                   += check(iter_value != NULL, "iterator test document must parse");
    if (iter_value != NULL) {
        jsonc_object_t iter_object = jsonc_variant_as_object(iter_value);
        jsonc_variant_set_comments_before(iter_value, "value comment");
        failures += check(jsonc_variant_get_comments_before(iter_value, NULL, 0) > 0, "variant comment setter must store comments");
        jsonc_variant_set_comments_before(iter_value, NULL);
        failures += check(jsonc_variant_get_comments_before(iter_value, NULL, 0) == 0, "NULL variant comments must clear comments");
        jsonc_object_set_key_comments_before(iter_object, "a", "key comment");
        jsonc_object_set_value_comments_before(iter_object, "a", "value comment");
        failures += check(
            jsonc_object_get_key_comments_before(iter_object, NULL, 0, "a") > 0
                && jsonc_object_get_value_comments_before(iter_object, NULL, 0, "a") > 0,
            "object comment setters must store comments"
        );
        jsonc_object_set_key_comments_before(iter_object, "a", NULL);
        jsonc_object_set_value_comments_before(iter_object, "a", NULL);
        failures += check(
            jsonc_object_get_key_comments_before(iter_object, NULL, 0, "a") == 0
                && jsonc_object_get_value_comments_before(iter_object, NULL, 0, "a") == 0,
            "NULL object comments must clear comments"
        );
        jsonc_object_iterator_t it      = jsonc_object_iterator_begin(iter_object);
        jsonc_object_iterator_t end     = jsonc_object_iterator_end(iter_object);
        size_t                  visited = 0;
        while (jsonc_object_iterator_valid(it)) {
            const char*     key     = jsonc_object_iterator_key(it);
            jsonc_variant_t member  = jsonc_object_iterator_value(it);
            failures               += check(key != NULL && member != NULL, "object iterator must expose a key and borrowed value");
            int member_type         = jsonc_get_variant_type(member);
            failures               += check(
                member_type == JSONC_VALUE_TYPE_SIGNED || member_type == JSONC_VALUE_TYPE_UNSIGNED,
                "object iterator value must expose an integer member type"
            );
            ++visited;
            jsonc_object_iterator_next(it);
        }
        failures += check(visited == 2 && !jsonc_object_iterator_valid(end), "object iterator must visit all entries once");
        jsonc_object_iterator_free(it);
        jsonc_object_iterator_free(end);
        jsonc_free_type_variant(iter_value);
    }

    jsonc_variant_t array_value  = jsonc_parse_content("[1,true,\"x\"]", false);
    failures                    += check(array_value != NULL, "array iterator test document must parse");
    if (array_value != NULL) {
        jsonc_array_t array = jsonc_variant_as_array(array_value);
        jsonc_array_set_comments_before(array, 0, "array comment");
        failures += check(jsonc_array_get_comments_before(array, NULL, 0, 0) > 0, "array comment setter must store comments");
        jsonc_array_set_comments_before(array, 0, NULL);
        failures                       += check(jsonc_array_get_comments_before(array, NULL, 0, 0) == 0, "NULL array comments must clear comments");
        jsonc_array_iterator_t it       = jsonc_array_iterator_begin(array);
        jsonc_array_iterator_t end      = jsonc_array_iterator_end(array);
        size_t                 visited  = 0;
        while (jsonc_array_iterator_valid(it)) {
            jsonc_variant_t element  = jsonc_array_iterator_value(it);
            failures                += check(element != NULL, "array iterator must expose a borrowed value");
            ++visited;
            jsonc_array_iterator_next(it);
        }
        failures += check(visited == 3 && !jsonc_array_iterator_valid(end), "array iterator must visit all elements once");
        jsonc_array_iterator_free(it);
        jsonc_array_iterator_free(end);
        jsonc_free_type_variant(array_value);
    }

    jsonc_object_t owned_object  = jsonc_create_object();
    jsonc_array_t  owned_array   = jsonc_create_array();
    failures                    += check(owned_object != NULL && owned_array != NULL, "owned containers must be created");
    if (owned_object != NULL && owned_array != NULL) {
        jsonc_object_t child = jsonc_object_add_new_object(owned_object, "child");
        jsonc_object_set_signed(child, "number", 42);
        jsonc_array_t  list    = jsonc_object_add_new_array(owned_object, "list");
        jsonc_object_t element = jsonc_array_add_new_object(list);
        jsonc_object_set_bool(element, "flag", true);
        jsonc_array_t nested = jsonc_array_add_new_array(list);
        jsonc_array_add_signed(nested, 9);
        failures += check(
            jsonc_object_get_signed(jsonc_object_get_object(owned_object, "child"), "number") == 42
                && jsonc_object_get_bool(jsonc_array_get_object(jsonc_object_get_array(owned_object, "list"), 0), "flag")
                && jsonc_array_get_signed(jsonc_array_get_array(jsonc_object_get_array(owned_object, "list"), 1), 0) == 9,
            "borrowed object and array handles must refer to their nested values"
        );
        jsonc_array_add_new_object(owned_array);
        jsonc_array_set_object(owned_array, 0, jsonc_object_get_object(owned_object, "child"));
        jsonc_object_set_array(owned_object, "copy", owned_array);
        failures += check(
            jsonc_object_get_signed(jsonc_array_get_object(jsonc_object_get_array(owned_object, "copy"), 0), "number") == 42,
            "container setters must copy values from typed handles"
        );
    }
    jsonc_free_array(owned_array);
    jsonc_free_object(owned_object);
    jsonc_free_type_variant(NULL);
    jsonc_free_object(NULL);
    jsonc_free_array(NULL);
    jsonc_object_iterator_free(NULL);
    jsonc_array_iterator_free(NULL);

    failures                                += check(!jsonc_object_set_any_int(object, "b", "invalid"), "invalid integer must fail");
    failures                                += check(strlen(jsonc_get_last_error()) != 0, "invalid integer must set a diagnostic");
    const size_t size_before_invalid_number  = jsonc_object_get_size(object);
    failures                                += check(!jsonc_object_set_any_int(object, "empty-int", ""), "empty integer text must fail");
    failures                                += check(!jsonc_object_set_any_number(object, "empty-number", ""), "empty numeric text must fail");
    failures += check(jsonc_object_get_size(object) == size_before_invalid_number, "invalid empty numeric input must not insert object members");

    const char     binary_key[]    = {'k', '\0', 'x'};
    const char     binary_value[]  = {'a', '\0', 'b'};
    jsonc_object_t binary_object   = jsonc_create_object();
    failures                      += check(binary_object != NULL, "binary-key object must be created");
    if (binary_object != NULL) {
        failures += check(
            !jsonc_object_contains_n(binary_object, NULL, 1) && strcmp(jsonc_get_last_error(), "key must not be NULL") == 0,
            "length-aware object APIs must reject NULL keys with nonzero length"
        );
        jsonc_object_set_string_n(binary_object, binary_key, sizeof(binary_key), binary_value, sizeof(binary_value));
        failures += check(
            jsonc_object_contains_n(binary_object, binary_key, sizeof(binary_key)),
            "length-aware object lookup must preserve embedded NUL key bytes"
        );
        char binary_output[8]  = {0};
        failures              += check(
            jsonc_object_get_string_copy_n(binary_object, binary_key, sizeof(binary_key), binary_output, sizeof(binary_output))
                    == sizeof(binary_value)
                && memcmp(binary_output, binary_value, sizeof(binary_value)) == 0 && binary_output[sizeof(binary_value)] == '\0',
            "length-aware object string copy must preserve embedded NUL value bytes"
        );
        jsonc_variant_t binary_member  = jsonc_object_get_variant_n(binary_object, binary_key, sizeof(binary_key));
        binary_output[0]               = 'x';
        failures                      += check(
            jsonc_variant_get_string_copy(binary_member, binary_output, sizeof(binary_output)) == sizeof(binary_value)
                && memcmp(binary_output, binary_value, sizeof(binary_value)) == 0,
            "borrowed variant string copy must preserve embedded NUL bytes"
        );
        char key_output[8]  = {0};
        failures           += check(
            jsonc_object_get_key_at_index_copy(binary_object, 0, key_output, sizeof(key_output)) == sizeof(binary_key)
                && memcmp(key_output, binary_key, sizeof(binary_key)) == 0,
            "key copy must preserve embedded NUL bytes"
        );
        char            binary_dump[128] = {0};
        const size_t    binary_dump_size = jsonc_object_dump(binary_object, binary_dump, sizeof(binary_dump), -1, false, false, true, true);
        jsonc_variant_t binary_roundtrip = binary_dump_size == SIZE_MAX ? NULL : jsonc_parse_content_n_strict(binary_dump, binary_dump_size, false);
        failures += check(binary_roundtrip != NULL, "length-aware strict parse must round-trip embedded NUL strings and keys");
        if (binary_roundtrip != NULL) {
            char roundtrip_output[8]  = {0};
            failures                 += check(
                jsonc_object_get_string_copy_n(
                    jsonc_variant_as_object(binary_roundtrip),
                    binary_key,
                    sizeof(binary_key),
                    roundtrip_output,
                    sizeof(roundtrip_output)
                ) == sizeof(binary_value)
                    && memcmp(roundtrip_output, binary_value, sizeof(binary_value)) == 0,
                "serialized embedded NUL values must parse back without loss"
            );
            jsonc_free_type_variant(binary_roundtrip);
        }
        jsonc_object_iterator_t binary_iterator  = jsonc_object_iterator_begin(binary_object);
        key_output[0]                            = 'x';
        failures                                += check(
            jsonc_object_iterator_key_copy(binary_iterator, key_output, sizeof(key_output)) == sizeof(binary_key)
                && memcmp(key_output, binary_key, sizeof(binary_key)) == 0,
            "iterator key copy must preserve embedded NUL bytes"
        );
        jsonc_object_iterator_free(binary_iterator);
        jsonc_object_set_key_comments_before_n(binary_object, binary_key, sizeof(binary_key), "key comment");
        failures += check(
            jsonc_object_get_key_comments_before_n(binary_object, NULL, 0, binary_key, sizeof(binary_key)) > 0,
            "length-aware key comment access must find embedded NUL keys"
        );
        jsonc_object_set_key_comments_after_n(binary_object, binary_key, sizeof(binary_key), "key after");
        jsonc_object_set_value_comments_before_n(binary_object, binary_key, sizeof(binary_key), "value before");
        jsonc_object_set_value_comments_after_n(binary_object, binary_key, sizeof(binary_key), "value after");
        failures += check(
            jsonc_object_get_key_comments_after_n(binary_object, NULL, 0, binary_key, sizeof(binary_key)) > 0
                && jsonc_object_get_value_comments_before_n(binary_object, NULL, 0, binary_key, sizeof(binary_key)) > 0
                && jsonc_object_get_value_comments_after_n(binary_object, NULL, 0, binary_key, sizeof(binary_key)) > 0,
            "length-aware comment access must handle embedded NUL keys"
        );
        jsonc_variant_t replacement  = jsonc_parse_content_strict("42", false);
        failures                    += check(replacement != NULL, "strict parser must create a replacement value");
        if (replacement != NULL) {
            jsonc_object_set_variant_n(binary_object, binary_key, sizeof(binary_key), replacement);
            failures += check(
                jsonc_variant_to_signed(jsonc_object_get_variant_n(binary_object, binary_key, sizeof(binary_key))) == 42,
                "length-aware generic setter must replace the exact key"
            );
            jsonc_free_type_variant(replacement);
        }
        jsonc_object_set_null_n(binary_object, binary_key, sizeof(binary_key));
        failures += check(
            jsonc_get_variant_type(jsonc_object_get_variant_n(binary_object, binary_key, sizeof(binary_key))) == JSONC_VALUE_TYPE_NULL,
            "length-aware null setter must store JSON null"
        );
        failures += check(
            jsonc_object_remove_n(binary_object, binary_key, sizeof(binary_key))
                && !jsonc_object_contains_n(binary_object, binary_key, sizeof(binary_key)),
            "length-aware remove must erase the exact key"
        );
        jsonc_object_set_null(binary_object, "plain");
        failures += check(jsonc_object_get_type(binary_object, "plain") == JSONC_VALUE_TYPE_NULL, "object null setter must store JSON null");
        jsonc_free_object(binary_object);
    }

    jsonc_array_t binary_array  = jsonc_create_array();
    failures                   += check(binary_array != NULL, "binary string array must be created");
    if (binary_array != NULL) {
        jsonc_array_add_string_n(binary_array, NULL, 1);
        failures += check(
            jsonc_array_get_size(binary_array) == 0 && strcmp(jsonc_get_last_error(), "value must not be NULL") == 0,
            "length-aware array APIs must reject NULL values with nonzero length"
        );
        jsonc_array_add_string_n(binary_array, binary_value, sizeof(binary_value));
        char binary_output[8]  = {0};
        failures              += check(
            jsonc_array_get_string_copy(binary_array, 0, binary_output, sizeof(binary_output)) == sizeof(binary_value)
                && memcmp(binary_output, binary_value, sizeof(binary_value)) == 0,
            "array string copy must preserve embedded NUL bytes"
        );
        jsonc_array_set_string_n(binary_array, 0, binary_value, sizeof(binary_value));
        jsonc_array_add_string_n(binary_array, NULL, 0);
        binary_output[0]  = 'x';
        failures         += check(
            jsonc_array_get_string_copy(binary_array, 1, binary_output, sizeof(binary_output)) == 0 && binary_output[0] == '\0',
            "length-aware array setter must accept an empty string"
        );
        jsonc_array_set_null(binary_array, 0);
        jsonc_array_set_null(binary_array, 1);
        jsonc_array_add_null(binary_array);
        failures += check(
            jsonc_get_variant_type(jsonc_array_get_variant(binary_array, 0)) == JSONC_VALUE_TYPE_NULL
                && jsonc_array_get_type(binary_array, 1) == JSONC_VALUE_TYPE_NULL && jsonc_array_get_type(binary_array, 2) == JSONC_VALUE_TYPE_NULL,
            "array null setters must store JSON null"
        );
        jsonc_free_array(binary_array);
    }

    jsonc_free_type_variant(value);
    return failures == 0 ? 0 : 1;
}
