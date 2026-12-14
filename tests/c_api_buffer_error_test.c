// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include "sculk/cjsonc/libjsonc.h"

#include <string.h>

#define CHECK(expression)                                                                                                                            \
    do {                                                                                                                                             \
        if (!(expression)) { return __LINE__; }                                                                                                      \
    } while (0)

int main(void) {
    jsonc_object_t object = NULL;
    CHECK(jsonc_create_object(&object) == JSONC_STATUS_OK);
    CHECK(object != NULL);

    CHECK(jsonc_object_set_string(object, "text", "kept") == JSONC_STATUS_OK);
    CHECK(jsonc_object_set_string(object, "text", NULL) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);
    const char* text = NULL;
    CHECK(jsonc_object_get_string(&text, object, "text") == JSONC_STATUS_OK && strcmp(text, "kept") == 0);
    CHECK(jsonc_object_set_string(object, "other", "value") == JSONC_STATUS_OK);
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);

    jsonc_value_t existing = NULL;
    CHECK(jsonc_object_get_value(&existing, object, "text") == JSONC_STATUS_OK && existing != NULL);
    size_t string_length   = 99;
    char   short_string[3] = {'x', 'x', 'x'};
    CHECK(jsonc_value_get_string_copy(&string_length, existing, NULL, 0) == JSONC_STATUS_OK && string_length == 4);
    CHECK(
        jsonc_value_get_string_copy(&string_length, existing, short_string, sizeof(short_string)) == JSONC_ERROR_BUFFER_TOO_SMALL
        && string_length == 4 && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(
        jsonc_value_get_string_copy(&string_length, existing, short_string, 0) == JSONC_STATUS_OK && string_length == 4
        && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    char full_string[5];
    CHECK(
        jsonc_value_get_string_copy(&string_length, existing, full_string, sizeof(full_string)) == JSONC_STATUS_OK && string_length == 4
        && strcmp(full_string, "kept") == 0
    );
    jsonc_value_t missing      = existing;
    size_t        object_size  = 0;
    size_t        current_size = 0;
    CHECK(jsonc_object_get_size(&object_size, object) == JSONC_STATUS_OK);
    bool equal = false;
    CHECK(jsonc_object_equals(&equal, object, object) == JSONC_STATUS_OK && equal);
    CHECK(jsonc_object_equals(&equal, object, NULL) == JSONC_ERROR_INVALID_ARGUMENT && equal);
    current_size = 42;
    CHECK(jsonc_object_get_size(&current_size, NULL) == JSONC_ERROR_INVALID_ARGUMENT && current_size == 42);
    CHECK(jsonc_object_get_value(&missing, object, "missing") == JSONC_KEY_ERROR && missing == existing);
    text = "unchanged";
    CHECK(jsonc_object_get_string(&text, object, "missing") == JSONC_KEY_ERROR && strcmp(text, "unchanged") == 0);
    string_length = 99;
    CHECK(
        jsonc_object_get_string_copy_n(&string_length, object, "missing", 7, short_string, sizeof(short_string)) == JSONC_KEY_ERROR
        && string_length == 0 && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(
        !jsonc_object_contains(object, "missing") && jsonc_object_get_size(&current_size, object) == JSONC_STATUS_OK && current_size == object_size
    );
    int64_t missing_number = 17;
    CHECK(jsonc_object_get_signed(&missing_number, object, "missing") == JSONC_KEY_ERROR && missing_number == 17);
    CHECK(
        !jsonc_object_contains(object, "missing") && jsonc_object_get_size(&current_size, object) == JSONC_STATUS_OK && current_size == object_size
    );
    CHECK(jsonc_object_get_value_n(&missing, object, "missing", 7) == JSONC_KEY_ERROR && missing == existing);
    jsonc_object_t unchanged_object = object;
    CHECK(jsonc_object_get_object(&unchanged_object, object, "missing") == JSONC_KEY_ERROR && unchanged_object == object);
    CHECK(
        jsonc_object_get_value_comments_before(&string_length, object, short_string, sizeof(short_string), "missing") == JSONC_KEY_ERROR
        && string_length == 0 && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(
        jsonc_object_get_key_comments_before(&string_length, object, short_string, sizeof(short_string), "missing") == JSONC_KEY_ERROR
        && string_length == 0 && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(
        jsonc_object_get_any_int(&string_length, object, short_string, sizeof(short_string), "missing") == JSONC_KEY_ERROR && string_length == 0
        && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(jsonc_object_get_size(&current_size, object) == JSONC_STATUS_OK && current_size == object_size);
    CHECK(jsonc_object_get_value(NULL, object, "text") == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_object_get_value_n(&missing, object, NULL, 1) == JSONC_ERROR_INVALID_ARGUMENT && missing == existing);
    CHECK(jsonc_object_get_or_create(&missing, object, "new") == JSONC_STATUS_OK && missing != NULL);
    CHECK(jsonc_object_get_type(object, "new") == JSONC_VALUE_TYPE_NULL);
    CHECK(jsonc_object_remove(object, "new") == JSONC_STATUS_OK);
    CHECK(jsonc_object_get_or_create_n(&missing, object, NULL, 0) == JSONC_STATUS_OK && missing != NULL);
    CHECK(jsonc_object_contains_n(object, NULL, 0));
    CHECK(jsonc_object_remove_n(object, NULL, 0) == JSONC_STATUS_OK);
    CHECK(jsonc_object_get_value(&existing, object, "text") == JSONC_STATUS_OK);

    char   short_buffer[2] = {'x', 'x'};
    size_t required        = 0;
    size_t measured        = 0;
    CHECK(jsonc_object_dump(&required, object, short_buffer, sizeof(short_buffer), 0, false, true, true, true) == JSONC_ERROR_BUFFER_TOO_SMALL);
    CHECK(required > sizeof(short_buffer) - 1);
    CHECK(short_buffer[0] == 'x' && short_buffer[1] == 'x');
    CHECK(jsonc_object_dump(&measured, object, NULL, 0, 0, false, true, true, true) == JSONC_STATUS_OK && measured == required);
    char one_byte[1] = {'x'};
    CHECK(
        jsonc_object_dump(&measured, object, one_byte, sizeof(one_byte), 0, false, true, true, true) == JSONC_ERROR_BUFFER_TOO_SMALL
        && measured == required
    );
    CHECK(one_byte[0] == 'x');
    char zero_capacity[1] = {'x'};
    CHECK(jsonc_object_dump(&measured, object, zero_capacity, 0, 0, false, true, true, true) == JSONC_STATUS_OK && measured == required);
    CHECK(zero_capacity[0] == 'x');

    char empty_comment[1] = {'x'};
    CHECK(
        jsonc_object_get_value_comments_before(&measured, object, empty_comment, sizeof(empty_comment), "text") == JSONC_STATUS_OK && measured == 0
    );
    CHECK(empty_comment[0] == '\0');

    jsonc_array_t array = NULL;
    CHECK(jsonc_create_array(&array) == JSONC_STATUS_OK);
    CHECK(array != NULL);
    equal = false;
    CHECK(jsonc_array_equals(&equal, array, array) == JSONC_STATUS_OK && equal);
    CHECK(jsonc_array_equals(&equal, array, NULL) == JSONC_ERROR_INVALID_ARGUMENT && equal);
    missing = existing;
    CHECK(jsonc_array_get_value(&missing, array, 0) == JSONC_OUT_OF_RANGE && missing == existing);
    CHECK(jsonc_array_get_value(NULL, array, 0) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_array_get_signed(&missing_number, array, 0) == JSONC_OUT_OF_RANGE && missing_number == 17);
    CHECK(jsonc_array_get_string(&text, array, 0) == JSONC_OUT_OF_RANGE && strcmp(text, "unchanged") == 0);
    CHECK(
        jsonc_array_get_string_copy(&string_length, array, 0, short_string, sizeof(short_string)) == JSONC_OUT_OF_RANGE && string_length == 0
        && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(jsonc_array_set_string(array, 0, "x") == JSONC_OUT_OF_RANGE);
    CHECK(jsonc_array_set_comments_before(array, 0, "x") == JSONC_OUT_OF_RANGE);
    CHECK(jsonc_array_remove(array, 0) == JSONC_OUT_OF_RANGE);
    CHECK(jsonc_array_set_signed(array, 0, 3) == JSONC_OUT_OF_RANGE);
    CHECK(jsonc_array_add_any_int(array, "12345") == JSONC_STATUS_OK);
    CHECK(jsonc_array_get_any_int(&string_length, array, NULL, 0, 0) == JSONC_STATUS_OK && string_length == 5);
    CHECK(
        jsonc_array_get_any_int(&string_length, array, short_string, sizeof(short_string), 0) == JSONC_ERROR_BUFFER_TOO_SMALL && string_length == 5
        && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(jsonc_array_remove(array, 0) == JSONC_STATUS_OK);
    jsonc_array_add_bool(array, true);
    CHECK(jsonc_array_get_value(&missing, array, 0) == JSONC_STATUS_OK && missing != NULL);
    jsonc_array_set_comments_before(array, 0, "array first\narray second");
    char joined_array_comments[32] = {0};
    CHECK(
        jsonc_array_get_comments_before(&measured, array, joined_array_comments, sizeof(joined_array_comments), 0) == JSONC_STATUS_OK
        && measured == strlen("array first\narray second") && strcmp(joined_array_comments, "array first\narray second") == 0
    );
    jsonc_array_add_string(array, NULL);
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);
    CHECK(jsonc_array_get_size(&current_size, array) == JSONC_STATUS_OK && current_size == 1);
    char empty_array_comment[1] = {'x'};
    CHECK(jsonc_array_get_comments_after(&measured, array, empty_array_comment, sizeof(empty_array_comment), 0) == JSONC_STATUS_OK && measured == 0);
    CHECK(empty_array_comment[0] == '\0');

    jsonc_value_t variant      = NULL;
    size_t        value_length = 0;
    CHECK(jsonc_parse_content(&variant, "{}", false) == JSONC_STATUS_OK);
    CHECK(variant != NULL);
    string_length = 99;
    CHECK(
        jsonc_value_get_string_copy(&string_length, variant, short_string, sizeof(short_string)) == JSONC_TYPE_ERROR && string_length == 0
        && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(jsonc_create_object(NULL) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(strcmp(jsonc_get_last_error(), "out must not be NULL") == 0);
    CHECK(jsonc_create_array(NULL) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_parse_content(NULL, "null", false) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_parse_content_n(NULL, "null", 4, false) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_parse_content_strict(NULL, "null", false) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_parse_content_n_strict(NULL, "null", 4, false) == JSONC_ERROR_INVALID_ARGUMENT);
    jsonc_value_t unchanged = variant;
    CHECK(jsonc_parse_content(&unchanged, NULL, false) == JSONC_ERROR_INVALID_ARGUMENT && unchanged == variant);
    CHECK(jsonc_parse_content_n(&unchanged, NULL, 0, false) == JSONC_ERROR_INVALID_ARGUMENT && unchanged == variant);
    CHECK(jsonc_parse_content_strict(&unchanged, NULL, false) == JSONC_ERROR_INVALID_ARGUMENT && unchanged == variant);
    CHECK(jsonc_parse_content_n_strict(&unchanged, NULL, 0, false) == JSONC_ERROR_INVALID_ARGUMENT && unchanged == variant);
    CHECK(jsonc_parse_content(&unchanged, "[1,]", false) == JSONC_PARSE_ERROR_TRAILING_COMMA && unchanged == variant);
    CHECK(strstr(jsonc_get_last_error(), "trailing comma") != NULL);
    CHECK(jsonc_parse_content_n(&unchanged, "[1,]", 4, false) == JSONC_PARSE_ERROR_TRAILING_COMMA && unchanged == variant);
    CHECK(jsonc_parse_content_strict(&unchanged, "null x", false) == JSONC_PARSE_ERROR_TRAILING_INPUT && unchanged == variant);
    CHECK(jsonc_parse_content_n_strict(&unchanged, "null x", 6, false) == JSONC_PARSE_ERROR_TRAILING_INPUT && unchanged == variant);
    jsonc_value_t success = NULL;
    CHECK(jsonc_parse_content(&success, "null x", false) == JSONC_STATUS_OK && success != NULL);
    CHECK(strstr(jsonc_get_last_error(), "trailing") != NULL);
    jsonc_free_value(success);
    success = NULL;
    CHECK(jsonc_parse_content_n(&success, "trueX", 4, false) == JSONC_STATUS_OK && success != NULL);
    jsonc_free_value(success);
    success = NULL;
    CHECK(jsonc_parse_content_strict(&success, "null ", false) == JSONC_STATUS_OK && success != NULL);
    jsonc_free_value(success);
    success = NULL;
    CHECK(jsonc_parse_content_n_strict(&success, "trueX", 4, false) == JSONC_STATUS_OK && success != NULL);
    jsonc_free_value(success);
    CHECK(strstr(jsonc_get_last_error(), "trailing") != NULL);
    char sanitized[128] = {0};
    CHECK(jsonc_value_set_comments_before(variant, "bad **// text\nsecond") == JSONC_STATUS_OK);
    CHECK(jsonc_value_dump(&value_length, variant, NULL, 0, 2, false, false, true, true) == JSONC_STATUS_OK);
    CHECK(jsonc_value_dump(&value_length, variant, NULL, 0, 2, false, false, true, false) == JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER);
    CHECK(value_length == 0);
    CHECK(strstr(jsonc_get_last_error(), "'*/'") != NULL);
    CHECK(jsonc_value_dump(&value_length, variant, sanitized, sizeof(sanitized), 2, false, false, true, true) == JSONC_STATUS_OK);
    CHECK(strstr(sanitized, "bad  text") != NULL);
    jsonc_object_set_key_comments_after(object, "text", "bad */ text");
    CHECK(jsonc_object_dump(&measured, object, NULL, 0, -1, false, false, true, true) == JSONC_STATUS_OK);
    CHECK(jsonc_object_dump(&measured, object, NULL, 0, -1, false, false, true, false) == JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER);
    CHECK(jsonc_object_dump(&measured, object, sanitized, sizeof(sanitized), -1, false, false, true, true) == JSONC_STATUS_OK);
    CHECK(strstr(sanitized, "bad  text") != NULL);
    jsonc_array_set_comments_before(array, 0, "bad */ text");
    CHECK(jsonc_array_dump(&measured, array, NULL, 0, -1, false, false, true, true) == JSONC_STATUS_OK);
    CHECK(jsonc_array_dump(&measured, array, NULL, 0, -1, false, false, true, false) == JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER);
    CHECK(jsonc_array_dump(&measured, array, sanitized, sizeof(sanitized), -1, false, false, true, true) == JSONC_STATUS_OK);
    CHECK(strstr(sanitized, "bad  text") != NULL);
    CHECK(jsonc_value_set_comments_before(variant, "bad \x80") == JSONC_STATUS_OK);
    jsonc_clear_last_error();
    CHECK(jsonc_value_dump(&value_length, variant, NULL, 0, 2, false, false, true, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8);
    CHECK(value_length == 0);
    CHECK(strstr(jsonc_get_last_error(), "global before comment") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "invalid UTF-8") != NULL);
    CHECK(jsonc_value_dump(&value_length, variant, NULL, 0, 2, false, true, true, true) == JSONC_STATUS_OK);
    CHECK(jsonc_value_set_comments_before(variant, "first\nsecond") == JSONC_STATUS_OK);
    char joined_variant_comments[16] = {0};
    CHECK(jsonc_value_get_comments_before(&value_length, variant, NULL, 0) == JSONC_STATUS_OK && value_length == strlen("first\nsecond"));
    CHECK(
        jsonc_value_get_comments_before(&value_length, variant, joined_variant_comments, sizeof(joined_variant_comments)) == JSONC_STATUS_OK
        && value_length == strlen("first\nsecond") && strcmp(joined_variant_comments, "first\nsecond") == 0
    );
    char truncated_variant_comments[7] = "xxxxxx";
    CHECK(
        jsonc_value_get_comments_before(&value_length, variant, truncated_variant_comments, sizeof(truncated_variant_comments))
            == JSONC_ERROR_BUFFER_TOO_SMALL
        && value_length == strlen("first\nsecond") && strcmp(truncated_variant_comments, "xxxxxx") == 0
    );
    jsonc_object_t commented_object = NULL;
    CHECK(jsonc_value_as_object(&commented_object, variant) == JSONC_STATUS_OK && commented_object != NULL);
    jsonc_object_set_signed(commented_object, "item", 1);
    jsonc_object_set_key_comments_before(commented_object, "item", "key first\nkey second");
    char joined_key_comments[32] = {0};
    CHECK(
        jsonc_object_get_key_comments_before(&value_length, commented_object, short_string, sizeof(short_string), "item")
            == JSONC_ERROR_BUFFER_TOO_SMALL
        && value_length == strlen("key first\nkey second") && memcmp(short_string, "xxx", sizeof(short_string)) == 0
    );
    CHECK(
        jsonc_object_get_key_comments_before(&value_length, commented_object, joined_key_comments, sizeof(joined_key_comments), "item")
            == JSONC_STATUS_OK
        && value_length == strlen("key first\nkey second") && strcmp(joined_key_comments, "key first\nkey second") == 0
    );
    jsonc_clear_last_error();
    bool converted_bool = true;
    CHECK(jsonc_value_to_bool(&converted_bool, variant) == JSONC_TYPE_ERROR && converted_bool);
    CHECK(strcmp(jsonc_get_last_error(), "get<T>() conversion: expected boolean; actual type is object") == 0);
    int64_t converted_signed = 7;
    CHECK(jsonc_value_to_signed(&converted_signed, variant) == JSONC_TYPE_ERROR && converted_signed == 7);
    CHECK(strcmp(jsonc_get_last_error(), "get<T>() conversion: expected signed 64-bit integer; actual type is object") == 0);
    uint64_t converted_unsigned = 7;
    CHECK(jsonc_value_to_unsigned(&converted_unsigned, variant) == JSONC_TYPE_ERROR && converted_unsigned == 7);
    CHECK(jsonc_value_to_signed(NULL, variant) == JSONC_ERROR_INVALID_ARGUMENT);
    const char* unchanged_string = "unchanged";
    CHECK(jsonc_value_as_string(&unchanged_string, variant) == JSONC_TYPE_ERROR && strcmp(unchanged_string, "unchanged") == 0);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected string; actual type is object") == 0);
    jsonc_array_t unchanged_array = array;
    CHECK(jsonc_value_as_array(&unchanged_array, variant) == JSONC_TYPE_ERROR && unchanged_array == array);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is object") == 0);
    CHECK(jsonc_value_as_object(&commented_object, variant) == JSONC_STATUS_OK && commented_object != NULL);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is object") == 0);

    jsonc_object_set_string(object, "wrong_type", "text");
    jsonc_clear_last_error();
    double wrong_float = 7;
    CHECK(jsonc_object_get_float(&wrong_float, object, "wrong_type") == JSONC_TYPE_ERROR && wrong_float == 7);
    CHECK(strstr(jsonc_get_last_error(), "get<T>() conversion: expected ") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "floating point; actual type is string") != NULL);
    unchanged_object = object;
    CHECK(jsonc_object_get_object(&unchanged_object, object, "wrong_type") == JSONC_TYPE_ERROR && unchanged_object == object);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected object; actual type is string") == 0);
    char wrong_type_output[] = "unchanged";
    CHECK(
        jsonc_object_get_any_number(&value_length, object, wrong_type_output, sizeof(wrong_type_output), "wrong_type") == JSONC_TYPE_ERROR
        && value_length == 0
    );
    CHECK(strcmp(wrong_type_output, "unchanged") == 0);
    CHECK(strstr(jsonc_get_last_error(), "Type must be any number type") != NULL);
    jsonc_array_set_string(array, 0, "text");
    bool wrong_bool = true;
    CHECK(jsonc_array_get_bool(&wrong_bool, array, 0) == JSONC_TYPE_ERROR && wrong_bool);
    CHECK(strcmp(jsonc_get_last_error(), "get<T>() conversion: expected boolean; actual type is string") == 0);
    unchanged_array = array;
    CHECK(jsonc_array_get_array(&unchanged_array, array, 0) == JSONC_TYPE_ERROR && unchanged_array == array);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is string") == 0);
    CHECK(jsonc_array_get_any_int(&value_length, array, wrong_type_output, sizeof(wrong_type_output), 0) == JSONC_TYPE_ERROR && value_length == 0);
    CHECK(strcmp(wrong_type_output, "unchanged") == 0);
    CHECK(strstr(jsonc_get_last_error(), "Type must be any integer type") != NULL);

    jsonc_clear_last_error();
    jsonc_value_t rejected = NULL;
    CHECK(jsonc_parse_content(&rejected, "[1,]", false) == JSONC_PARSE_ERROR_TRAILING_COMMA);
    CHECK(strstr(jsonc_get_last_error(), "trailing comma") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "near \"[1,>>]<<\"") != NULL);
    CHECK(jsonc_parse_content_strict(&rejected, "{\"a\"=1}", false) == JSONC_PARSE_ERROR_EXPECTED_COLON);
    CHECK(strstr(jsonc_get_last_error(), "near \"{\\\"a\\\">>=<<1}\"") != NULL);
    CHECK(jsonc_parse_content(&rejected, "[1,]", false) == JSONC_PARSE_ERROR_TRAILING_COMMA);
    jsonc_value_t trailing = NULL;
    CHECK(jsonc_parse_content(&trailing, "[1,]", true) == JSONC_STATUS_OK);
    CHECK(trailing != NULL);
    CHECK(strstr(jsonc_get_last_error(), "trailing comma") != NULL);
    jsonc_free_value(trailing);
    jsonc_value_t prefix = NULL;
    CHECK(jsonc_parse_content(&prefix, "true trailing", false) == JSONC_STATUS_OK);
    CHECK(prefix != NULL);
    converted_bool = false;
    CHECK(jsonc_value_to_bool(&converted_bool, prefix) == JSONC_STATUS_OK && converted_bool);
    jsonc_free_value(prefix);

    CHECK(jsonc_value_set_comments_before(variant, "// kept") == JSONC_STATUS_OK);
    jsonc_clear_last_error();
    CHECK(jsonc_value_set_comments_before(variant, NULL) == JSONC_STATUS_OK);
    CHECK(strcmp(jsonc_get_last_error(), "") == 0);
    char comments[16] = {0};
    CHECK(jsonc_value_get_comments_before(&value_length, variant, comments, sizeof(comments)) == JSONC_STATUS_OK && value_length == 0);
    CHECK(strcmp(comments, "") == 0);

    jsonc_value_t parent = NULL;
    CHECK(jsonc_parse_content(&parent, "{\"child\":{\"value\":\"old\"}}", false) == JSONC_STATUS_OK);
    CHECK(parent != NULL);
    jsonc_object_t root = NULL;
    CHECK(jsonc_value_as_object(&root, parent) == JSONC_STATUS_OK && root != NULL);
    jsonc_object_t child = NULL;
    CHECK(jsonc_object_get_object(&child, root, "child") == JSONC_STATUS_OK);
    CHECK(jsonc_value_dump(&value_length, parent, NULL, 0, -1, false, true, false, true) == JSONC_STATUS_OK);
    jsonc_object_set_string(child, "value", "new");
    char serialized[128] = {0};
    CHECK(jsonc_value_dump(&value_length, parent, serialized, sizeof(serialized), -1, false, true, false, true) == JSONC_STATUS_OK);
    CHECK(strcmp(serialized, "{\"child\":{\"value\":\"new\"}}") == 0);

    CHECK(jsonc_value_dump(&value_length, parent, NULL, 0, -1, false, true, false, true) == JSONC_STATUS_OK);
    CHECK(jsonc_object_get_type(child, "inserted") == JSONC_VALUE_TYPE_INVALID);
    CHECK(!jsonc_object_value_is_any_int_type(child, "inserted"));
    CHECK(!jsonc_object_value_is_any_float_type(child, "inserted"));
    CHECK(!jsonc_object_value_is_any_number_type(child, "inserted"));
    CHECK(!jsonc_object_contains(child, "inserted"));
    CHECK(jsonc_value_dump(&value_length, parent, serialized, sizeof(serialized), -1, false, true, false, true) == JSONC_STATUS_OK);
    CHECK(strcmp(serialized, "{\"child\":{\"value\":\"new\"}}") == 0);
    CHECK(jsonc_value_dump(&value_length, parent, NULL, 0, -1, false, true, false, true) == JSONC_STATUS_OK);
    jsonc_clear_dump_cache();
    jsonc_free_value(parent);

    jsonc_array_set_string(array, 0, "\xf0\x9f\x98\x80");
    CHECK(jsonc_array_get_type(array, 1) == JSONC_VALUE_TYPE_INVALID);
    CHECK(!jsonc_array_value_is_any_int_type(array, 1));
    CHECK(!jsonc_array_value_is_any_float_type(array, 1));
    CHECK(!jsonc_array_value_is_any_number_type(array, 1));
    char ascii_output[32] = {0};
    CHECK(jsonc_array_dump(&measured, array, ascii_output, sizeof(ascii_output), -1, true, true, false, true) == JSONC_STATUS_OK);
    CHECK(strcmp(ascii_output, "[\"\\ud83d\\ude00\"]") == 0);

    const char* invalid_utf8[] = {"\xf0", "\xe2\x82", "\x80", "\xc0\x80", "\xe2\x28\xa1", "\xed\xa0\x80", "\xf4\x90\x80\x80"};
    for (size_t i = 0; i < sizeof(invalid_utf8) / sizeof(invalid_utf8[0]); ++i) {
        jsonc_array_set_string(array, 0, invalid_utf8[i]);
        char output[] = "unchanged";
        jsonc_clear_last_error();
        CHECK(
            jsonc_array_dump(&measured, array, output, sizeof(output), -1, true, true, false, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8
            && measured == 0
        );
        CHECK(strcmp(output, "unchanged") == 0);
        CHECK(strstr(jsonc_get_last_error(), "invalid UTF-8 in string value at byte offset ") != NULL);
        CHECK(jsonc_array_dump(&measured, array, NULL, 0, -1, true, true, false, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8);
        CHECK(jsonc_array_dump(&measured, array, NULL, 0, -1, false, true, false, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8);
    }
    jsonc_object_set_bool(object, "\xf0", true);
    CHECK(jsonc_object_dump(&measured, object, NULL, 0, -1, true, true, false, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8);
    CHECK(jsonc_object_remove(object, "\xf0") == JSONC_STATUS_OK);
    char long_invalid_key[65];
    for (size_t i = 0; i < sizeof(long_invalid_key) - 1; ++i) { long_invalid_key[i] = (char)0x80; }
    long_invalid_key[sizeof(long_invalid_key) - 1] = '\0';
    jsonc_object_set_signed(object, long_invalid_key, 1);
    CHECK(jsonc_object_dump(&measured, object, NULL, 0, -1, false, true, false, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8);
    CHECK(strstr(jsonc_get_last_error(), "invalid UTF-8 in object key") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "invalid leading byte") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "...") != NULL);
    jsonc_value_t invalid_variant = NULL;
    CHECK(jsonc_parse_content(&invalid_variant, "[{\"value\":\"\xf0\"}]", false) == JSONC_STATUS_OK);
    CHECK(invalid_variant != NULL);
    CHECK(jsonc_value_dump(&value_length, invalid_variant, NULL, 0, -1, true, true, false, true) == JSONC_SERIALIZATION_ERROR_INVALID_UTF8);
    jsonc_free_value(invalid_variant);

    jsonc_clear_last_error();
    CHECK(jsonc_get_last_error()[0] == '\0');
    CHECK(jsonc_parse_content(&rejected, NULL, false) == JSONC_ERROR_INVALID_ARGUMENT);
    CHECK(jsonc_get_last_error()[0] != '\0');
    jsonc_clear_last_error();

    jsonc_free_value(variant);
    jsonc_free_array(array);
    jsonc_free_object(object);
    return 0;
}
