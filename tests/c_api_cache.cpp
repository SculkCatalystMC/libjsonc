// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/cjsonc/libjsonc.h>

#include <cstdio>
#include <cstring>
#include <thread>

int main() {
    const size_t initial_depth = jsonc_get_max_parse_depth();
    if (jsonc_set_max_parse_depth(1) != JSONC_STATUS_OK) { return 1; }
    bool        setter_ok = true;
    bool        parser_ok = true;
    std::thread setter([&] {
        for (int i = 0; i < 2000; ++i) {
            if (jsonc_set_max_parse_depth(i % 2 == 0 ? 1 : 2) != JSONC_STATUS_OK) { setter_ok = false; }
        }
    });
    std::thread parser([&] {
        for (int i = 0; i < 2000; ++i) {
            jsonc_value_t value  = nullptr;
            const int     status = jsonc_parse_content(&value, "[{}]", false);
            if (status == JSONC_STATUS_OK && value != nullptr) {
                jsonc_free_value(value);
            } else if (status != JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED || std::strstr(jsonc_get_last_error(), "maximum nesting depth") == nullptr) {
                parser_ok = false;
            }
        }
    });
    setter.join();
    parser.join();
    if (jsonc_set_max_parse_depth(initial_depth) != JSONC_STATUS_OK || !setter_ok || !parser_ok) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "concurrent depth configuration or parsing failed\n");
        return 1;
    }

    jsonc_object_t object = nullptr;
    if (jsonc_create_object(&object) != JSONC_STATUS_OK || object == nullptr) { return 1; }
    jsonc_object_set_string(object, "value", "initial value long enough to allocate a serialized string");
    size_t    initial_size   = 0;
    const int initial_status = jsonc_object_dump(&initial_size, object, nullptr, 0, -1, false, true, false, true);

    bool        worker_ok = false;
    std::thread worker([&] {
        jsonc_object_set_string(object, "value", "updated value long enough to allocate a serialized string");
        size_t worker_size = 0;
        worker_ok          = jsonc_object_dump(&worker_size, object, nullptr, 0, -1, false, true, false, true) == JSONC_STATUS_OK;
    });
    worker.join();

    char         output[256]{};
    size_t       updated_size   = 0;
    const int    updated_status = jsonc_object_dump(&updated_size, object, output, sizeof(output), -1, false, true, false, true);
    const bool   success = initial_status == JSONC_STATUS_OK && worker_ok && updated_status == JSONC_STATUS_OK && initial_size > 0 && updated_size > 0
                        && std::strcmp(output, R"({"value":"updated value long enough to allocate a serialized string"})") == 0;
    // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
    if (!success) { std::fprintf(stderr, "cross-thread serialization cache returned a stale result\n"); }
    jsonc_free_object(object);
    return success ? 0 : 1;
}
