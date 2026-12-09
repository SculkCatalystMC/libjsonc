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
#include <sculk/jsonc/jsonc.hpp>

int main() {
    auto        file = std::ifstream("./bin/test.jsonc");
    std::string content{std::istreambuf_iterator<char>(file), {}};
#ifdef JSONC_USE_EXPECTED
    auto res = sculk::jsonc::ordered_json::parse(content, false, true);
    if (!res) {
        std::cerr << res.error().mErrorInfo << '\n';
        return 1;
    }
    auto json              = *res;
    json["new"]->get()     = 3.233;
    json["new_map"]->get() = {
        {"5", 6},
        {"7", 8},
        {"1", 2},
        {"3", 4},
    };
    std::map<int, int> a{};
    json["new_vec"]->get() = sculk::jsonc::jsonc::array({1, 2, 3, 4, 5, 6, 7, 8});
    auto& new_map = json["new_map"]->get();
    auto new_map_items = new_map.items();
    if (!new_map_items) {
        std::cerr << new_map_items.error().mErrorInfo << '\n';
        return 1;
    }
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    std::map<std::string, int> map;
    for (auto& [k, v] : *new_map_items) {
#ifdef JSONC_USE_EXPECTED
        map[k] = *v.template get<int>();
#else
        map[k] = v.template get<int>();
#endif
    }
#else
    std::map<std::string, int> map = json["new_map"]->get();
#endif
    auto vec = *json["new_vec"]->get().get<std::vector<int>>();
    JSONC_PRINTLN("{}", json.dump());
    JSONC_PRINTLN("{}", "map");
    JSONC_PRINTLN("{}", "vec");
    const auto& vec_value = json["new_vec"];
    for (int val : vec_value->get()) { JSONC_PRINTLN("{}", val); }
    for (auto& [k, v] : *new_map_items) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
#ifdef JSONC_USE_EXPECTED
        int mapped_value = *v.template get<int>();
#else
        int mapped_value = v.template get<int>();
#endif
        JSONC_PRINTLN("{}: {}", k, mapped_value);
#else
        JSONC_PRINTLN("{}: {}", k, (int)v);
#endif
    }
    return 0;
#else
    try {
#ifdef JSONC_NO_EXCEPTION
        auto res = sculk::jsonc::ordered_json::parse(content, false, true);
        if (!res) {
            std::cerr << "parse failed\n";
            return 1;
        }
        auto json = *res;
#else
        auto json = sculk::jsonc::ordered_json::parse(content, false, true);
#endif
        json["new_map"] = {
            {"5", 6},
            {"7", 8},
            {"1", 2},
            {"3", 4},
        };
        json["new_vec"] = sculk::jsonc::ordered_json::array({1, 2, 3, 4, 5, 6, 7, 8});
        std::map<std::string, int> map;
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        for (auto& [k, v] : json["new_map"].items()) { map[k] = v.template get<int>(); }
#else
        map = json["new_map"];
#endif
        auto vec = json["new_vec"].get<std::vector<int>>();
        JSONC_PRINTLN("{}", json.dump());
        JSONC_PRINTLN("{}", "map");
        JSONC_PRINTLN("{}", "vec");
        const auto& vec_value = json["new_vec"];
        for (int val : vec_value) { JSONC_PRINTLN("{}", val); }
        for (auto& [k, v] : json["new_map"].items()) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
            JSONC_PRINTLN("{}: {}", k, v->template get<int>());
#else
            JSONC_PRINTLN("{}: {}", k, (int)v);
#endif
        }
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; }
#endif
}