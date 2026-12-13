// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include "sculk/cjsonc/libjsonc.h"

#include <string.h>

#define CHECK(expression)                                                                                                                            \
    do {                                                                                                                                             \
        if (!(expression)) { return __LINE__; }                                                                                                      \
    } while (0)

int main(void) {
    jsonc_object_t object = jsonc_create_object();
    CHECK(object != NULL);

    jsonc_object_set_string(object, "text", "kept");
    jsonc_object_set_string(object, "text", NULL);
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);
    CHECK(strcmp(jsonc_object_get_string(object, "text"), "kept") == 0);
    jsonc_object_set_string(object, "other", "value");
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);

    char   short_buffer[2] = {'x', 'x'};
    size_t required        = jsonc_object_dump(object, short_buffer, sizeof(short_buffer), 0, false, true, true, true);
    CHECK(required > strlen(short_buffer));
    CHECK(short_buffer[sizeof(short_buffer) - 1] == '\0');
    CHECK(short_buffer[0] == '{');
    CHECK(jsonc_object_dump(object, NULL, 0, 0, false, true, true, true) == required);
    char one_byte[1] = {'x'};
    CHECK(jsonc_object_dump(object, one_byte, sizeof(one_byte), 0, false, true, true, true) == required);
    CHECK(one_byte[0] == '\0');
    char zero_capacity[1] = {'x'};
    CHECK(jsonc_object_dump(object, zero_capacity, 0, 0, false, true, true, true) == required);
    CHECK(zero_capacity[0] == 'x');

    char empty_comment[1] = {'x'};
    CHECK(jsonc_object_get_value_comments_before(object, empty_comment, sizeof(empty_comment), "text") == 0);
    CHECK(empty_comment[0] == '\0');

    jsonc_array_t array = jsonc_create_array();
    CHECK(array != NULL);
    jsonc_array_add_bool(array, true);
    jsonc_array_set_comments_before(array, 0, "array first\narray second");
    char joined_array_comments[32] = {0};
    CHECK(
        jsonc_array_get_comments_before(array, joined_array_comments, sizeof(joined_array_comments), 0) == strlen("array first\narray second")
        && strcmp(joined_array_comments, "array first\narray second") == 0
    );
    jsonc_array_add_string(array, NULL);
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);
    CHECK(jsonc_array_get_size(array) == 1);
    char empty_array_comment[1] = {'x'};
    CHECK(jsonc_array_get_comments_after(array, empty_array_comment, sizeof(empty_array_comment), 0) == 0);
    CHECK(empty_array_comment[0] == '\0');

    jsonc_variant_t variant = jsonc_parse_content("{}", false);
    CHECK(variant != NULL);
    char sanitized[128] = {0};
    jsonc_variant_set_comments_before(variant, "bad **// text\nsecond");
    CHECK(jsonc_variant_dump(variant, NULL, 0, 2, false, false, true, true) != SIZE_MAX);
    CHECK(jsonc_variant_dump(variant, NULL, 0, 2, false, false, true, false) == SIZE_MAX);
    CHECK(strstr(jsonc_get_last_error(), "'*/'") != NULL);
    CHECK(jsonc_variant_dump(variant, sanitized, sizeof(sanitized), 2, false, false, true, true) != SIZE_MAX);
    CHECK(strstr(sanitized, "bad  text") != NULL);
    jsonc_object_set_key_comments_after(object, "text", "bad */ text");
    CHECK(jsonc_object_dump(object, NULL, 0, -1, false, false, true, true) != SIZE_MAX);
    CHECK(jsonc_object_dump(object, NULL, 0, -1, false, false, true, false) == SIZE_MAX);
    CHECK(jsonc_object_dump(object, sanitized, sizeof(sanitized), -1, false, false, true, true) != SIZE_MAX);
    CHECK(strstr(sanitized, "bad  text") != NULL);
    jsonc_array_set_comments_before(array, 0, "bad */ text");
    CHECK(jsonc_array_dump(array, NULL, 0, -1, false, false, true, true) != SIZE_MAX);
    CHECK(jsonc_array_dump(array, NULL, 0, -1, false, false, true, false) == SIZE_MAX);
    CHECK(jsonc_array_dump(array, sanitized, sizeof(sanitized), -1, false, false, true, true) != SIZE_MAX);
    CHECK(strstr(sanitized, "bad  text") != NULL);
    jsonc_variant_set_comments_before(variant, "bad \x80");
    jsonc_clear_last_error();
    CHECK(jsonc_variant_dump(variant, NULL, 0, 2, false, false, true, true) == SIZE_MAX);
    CHECK(strstr(jsonc_get_last_error(), "global before comment") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "invalid UTF-8") != NULL);
    CHECK(jsonc_variant_dump(variant, NULL, 0, 2, false, true, true, true) != SIZE_MAX);
    jsonc_variant_set_comments_before(variant, "first\nsecond");
    char joined_variant_comments[16] = {0};
    CHECK(jsonc_variant_get_comments_before(variant, NULL, 0) == strlen("first\nsecond"));
    CHECK(
        jsonc_variant_get_comments_before(variant, joined_variant_comments, sizeof(joined_variant_comments)) == strlen("first\nsecond")
        && strcmp(joined_variant_comments, "first\nsecond") == 0
    );
    char truncated_variant_comments[7] = {0};
    CHECK(
        jsonc_variant_get_comments_before(variant, truncated_variant_comments, sizeof(truncated_variant_comments)) == strlen("first\nsecond")
        && strcmp(truncated_variant_comments, "first\n") == 0
    );
    jsonc_object_t commented_object = jsonc_variant_as_object(variant);
    jsonc_object_set_signed(commented_object, "item", 1);
    jsonc_object_set_key_comments_before(commented_object, "item", "key first\nkey second");
    char joined_key_comments[32] = {0};
    CHECK(
        jsonc_object_get_key_comments_before(commented_object, joined_key_comments, sizeof(joined_key_comments), "item")
            == strlen("key first\nkey second")
        && strcmp(joined_key_comments, "key first\nkey second") == 0
    );
    jsonc_clear_last_error();
    CHECK(jsonc_variant_to_bool(variant) == false);
    CHECK(strcmp(jsonc_get_last_error(), "get<T>() conversion: expected boolean; actual type is object") == 0);
    CHECK(jsonc_variant_to_signed(variant) == 0);
    CHECK(strcmp(jsonc_get_last_error(), "get<T>() conversion: expected signed 64-bit integer; actual type is object") == 0);
    CHECK(jsonc_variant_as_string(variant) == NULL);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected string; actual type is object") == 0);
    CHECK(jsonc_variant_as_array(variant) == NULL);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is object") == 0);
    CHECK(jsonc_variant_as_object(variant) != NULL);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is object") == 0);

    jsonc_object_set_string(object, "wrong_type", "text");
    jsonc_clear_last_error();
    CHECK(jsonc_object_get_float(object, "wrong_type") == 0);
    CHECK(strstr(jsonc_get_last_error(), "get<T>() conversion: expected ") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "floating point; actual type is string") != NULL);
    CHECK(jsonc_object_get_object(object, "wrong_type") == NULL);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected object; actual type is string") == 0);
    char wrong_type_output[] = "unchanged";
    CHECK(jsonc_object_get_any_number(object, wrong_type_output, sizeof(wrong_type_output), "wrong_type") == SIZE_MAX);
    CHECK(strcmp(wrong_type_output, "unchanged") == 0);
    CHECK(strstr(jsonc_get_last_error(), "Type must be any number type") != NULL);
    jsonc_array_set_string(array, 0, "text");
    CHECK(jsonc_array_get_bool(array, 0) == false);
    CHECK(strcmp(jsonc_get_last_error(), "get<T>() conversion: expected boolean; actual type is string") == 0);
    CHECK(jsonc_array_get_array(array, 0) == NULL);
    CHECK(strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is string") == 0);
    CHECK(jsonc_array_get_any_int(array, wrong_type_output, sizeof(wrong_type_output), 0) == SIZE_MAX);
    CHECK(strcmp(wrong_type_output, "unchanged") == 0);
    CHECK(strstr(jsonc_get_last_error(), "Type must be any integer type") != NULL);

    jsonc_clear_last_error();
    CHECK(jsonc_parse_content("[1,]", false) == NULL);
    CHECK(strstr(jsonc_get_last_error(), "trailing comma") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "near \"[1,>>]<<\"") != NULL);
    CHECK(jsonc_parse_content_strict("{\"a\"=1}", false) == NULL);
    CHECK(strstr(jsonc_get_last_error(), "near \"{\\\"a\\\">>=<<1}\"") != NULL);
    CHECK(jsonc_parse_content("[1,]", false) == NULL);
    jsonc_variant_t trailing = jsonc_parse_content("[1,]", true);
    CHECK(trailing != NULL);
    CHECK(strstr(jsonc_get_last_error(), "trailing comma") != NULL);
    jsonc_free_type_variant(trailing);
    jsonc_variant_t prefix = jsonc_parse_content("true trailing", false);
    CHECK(prefix != NULL);
    CHECK(jsonc_variant_to_bool(prefix));
    jsonc_free_type_variant(prefix);

    jsonc_variant_set_comments_before(variant, "// kept");
    jsonc_clear_last_error();
    jsonc_variant_set_comments_before(variant, NULL);
    CHECK(strcmp(jsonc_get_last_error(), "") == 0);
    char comments[16] = {0};
    CHECK(jsonc_variant_get_comments_before(variant, comments, sizeof(comments)) == 0);
    CHECK(strcmp(comments, "") == 0);

    jsonc_variant_t parent = jsonc_parse_content("{\"child\":{\"value\":\"old\"}}", false);
    CHECK(parent != NULL);
    jsonc_object_t root  = jsonc_variant_as_object(parent);
    jsonc_object_t child = jsonc_object_get_object(root, "child");
    CHECK(jsonc_variant_dump(parent, NULL, 0, -1, false, true, false, true) != SIZE_MAX);
    jsonc_object_set_string(child, "value", "new");
    char serialized[128] = {0};
    CHECK(jsonc_variant_dump(parent, serialized, sizeof(serialized), -1, false, true, false, true) != SIZE_MAX);
    CHECK(strcmp(serialized, "{\"child\":{\"value\":\"new\"}}") == 0);

    CHECK(jsonc_variant_dump(parent, NULL, 0, -1, false, true, false, true) != SIZE_MAX);
    CHECK(jsonc_object_get_type(child, "inserted") == JSONC_VALUE_TYPE_NULL);
    CHECK(jsonc_variant_dump(parent, serialized, sizeof(serialized), -1, false, true, false, true) != SIZE_MAX);
    CHECK(strcmp(serialized, "{\"child\":{\"value\":\"new\",\"inserted\":null}}") == 0);
    CHECK(jsonc_variant_dump(parent, NULL, 0, -1, false, true, false, true) != SIZE_MAX);
    jsonc_clear_dump_cache();
    jsonc_free_type_variant(parent);

    jsonc_array_set_string(array, 0, "\xf0\x9f\x98\x80");
    char ascii_output[32] = {0};
    CHECK(jsonc_array_dump(array, ascii_output, sizeof(ascii_output), -1, true, true, false, true) != SIZE_MAX);
    CHECK(strcmp(ascii_output, "[\"\\ud83d\\ude00\"]") == 0);

    const char* invalid_utf8[] = {"\xf0", "\xe2\x82", "\x80", "\xc0\x80", "\xe2\x28\xa1", "\xed\xa0\x80", "\xf4\x90\x80\x80"};
    for (size_t i = 0; i < sizeof(invalid_utf8) / sizeof(invalid_utf8[0]); ++i) {
        jsonc_array_set_string(array, 0, invalid_utf8[i]);
        char output[] = "unchanged";
        jsonc_clear_last_error();
        CHECK(jsonc_array_dump(array, output, sizeof(output), -1, true, true, false, true) == SIZE_MAX);
        CHECK(strcmp(output, "unchanged") == 0);
        CHECK(strstr(jsonc_get_last_error(), "invalid UTF-8 in string value at byte offset ") != NULL);
        CHECK(jsonc_array_dump(array, NULL, 0, -1, true, true, false, true) == SIZE_MAX);
        CHECK(jsonc_array_dump(array, NULL, 0, -1, false, true, false, true) == SIZE_MAX);
    }
    jsonc_object_set_bool(object, "\xf0", true);
    CHECK(jsonc_object_dump(object, NULL, 0, -1, true, true, false, true) == SIZE_MAX);
    CHECK(jsonc_object_remove(object, "\xf0"));
    char long_invalid_key[65];
    for (size_t i = 0; i < sizeof(long_invalid_key) - 1; ++i) { long_invalid_key[i] = (char)0x80; }
    long_invalid_key[sizeof(long_invalid_key) - 1] = '\0';
    jsonc_object_set_signed(object, long_invalid_key, 1);
    CHECK(jsonc_object_dump(object, NULL, 0, -1, false, true, false, true) == SIZE_MAX);
    CHECK(strstr(jsonc_get_last_error(), "invalid UTF-8 in object key") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "invalid leading byte") != NULL);
    CHECK(strstr(jsonc_get_last_error(), "...") != NULL);
    jsonc_variant_t invalid_variant = jsonc_parse_content("[{\"value\":\"\xf0\"}]", false);
    CHECK(invalid_variant != NULL);
    CHECK(jsonc_variant_dump(invalid_variant, NULL, 0, -1, true, true, false, true) == SIZE_MAX);
    jsonc_free_type_variant(invalid_variant);

    jsonc_clear_last_error();
    CHECK(jsonc_get_last_error()[0] == '\0');
    CHECK(jsonc_parse_content(NULL, false) == NULL);
    CHECK(jsonc_get_last_error()[0] != '\0');
    jsonc_clear_last_error();

    jsonc_free_type_variant(variant);
    jsonc_free_array(array);
    jsonc_free_object(object);
    return 0;
}
