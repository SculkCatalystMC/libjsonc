// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include <fstream>
#include <iostream>
#if __has_include(<print>)
#include <print>
#define JSONC_PRINTLN(...) std::println(__VA_ARGS__)
#else
template <typename... Args>
void jsonc_println_fallback(std::string_view, Args&&... args) {
    if constexpr (sizeof...(Args) > 0) {
        ((std::cout << std::forward<Args>(args) << ' '), ...);
        std::cout << '\n';
    } else {
        std::cout << '\n';
    }
}
#define JSONC_PRINTLN(...) jsonc_println_fallback(__VA_ARGS__)
#endif
#include <sculk/jsonc/libjsonc.hpp>

int main() {
    auto        file = std::ifstream("./bin/test.jsonc");
    std::string content{std::istreambuf_iterator<char>(file), {}};
#ifdef JSONC_USE_EXPECTED
    auto res = sculk::jsonc::ordered_json::parse(content, false, true);
    if (!res) {
        std::cerr << res.error().message() << '\n';
        return 1;
    }
    auto json = *res;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): JSON object-key subscript inserts a missing key.
    json["new"]->get() = 3.233;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): JSON object-key subscript inserts a missing key.
    json["new_map"]->get() = {
        {"5", 6},
        {"7", 8},
        {"1", 2},
        {"3", 4},
    };
    std::map<int, int> a{};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): JSON object-key subscript inserts a missing key.
    json["new_vec"]->get() = sculk::jsonc::jsonc::array({1, 2, 3, 4, 5, 6, 7, 8});
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this key was inserted above.
    auto& new_map       = json["new_map"]->get();
    auto  new_map_items = new_map.items();
    if (!new_map_items) {
        std::cerr << new_map_items.error().message() << '\n';
        return 1;
    }
    auto map = new_map.get<std::map<std::string, int>>();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this key was inserted above.
    auto vec = json["new_vec"]->get().get<std::vector<int>>();
    if (!map || !vec) {
        std::cerr << (!map ? map.error().message() : vec.error().message()) << '\n';
        return 1;
    }
    auto rendered = json.dump();
    if (!rendered) {
        std::cerr << rendered.error().message() << '\n';
        return 1;
    }
    JSONC_PRINTLN("{}", *rendered);
    JSONC_PRINTLN("{}", "map");
    JSONC_PRINTLN("{}", "vec");
    for (int val : *vec) { JSONC_PRINTLN("{}", val); }
    for (auto&& [k, v] : *new_map_items) {
        int mapped_value = *v.template get<int>();
        JSONC_PRINTLN("{}: {}", k, mapped_value);
    }
    return 0;
#else
#ifndef JSONC_NO_EXCEPTION
    try {
#endif
#ifdef JSONC_NO_EXCEPTION
        if (!sculk::jsonc::ordered_json::validate(content, false, true)) {
            std::cerr << "parse failed\n";
            return 1;
        }
#endif
        auto json       = sculk::jsonc::ordered_json::parse(content, false, true);
        json["new_map"] = {
            {"5", 6},
            {"7", 8},
            {"1", 2},
            {"3", 4},
        };
        json["new_vec"]                = sculk::jsonc::ordered_json::array({1, 2, 3, 4, 5, 6, 7, 8});
        std::map<std::string, int> map = json["new_map"];
        auto                       vec = json["new_vec"].get<std::vector<int>>();
#ifdef JSONC_NO_EXCEPTION
        if (!json.validate_ascii()) {
            std::cerr << "serialization failed\n";
            return 1;
        }
#endif
        JSONC_PRINTLN("{}", json.dump(-1, true));
        JSONC_PRINTLN("{}", "map");
        JSONC_PRINTLN("{}", "vec");
        const auto& vec_value = json["new_vec"];
        for (int val : vec_value) { JSONC_PRINTLN("{}", val); }
        for (auto&& [k, v] : json["new_map"].items()) { JSONC_PRINTLN("{}: {}", k, v.template get<int>()); }
        return 0;
#ifndef JSONC_NO_EXCEPTION
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; }
#endif
#endif
}