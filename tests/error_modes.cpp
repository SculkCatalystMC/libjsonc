// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/jsonc.hpp>

#include <cstdio>

namespace {
int check(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "%s\n", message); }
    return condition ? 0 : 1;
}

int check_jsonc(const sculk::jsonc::ordered_jsonc& value) {
    int failures = 0;
    const auto rendered = value.dump(-1, false, false);
    const auto first = rendered.find("\"first\"");
    const auto second = rendered.find("\"second\"");
    failures += check(first != std::string::npos && second != std::string::npos && first < second,
                      "JSONC serialization must preserve object order");
    failures += check(rendered.find("key comment") != std::string::npos, "JSONC serialization must preserve comments");
    failures += check(rendered.find("[true,null]") != std::string::npos, "JSONC serialization must preserve nested values");
    return failures;
}
}

int main() {
    using json = sculk::jsonc::ordered_json;
    int failures = 0;
    json::object_type object;
    object["first"] = 1;
    object["second"] = 2;
    failures += check(object.erase("first"), "existing key must be reported as removed");
    failures += check(!object.erase("missing"), "missing key must not be reported as removed");
    failures += check(object.size() == 1 && object.key_index(0) == "second", "removal must preserve remaining order");
    auto copied = object;
    copied["third"] = 3;
    failures += check(object.size() == 1 && copied.key_index(1) == "third", "copied objects must be independent and ordered");
    copied.clear();
    failures += check(copied.empty() && object.size() == 1, "clearing a copy must not affect its source");
    json::object_type unicode;
    unicode["\xc3\xa9"] = 1;
    failures += check(unicode.dump(-1, false, true).find("\xc3\xa9") != std::string::npos,
                      "non-ASCII object keys must remain UTF-8 when ensure_ascii is false");
    failures += check(unicode.dump(0, true, true).find("\\u00e9") != std::string::npos,
                      "non-ASCII object keys must be escaped when ensure_ascii is true");

#ifdef JSONC_NO_EXCEPTION
    auto valid = json::parse("{\"first\":1,\"second\":2}");
    failures += check(valid.has_value(), "valid input must parse");
    if (valid) { failures += check(valid->dump(-1) == "{\"first\":1,\"second\":2}", "serialization must preserve object order"); }
    auto commented = sculk::jsonc::ordered_jsonc::parse("{\n// key comment\n\"first\":1,\"second\":[true,null]}");
    failures += check(commented.has_value(), "valid JSONC input must parse");
    if (commented) { failures += check_jsonc(*commented); }
#else
    auto valid = json::parse("{\"first\":1,\"second\":2}");
    failures += check(valid.dump(-1) == "{\"first\":1,\"second\":2}", "serialization must preserve object order");
    failures += check_jsonc(sculk::jsonc::ordered_jsonc::parse("{\n// key comment\n\"first\":1,\"second\":[true,null]}"));
#endif

#ifdef JSONC_USE_EXPECTED
    auto invalid = json::parse("{");
    failures += check(!invalid, "invalid input must fail");
    if (!invalid) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures += check(invalid.error() == sculk::jsonc::detail::error_code::parse_error, "invalid input must report parse_error");
#else
        failures += check(invalid.error().mErrorCode == sculk::jsonc::detail::error_code::parse_error, "invalid input must report parse_error");
#endif
    }
    auto missing = object.at("missing");
    failures += check(!missing, "missing key must fail");
    if (!missing) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures += check(missing.error() == sculk::jsonc::detail::error_code::key_error, "missing key must report key_error");
#else
        failures += check(missing.error().mErrorCode == sculk::jsonc::detail::error_code::key_error, "missing key must report key_error");
#endif
    }
#elif defined(JSONC_NO_EXCEPTION)
    failures += check(!json::parse("{"), "invalid input must fail");
#else
    bool parse_error = false;
    try { (void)json::parse("{"); }
    catch (const sculk::jsonc::detail::parse_error&) { parse_error = true; }
    failures += check(parse_error, "invalid input must throw parse_error");
    bool key_error = false;
    try { (void)object.at("missing"); }
    catch (const sculk::jsonc::detail::key_error&) { key_error = true; }
    failures += check(key_error, "missing key must throw key_error");
#endif
    return failures == 0 ? 0 : 1;
}
