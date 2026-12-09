// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/cjsonc/jsonc.h>

#include <cstdio>
#include <cstring>
#include <thread>

int main() {
    jsonc_object_t object = jsonc_create_object();
    if (object == nullptr) { return 1; }
    jsonc_object_set_string(object, "value", "initial value long enough to allocate a serialized string");
    const size_t initial_size = jsonc_object_dump(object, nullptr, 0, -1, false, true, false);

    bool        worker_ok = false;
    std::thread worker([&] {
        jsonc_object_set_string(object, "value", "updated value long enough to allocate a serialized string");
        worker_ok = jsonc_object_dump(object, nullptr, 0, -1, false, true, false) != SIZE_MAX;
    });
    worker.join();

    char         output[256]{};
    const size_t updated_size = jsonc_object_dump(object, output, sizeof(output), -1, false, true, false);
    const bool   success      = initial_size != SIZE_MAX && worker_ok && updated_size != SIZE_MAX
                             && std::strcmp(output, R"({"value":"updated value long enough to allocate a serialized string"})") == 0;
    if (!success) { std::fprintf(stderr, "cross-thread serialization cache returned a stale result\n"); }
    jsonc_free_object(object);
    return success ? 0 : 1;
}
