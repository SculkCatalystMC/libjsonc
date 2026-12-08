// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include "sculk/cjsonc/jsonc.h"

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
    size_t required        = jsonc_object_dump(object, short_buffer, sizeof(short_buffer), 0, false, true, true);
    CHECK(required > strlen(short_buffer));
    CHECK(short_buffer[sizeof(short_buffer) - 1] == '\0');
    CHECK(jsonc_object_dump(object, NULL, 0, 0, false, true, true) == required);

    char empty_comment[1] = {'x'};
    CHECK(jsonc_object_get_value_comments_before(object, empty_comment, sizeof(empty_comment), "text") == 0);
    CHECK(empty_comment[0] == '\0');

    jsonc_array_t array = jsonc_create_array();
    CHECK(array != NULL);
    jsonc_array_add_bool(array, true);
    jsonc_array_add_string(array, NULL);
    CHECK(strcmp(jsonc_get_last_error(), "value must not be NULL") == 0);
    CHECK(jsonc_array_get_size(array) == 1);
    char empty_array_comment[1] = {'x'};
    CHECK(jsonc_array_get_comments_after(array, empty_array_comment, sizeof(empty_array_comment), 0) == 0);
    CHECK(empty_array_comment[0] == '\0');

    jsonc_variant_t variant = jsonc_parse_content("{}", false);
    CHECK(variant != NULL);
    jsonc_variant_set_comments_before(variant, "// kept");
    jsonc_variant_set_comments_before(variant, NULL);
    CHECK(strcmp(jsonc_get_last_error(), "comments must not be NULL") == 0);
    char comments[16] = {0};
    CHECK(jsonc_variant_get_comments_before(variant, comments, sizeof(comments)) == strlen("// kept"));
    CHECK(strcmp(comments, "// kept") == 0);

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
