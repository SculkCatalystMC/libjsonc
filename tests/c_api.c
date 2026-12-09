/* Copyright © 2026 SculkCatalystMC. All rights reserved.
 * SPDX-License-Identifier: MPL-2.0
 */

#include <sculk/cjsonc/jsonc.h>

#include <stdio.h>
#include <string.h>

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

int main(void) {
    int failures = 0;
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

    jsonc_variant_t value  = jsonc_parse_content("{\"a\":1,\"b\":2}", false);
    failures              += check(value != NULL, "valid input must parse");
    if (value == NULL) { return 1; }
    failures += check(strlen(jsonc_get_last_error()) != 0, "successful parse must preserve the diagnostic");
    jsonc_clear_last_error();
    failures += check(strlen(jsonc_get_last_error()) == 0, "clearing the diagnostic must leave it empty");

    size_t required   = jsonc_variant_dump(value, NULL, 0, -1, false, false, true);
    char   buffer[5]  = {'x', 'x', 'x', 'x', 'x'};
    size_t truncated  = jsonc_variant_dump(value, buffer, sizeof(buffer), -1, false, false, true);
    failures         += check(required > sizeof(buffer) - 1 && truncated == required, "dump must report full size after truncation");
    failures         += check(buffer[sizeof(buffer) - 1] == '\0', "truncated output must be NUL-terminated");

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

    failures += check(!jsonc_object_set_any_int(object, "b", "invalid"), "invalid integer must fail");
    failures += check(strlen(jsonc_get_last_error()) != 0, "invalid integer must set a diagnostic");
    jsonc_free_type_variant(value);
    return failures == 0 ? 0 : 1;
}
