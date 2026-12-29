// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <sculk/jsonc/libjsonc.hpp>

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace jsonc_test {

inline int          case_index = -1;
inline unsigned int case_seed  = 0;

[[noreturn]] inline void fail(const char* property, std::string_view input) {
    if (case_index >= 0) { std::fprintf(stderr, "Seed: %u; case: %d\n", case_seed, case_index); }
    std::fprintf(stderr, "Property failed: %s\nInput (%zu bytes, hexadecimal): ", property, input.size());
    for (char byte : input) { std::fprintf(stderr, "%02x", static_cast<unsigned int>(static_cast<unsigned char>(byte))); }
    std::fputc('\n', stderr);
    std::abort();
}

template <typename Json>
bool same_value(const Json& lhs, const Json& rhs) {
    if (lhs == rhs) { return true; }
    if (lhs.is_number() && rhs.is_number()) {
        const auto first  = lhs.dump(-1, false, true);
        const auto second = rhs.dump(-1, false, true);
        const auto equal  = first && second && sculk::jsonc::detail::same_decimal_value(*first, *second);
        if (!equal) {
            std::fprintf(
                stderr,
                "Numeric mismatch: %s (%.*s, high_precision=%d) != %s (%.*s, high_precision=%d)\n",
                first ? first->c_str() : "<serialization failed>",
                static_cast<int>(lhs.type_name().size()),
                lhs.type_name().data(),
                lhs.is_high_precision_number(),
                second ? second->c_str() : "<serialization failed>",
                static_cast<int>(rhs.type_name().size()),
                rhs.type_name().data(),
                rhs.is_high_precision_number()
            );
        }
        return equal;
    }
    if (lhs.is_array() && rhs.is_array()) {
        const auto& first  = lhs.template as<typename Json::array_type>()->get();
        const auto& second = rhs.template as<typename Json::array_type>()->get();
        if (first.size() != second.size()) { return false; }
        auto it = second.begin();
        for (const auto& item : first) {
            if (!same_value(item, *it++)) { return false; }
        }
        return true;
    }
    if (lhs.is_object() && rhs.is_object()) {
        const auto& first  = lhs.template as<typename Json::object_type>()->get();
        const auto& second = rhs.template as<typename Json::object_type>()->get();
        if (first.size() != second.size()) { return false; }
        auto it = second.begin();
        for (const auto& [key, item] : first) {
            if (key != it->first || !same_value(item, it->second)) { return false; }
            ++it;
        }
        return true;
    }
    return false;
}

template <typename Json>
void check_roundtrip(std::string_view input, bool trailing_comma, bool ignore_comments, bool keep_precision) {
    auto parsed = Json::parse_full(input, trailing_comma, ignore_comments, keep_precision);
    if (Json::validate(input, trailing_comma, ignore_comments, keep_precision) != parsed.has_value()) {
        fail("validate and parse_full disagree", input);
    }
    if (!parsed) { return; }

    auto output = parsed->dump(-1, false, false);
    if (!output) {
        // Parsing permits arbitrary bytes in strings; serialization checks UTF-8.
        if (output.error().error_code() == sculk::jsonc::serialization_error_code::invalid_utf8) { return; }
        fail("parsed value cannot be serialized", input);
    }
    auto reparsed = Json::parse_full(*output, false, false, keep_precision);
    if (!reparsed) { fail("serialized value cannot be parsed", input); }
    if (!same_value(*parsed, *reparsed)) {
        std::fprintf(stderr, "Options: trailing_comma=%d, ignore_comments=%d, keep_precision=%d\n", trailing_comma, ignore_comments, keep_precision);
        fail("roundtrip changed the value", input);
    }
    auto second = reparsed->dump(-1, false, false);
    if (!second) { fail("reparsed value cannot be serialized", input); }
    auto normalized = Json::parse_full(*second, false, false, keep_precision);
    if (!normalized || !same_value(*reparsed, *normalized)) {
        std::fprintf(stderr, "Options: trailing_comma=0, ignore_comments=0, keep_precision=%d\n", keep_precision);
        fail("second roundtrip changed the value", input);
    }
    auto third = normalized->dump(-1, false, false);
    if (!third || *second != *third) { fail("serialization is not stable after normalization", input); }
}

template <typename Json>
void check_options(std::string_view input) {
    for (bool trailing_comma : {false, true}) {
        for (bool ignore_comments : {false, true}) {
            for (bool keep_precision : {false, true}) { check_roundtrip<Json>(input, trailing_comma, ignore_comments, keep_precision); }
        }
    }
}

inline void check_input(std::string_view input) {
    check_options<sculk::jsonc::ordered_json>(input);
    check_options<sculk::jsonc::sorted_json>(input);
    check_options<sculk::jsonc::ordered_jsonc>(input);
    check_options<sculk::jsonc::sorted_jsonc>(input);
}

} // namespace jsonc_test
