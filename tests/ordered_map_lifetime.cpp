// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/detail/container.hpp>

#include <cstdio>
#include <utility>

namespace {
struct tracked {
    static inline int alive = 0;

    tracked() { ++alive; }
    tracked(const tracked&) { ++alive; }
    tracked(tracked&&) noexcept { ++alive; }
    tracked& operator=(const tracked&) = default;
    tracked& operator=(tracked&&) = default;
    ~tracked() { --alive; }
};
}

int main() {
    {
        sculk::jsonc::detail::ordered_string_map<tracked> destination;
        destination.try_emplace("destination");
        {
            sculk::jsonc::detail::ordered_string_map<tracked> source;
            source.try_emplace("source");
            destination = std::move(source);
        }
        if (tracked::alive != 1 || !destination.contains("source")) {
            std::fprintf(stderr, "move assignment must destroy the destination's previous value\n");
            return 1;
        }
    }
    if (tracked::alive != 0) {
        std::fprintf(stderr, "all mapped values must be destroyed\n");
        return 1;
    }
    return 0;
}
