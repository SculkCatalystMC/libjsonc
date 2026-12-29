// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include "roundtrip_properties.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <string_view>

namespace {

std::string value(std::mt19937& random, int depth, bool comments) {
    static constexpr std::array<std::string_view, 17> scalars{
        "null",
        "true",
        "false",
        "0",
        "-0",
        "9223372036854775807",
        "-9223372036854775808",
        "18446744073709551616",
        "1.0",
        "-0.0",
        "1e-300",
        "1e300",
        "0.12345678901234567890123456789",
        R"("text")",
        R"("\u0000\n\"\\")",
        R"("\uD83D\uDE00")",
        "\"\xc3\xa9\""
    };
    const auto kind = random() % (depth == 0 ? 1U : 3U);
    if (kind == 0) { return std::string(scalars[random() % scalars.size()]); }

    const bool  object = kind == 1;
    std::string result = object ? "{" : "[";
    const auto  count  = random() % 4U;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (i != 0) { result += ','; }
        if (comments) { result += "/*before*/"; }
        if (object) { result += "\"key" + std::to_string(i) + "\":"; }
        result += value(random, depth - 1, comments);
        if (comments) { result += "/*after*/"; }
    }
    result += object ? "}" : "]";
    return result;
}

std::size_t count_comments(std::string_view text, std::string_view marker) {
    std::size_t count = 0;
    for (auto pos = text.find(marker); pos != std::string_view::npos; pos = text.find(marker, pos + marker.size())) { ++count; }
    return count;
}

template <typename Json>
void check_comments(std::string_view input) {
    const auto parsed = Json::parse_full(input);
    if (!parsed) { jsonc_test::fail("generated JSONC failed to parse", input); }
    const auto output = parsed->dump(-1);
    if (!output) { jsonc_test::fail("generated JSONC failed to serialize", input); }
    for (auto marker : {"before", "after"}) {
        if (count_comments(input, marker) != count_comments(*output, marker)) { jsonc_test::fail("roundtrip lost or duplicated a comment", input); }
    }
}

} // namespace

int main() {
    constexpr std::uint32_t seed = 0x726f756eU;
    std::mt19937            random(seed);
    jsonc_test::case_seed = seed;
    for (int i = 0; i < 2000; ++i) {
        jsonc_test::case_index = i;
        const bool comments    = (i % 2) != 0;
        const auto input       = value(random, 4, comments);
        if (!sculk::jsonc::ordered_jsonc::validate(input)) {
            std::fprintf(stderr, "Generator failed: seed=%u case=%d\n", seed, i);
            jsonc_test::fail("generated document is invalid", input);
        }
        jsonc_test::check_input(input);
        if (comments) {
            check_comments<sculk::jsonc::ordered_jsonc>(input);
            check_comments<sculk::jsonc::sorted_jsonc>(input);
        }
    }

    jsonc_test::case_index = -1;
    const std::array<std::string_view, 12> cases{
        "",
        "{",
        "[1,]",
        "1e",
        "01",
        R"("\uD800")",
        "null trailing",
        "/* unterminated",
        R"({"key":1,"key":2})",
        "/* header */ [1,2,] // end",
        "1e999999999",
        "1e-999999999"
    };
    for (auto input : cases) { jsonc_test::check_input(input); }
}
