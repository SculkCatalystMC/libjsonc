// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/cjsonc/libjsonc.h>
#include <stdlib.h>

static size_t live_allocations;

static void* JSONC_CALL allocate(size_t size) {
    void* pointer = malloc(size);
    if (pointer != NULL) { ++live_allocations; }
    return pointer;
}

static void JSONC_CALL deallocate(void* pointer) {
    if (pointer != NULL) { --live_allocations; }
    free(pointer);
}

int main(void) {
    jsonc_value_t value = NULL;
    if (jsonc_set_allocator(allocate, deallocate) != JSONC_STATUS_OK) { return 1; }
    if (jsonc_parse_content_strict(&value, "{\"key\":\"a sufficiently long string value\"}", false) != JSONC_STATUS_OK) { return 1; }
    if (live_allocations == 0) { return 1; }
    jsonc_free_value(value);
    jsonc_clear_dump_cache();
    return live_allocations == 0 ? 0 : 1;
}
