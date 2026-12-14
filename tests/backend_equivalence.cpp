// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

int main() {
    using json = sculk::jsonc::ordered_jsonc;
    std::array<json::object_type, 3> objects;
    std::vector<std::string>         keys{"", "a", "z", "\xc3\xa9", std::string("nul\0key", 7)};
    for (int i = 0; i < 64; ++i) { keys.push_back("key_" + std::to_string(i)); }

    std::uint32_t state = 0x12345678U;
    auto          next  = [&state]() {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        return state;
    };

    for (int step = 0; step < 600; ++step) {
        const auto  first  = next() % objects.size();
        const auto  second = next() % objects.size();
        const auto& key    = keys.at(next() % keys.size());
        auto&       object = objects.at(first);
        switch (next() % 9U) {
        case 0:
        case 1:
            object.at(key, json{}) = step;
            break;
        case 2:
            std::cout << "erase:" << object.erase(key) << '\n';
            break;
        case 3:
            std::cout << "contains:" << object.contains(key) << '\n';
            break;
        case 4:
            object = objects.at(second);
            break;
        case 5:
            if (first != second) { object = std::move(objects.at(second)); }
            break;
        case 6:
            object.at(key, json{}) = json::array({step, true, nullptr});
            break;
        case 7:
            std::cout << "comment:" << object.add_key_before_comment(key, "key comment") << '\n';
            break;
        case 8:
            object.at(key, json(step)) = step;
            break;
        default:
            std::abort();
        }

        for (const auto& current : objects) {
            std::cout << current.dump(-1, false, false) << '\n';
            for (const auto& entry : std::views::reverse(current)) { std::cout << json(entry.first).dump(-1) << '\n'; }
            std::cout << "end\n";
        }
    }
}
