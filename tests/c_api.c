/* Copyright © 2026 SculkCatalystMC. All rights reserved.
 * SPDX-License-Identifier: MPL-2.0
 */

#include <sculk/cjsonc/jsonc.h>

#include <stdio.h>
#include <string.h>

static int check(bool condition, const char* message) {
    if (!condition) { fprintf(stderr, "%s\n", message); }
    return condition ? 0 : 1;
}

int main(void) {
    int failures = 0;
    jsonc_clear_last_error();
    failures += check(jsonc_parse_content(NULL, false) == NULL, "NULL input must fail");
    failures += check(strlen(jsonc_get_last_error()) != 0, "failure must set a diagnostic");

    jsonc_variant_t value = jsonc_parse_content("{\"a\":1,\"b\":2}", false);
    failures += check(value != NULL, "valid input must parse");
    if (value == NULL) { return 1; }
    failures += check(strlen(jsonc_get_last_error()) != 0, "successful parse must preserve the diagnostic");
    jsonc_clear_last_error();
    failures += check(strlen(jsonc_get_last_error()) == 0, "clearing the diagnostic must leave it empty");

    size_t required = jsonc_variant_dump(value, NULL, 0, -1, false, false, true);
    char buffer[5] = {'x', 'x', 'x', 'x', 'x'};
    size_t truncated = jsonc_variant_dump(value, buffer, sizeof(buffer), -1, false, false, true);
    failures += check(required > sizeof(buffer) - 1 && truncated == required, "dump must report full size after truncation");
    failures += check(buffer[sizeof(buffer) - 1] == '\0', "truncated output must be NUL-terminated");

    buffer[0] = 'x';
    failures += check(jsonc_variant_get_comments_before(value, buffer, sizeof(buffer)) == 0 && buffer[0] == '\0',
                      "empty comments must produce an empty string");
    jsonc_object_t object = jsonc_variant_as_object(value);
    failures += check(jsonc_object_remove(object, "a"), "existing object key must be removed");
    failures += check(!jsonc_object_remove(object, "a"), "missing object key must not be reported as removed");
    failures += check(!jsonc_object_set_any_int(object, "b", "invalid"), "invalid integer must fail");
    failures += check(strlen(jsonc_get_last_error()) != 0, "invalid integer must set a diagnostic");
    jsonc_free_type_variant(value);
    return failures == 0 ? 0 : 1;
}
