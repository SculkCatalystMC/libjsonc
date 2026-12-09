// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace backend_workload {
inline constexpr std::array<std::size_t, 3> sizes{16, 512, 2048};
inline constexpr std::array<std::size_t, 2> key_lengths{8, 128};

inline std::vector<std::string> make_keys(std::size_t count, std::size_t length, char prefix) {
    std::vector<std::string> keys;
    keys.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto  suffix = std::to_string(i);
        std::string key(1, prefix);
        key.append(length - suffix.size() - 1, 'x');
        key += suffix;
        keys.push_back(std::move(key));
    }
    return keys;
}
} // namespace backend_workload
