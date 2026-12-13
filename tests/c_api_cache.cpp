// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/cjsonc/libjsonc.h>

#include <cstdio>
#include <cstring>
#include <thread>

int main() {
    const size_t initial_depth = jsonc_get_max_parse_depth();
    if (!jsonc_set_max_parse_depth(1)) { return 1; }
    bool        setter_ok = true;
    bool        parser_ok = true;
    std::thread setter([&] {
        for (int i = 0; i < 2000; ++i) {
            if (!jsonc_set_max_parse_depth(i % 2 == 0 ? 1 : 2)) { setter_ok = false; }
        }
    });
    std::thread parser([&] {
        for (int i = 0; i < 2000; ++i) {
            auto value = jsonc_parse_content("[{}]", false);
            if (value != nullptr) {
                jsonc_free_type_variant(value);
            } else if (std::strstr(jsonc_get_last_error(), "maximum nesting depth") == nullptr) {
                parser_ok = false;
            }
        }
    });
    setter.join();
    parser.join();
    if (!jsonc_set_max_parse_depth(initial_depth) || !setter_ok || !parser_ok) {
        std::fprintf(stderr, "concurrent depth configuration or parsing failed\n");
        return 1;
    }

    jsonc_object_t object = jsonc_create_object();
    if (object == nullptr) { return 1; }
    jsonc_object_set_string(object, "value", "initial value long enough to allocate a serialized string");
    const size_t initial_size = jsonc_object_dump(object, nullptr, 0, -1, false, true, false, true);

    bool        worker_ok = false;
    std::thread worker([&] {
        jsonc_object_set_string(object, "value", "updated value long enough to allocate a serialized string");
        worker_ok = jsonc_object_dump(object, nullptr, 0, -1, false, true, false, true) != SIZE_MAX;
    });
    worker.join();

    char         output[256]{};
    const size_t updated_size = jsonc_object_dump(object, output, sizeof(output), -1, false, true, false, true);
    const bool   success      = initial_size != SIZE_MAX && worker_ok && updated_size != SIZE_MAX
                             && std::strcmp(output, R"({"value":"updated value long enough to allocate a serialized string"})") == 0;
    if (!success) { std::fprintf(stderr, "cross-thread serialization cache returned a stale result\n"); }
    jsonc_free_object(object);
    return success ? 0 : 1;
}
