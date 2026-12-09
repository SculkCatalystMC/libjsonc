// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/detail/container.hpp>

#include <cstdio>
#include <string>
#include <utility>

namespace {
struct tracked {
    static inline int alive = 0;
    int               value = 0;

    tracked() { ++alive; }
    explicit tracked(int initial) : value(initial) { ++alive; }
    tracked(const tracked& other) : value(other.value) { ++alive; }
    tracked(tracked&& other) noexcept : value(other.value) { ++alive; }
    tracked& operator=(const tracked&) = default;
    tracked& operator=(tracked&&)      = default;
    ~tracked() { --alive; }
};
} // namespace

int main() {
    using map_type = sculk::jsonc::detail::ordered_string_map<tracked>;
    {
        map_type destination;
        destination.try_emplace("destination");
        {
            map_type source;
            source.try_emplace("source");
            destination = std::move(source);
        }
        if (tracked::alive != 1 || !destination.contains("source")) {
            std::fprintf(stderr, "move assignment must destroy the destination's previous value\n");
            return 1;
        }
    }
    {
        map_type original;
        for (int i = 0; i < 128; ++i) { original.try_emplace(std::to_string(i), i); }
        map_type copied(original);
        copied.find("64")->second.value = 999;
        map_type assigned;
        assigned = original;
        map_type moved(std::move(copied));
        // A moved-from map must remain usable without reassignment.
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        copied.try_emplace("reused", 7);
        if (!original.erase("0") || original.find("64")->second.value != 64 || moved.find("64")->second.value != 999
            || assigned.find("64")->second.value != 64 || copied.find("reused")->second.value != 7 || original.begin()->first != "1"
            || original.rbegin()->first != "127") {
            std::fprintf(stderr, "copy, move, growth and erasure must preserve independent entries\n");
            return 1;
        }
        auto& last = *original.rbegin();
        if (last.first != "127" || last.second.value != 127) {
            std::fprintf(stderr, "entry references must outlive temporary reverse iterators\n");
            return 1;
        }
        auto [key, value] = *original.begin();
        value.value       = 123;
        if (key != "1" || original.find("1")->second.value != 123) {
            std::fprintf(stderr, "copied entry proxies must refer to the original values\n");
            return 1;
        }
    }
    if (tracked::alive != 0) {
        std::fprintf(stderr, "all mapped values must be destroyed\n");
        return 1;
    }
    return 0;
}
