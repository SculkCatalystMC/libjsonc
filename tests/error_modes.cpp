// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/jsonc.hpp>

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string_view>
#include <type_traits>

namespace {

static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::json>);
static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::jsonc>);
static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::ordered_json>);
static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::ordered_jsonc>);

int check(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "%s\n", message); }
    return condition ? 0 : 1;
}

int check_jsonc(const sculk::jsonc::ordered_jsonc& value) {
    int        failures = 0;
    const auto rendered = value.dump(-1, false, false);
    const auto first    = rendered.find("\"first\"");
    const auto second   = rendered.find("\"second\"");
    failures += check(first != std::string::npos && second != std::string::npos && first < second, "JSONC serialization must preserve object order");
    failures += check(rendered.find("key comment") != std::string::npos, "JSONC serialization must preserve comments");
    failures += check(rendered.find("[true,null]") != std::string::npos, "JSONC serialization must preserve nested values");
    return failures;
}

int check_order_conversion() {
    using sculk::jsonc::jsonc;
    using sculk::jsonc::ordered_jsonc;
    ordered_jsonc::object_type object;
    object["key"] = ordered_jsonc::array({1, 2});
    object.add_key_before_comment("key", "before key");
    object.add_key_after_comment("key", "after key");
    const ordered_jsonc source = object;
    jsonc               copied(source);
    jsonc               assigned;
    assigned                  = source;
    ordered_jsonc move_source = source;
    jsonc         moved(std::move(move_source));
    move_source = source;
    jsonc move_assigned;
    move_assigned = std::move(move_source);
    int failures  = 0;
    for (const auto* value : {&copied, &assigned, &moved, &move_assigned}) {
        const auto text  = value->dump(-1, false, false);
        failures        += check(
            text.find("before key") != std::string::npos && text.find("after key") != std::string::npos && text.find("[1,2]") != std::string::npos,
            "ordering conversion must preserve values and key comments"
        );
    }
    return failures;
}

template <typename Json>
int check_parse_depth() {
    int failures = 0;
    for (int kind : {0, 1, 2}) {
        std::string input;
        for (std::size_t i = 0; i < JSONC_MAX_PARSE_DEPTH; ++i) { input += (kind == 1 || (kind == 2 && i % 2 == 0)) ? "{\"a\":" : "["; }
        input += "0";
        for (std::size_t i = JSONC_MAX_PARSE_DEPTH; i > 0; --i) { input += (kind == 1 || (kind == 2 && (i - 1) % 2 == 0)) ? "}" : "]"; }
#ifdef JSONC_NO_EXCEPTION
        failures += check(Json::parse(input).has_value(), "maximum nesting depth must parse");
#else
        (void)Json::parse(input);
#endif
        input.insert(0, kind == 1 ? "{\"a\":" : "[");
        input += kind == 1 ? "}" : "]";
#ifdef JSONC_NO_EXCEPTION
        failures += check(!Json::parse(input), "excessive nesting must fail");
#else
        bool rejected = false;
        try {
            (void)Json::parse(input);
        } catch (const sculk::jsonc::detail::parse_error&) { rejected = true; }
        failures += check(rejected, "excessive nesting must throw parse_error");
#endif
    }
    return failures;
}

template <typename Json>
int check_objects(bool ordered) {
    using sculk::jsonc::value_type;
    int                        failures = 0;
    typename Json::object_type object;
    object["z"]  = 1;
    object["a"]  = true;
    object["m"]  = "value";
    failures    += check(object.size() == 3, "insert must add all keys");
    static_assert(std::is_same_v<decltype((object.begin()->first)), const std::string&>);
    static_assert(std::is_same_v<decltype((object.begin()->second)), Json&>);
    auto& stable_entry    = *object.begin();
    auto* stable_address  = &stable_entry;
    auto  stable_iterator = object.begin();
    ++stable_iterator;
    failures +=
        check(&*object.begin() == stable_address && stable_entry.first == object.key_index(0), "entry references must outlive temporary iterators");
    for (int i = 0; i < 128; ++i) { object["temporary_" + std::to_string(i)] = i; }
    for (int i = 0; i < 128; ++i) { failures += check(object.erase("temporary_" + std::to_string(i)), "temporary entry must be erased"); }
    for (auto& [key, value] : object) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(key)>>);
        static_assert(!std::is_pointer_v<std::remove_reference_t<decltype(value)>>);
        failures += check(!key.empty() && value.type() != sculk::jsonc::value_type::null, "range iteration must expose values rather than pointers");
    }
    const auto& const_object = object;
    for (const auto& [key, value] : const_object) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(key)>>);
        static_assert(std::is_const_v<std::remove_reference_t<decltype(value)>>);
        failures += check(!key.empty() && value.type() != sculk::jsonc::value_type::null, "const iteration must expose const values");
    }
    auto last = object.end();
    --last;
    static_assert(std::is_convertible_v<typename Json::object_type::iterator, typename Json::object_type::const_iterator>);
    auto const_last  = typename Json::object_type::const_iterator{last};
    failures        += check(const_last == last && const_last->first == last->first, "mutable iterators must convert to const iterators");
    auto last_copy   = last;
    --last_copy;
    failures += check(last->first == object.key_index(2) && last_copy->first == object.key_index(1), "copied iterators must advance independently");
    auto reverse_last = object.rend();
    --reverse_last;
    static_assert(std::is_convertible_v<typename Json::object_type::reverse_iterator, typename Json::object_type::const_reverse_iterator>);
    auto const_reverse_last  = typename Json::object_type::const_reverse_iterator{reverse_last};
    failures                += check(
        const_reverse_last == reverse_last && const_reverse_last->first == reverse_last->first,
        "mutable reverse iterators must convert to const iterators"
    );
    failures              += check(reverse_last->first == object.key_index(0), "decrementing reverse end must reach the first entry");
    failures              += check(last->first == object.key_index(2), "decrementing end must reach the last entry");
    failures              += check(object.rbegin()->first == object.key_index(2), "reverse iteration must reach the last entry");
    failures              += check(const_object.crbegin()->first == object.key_index(2), "const reverse iteration must reach the last entry");
    Json converted_source  = {
        {"first",  1},
        {"second", 2}
    };
    std::map<std::string, int> converted  = converted_source;
    failures                             += check(
        converted.size() == 2 && converted.at("first") == 1 && converted.at("second") == 2,
        "conversion to std::map must be backend-independent"
    );
    auto verify_items = [&](auto& entries) {
        std::size_t count = 0;
        for (auto& [key, value] : entries) {
            static_assert(std::is_const_v<std::remove_reference_t<decltype(key)>>);
            static_assert(!std::is_pointer_v<std::remove_reference_t<decltype(value)>>);
            if (key == "first") { value = 7; }
            ++count;
        }
        failures += check(count == 2, "items must expose both entries");
    };
#ifdef JSONC_USE_EXPECTED
    auto entries  = converted_source.items();
    failures     += check(entries.has_value(), "object items must succeed");
    if (entries) { verify_items(*entries); }
#else
    auto entries = converted_source.items();
    verify_items(entries);
#endif
    const std::map<std::string, int> updated  = converted_source;
    failures                                 += check(updated.at("first") == 7, "items must expose mutable values");
    const Json& const_source                  = converted_source;
#ifdef JSONC_USE_EXPECTED
    auto const_entries  = const_source.items();
    failures           += check(const_entries.has_value(), "const object items must succeed");
    if (const_entries) {
        for (const auto& [key, value] : *const_entries) {
            static_assert(std::is_const_v<std::remove_reference_t<decltype(value)>>);
            failures += check(!key.empty(), "const items must expose entries");
        }
    }
#else
    for (const auto& [key, value] : const_source.items()) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(value)>>);
        failures += check(!key.empty(), "const items must expose entries");
    }
#endif
    auto value_last = converted_source.end();
    --value_last;
    failures    += check(value_last->type() == value_type::number_integer_signed, "value iterator must support decrement");
    failures    += check(object.key_index(0) == (ordered ? "z" : "a"), "first key must follow the configured order");
    failures    += check(object.key_index(1) == (ordered ? "a" : "m"), "second key must follow the configured order");
    failures    += check(object.contains("a", value_type::boolean), "typed lookup must match an existing value");
    failures    += check(!object.contains("a", value_type::string), "typed lookup must reject a different type");
    failures    += check(!object.contains("missing", value_type::boolean), "typed lookup must reject a missing key");
    object["a"]  = false;
    failures    += check(object.size() == 3 && object.key_index(ordered ? 1 : 0) == "a", "updating a key must not move or duplicate it");
    typename Json::object_type same;
    same["m"]  = "value";
    same["a"]  = false;
    same["z"]  = 1;
    failures  += check(object == same, "object equality must not depend on insertion order");
    failures  += check(object == Json(same), "object-to-value equality must not depend on insertion order");
    same["z"]  = 8;
    failures  += check(!(object == same), "objects with different values must not compare equal");
    if constexpr (requires(typename Json::object_type& obj) { obj.add_key_before_comment("a", "note"); }) {
        failures            += check(object.add_key_before_comment("a", "note"), "existing keys must accept comments");
        failures            += check(!object.add_key_before_comment("missing", "note"), "missing keys must reject comments");
        failures            += check(object.has_key_before_comments("a"), "added key comment must be available");
        failures            += check(object.dump(-1, false, false).find("note") != std::string::npos, "serialization must retain key comments");
        failures            += check(object.add_key_after_comment("a", "after first"), "existing keys must accept after comments");
        failures            += check(object.add_key_after_comment("a", "after second"), "existing keys must accept multiple after comments");
        const auto rendered  = object.dump(2, false, false);
        failures            += check(
            rendered.find("after first") != std::string::npos && rendered.find("after second") != std::string::npos,
            "serialization must retain multiple key after comments"
        );
        typename Json::object_type comment_source;
        comment_source["a"]       = false;
        comment_source["missing"] = 0;
        comment_source["a"].before_comments().push_back("value note");
        failures += check(comment_source.add_key_after_comment("a", "key note"), "source key comment must be added");
        failures += check(comment_source.add_key_before_comment("missing", "missing note"), "missing key comment must be added to source");
        object.merge_comments(comment_source);
        object.move_comments_to_before();
        const auto merged_comments  = object.dump(-1, false, false);
        failures                   += check(
            merged_comments.find("key note") != std::string::npos && merged_comments.find("value note") != std::string::npos,
            "merging and moving comments must preserve comments on existing keys"
        );
        failures += check(
            !object.contains("missing") && merged_comments.find("missing note") == std::string::npos,
            "merging comments must not add missing keys"
        );
    }
    auto copy   = object;
    failures   += check(copy.erase("a") && !copy.contains("a") && object.contains("a"), "copy and erase must be independent");
    copy["a"]   = true;
    failures   += check(copy.key_index(ordered ? 2 : 0) == "a", "reinsertion must follow the configured order");
    copy        = copy;
    failures   += check(copy.size() == 3 && copy.contains("z"), "self-assignment must preserve entries");
    auto moved  = std::move(copy);
    failures   += check(moved.size() == 3 && moved.contains("a") && moved.contains("z"), "moving an object must preserve entries");
    moved.clear();
    failures += check(moved.empty() && object.size() == 3, "clearing a moved copy must not affect its source");
    failures += check(object.at("new", Json(42)).type() == value_type::number_integer_signed, "fallback lookup must insert the supplied value");
    failures += check(object.contains("new") && object.at("new", Json(7)).dump(-1) == "42", "fallback lookup must preserve an existing value");

    typename Json::object_type many;
    for (int i = 0; i < 256; ++i) { many[std::to_string(i)] = i; }
    for (int i = 0; i < 256; i += 2) { failures += check(many.erase(std::to_string(i)), "existing key must be erased"); }
    for (int i = 0; i < 256; ++i) {
        failures += check(many.contains(std::to_string(i)) == (i % 2 != 0), "lookup must remain correct after repeated insertions and erasures");
    }

#ifdef JSONC_NO_EXCEPTION
    auto parsed  = Json::parse(R"({"z":1,"a":[true,null],"m":{"x":"v"}})");
    failures    += check(!Json::parse("{"), "invalid input must fail for each value type");
    failures    += check(parsed.has_value(), "valid nested object must parse");
    if (parsed) {
        failures += check(
            parsed->dump(-1, false, true) == (ordered ? R"({"z":1,"a":[true,null],"m":{"x":"v"}})" : R"({"a":[true,null],"m":{"x":"v"},"z":1})"),
            "nested serialization must follow the configured order"
        );
    }
#else
    auto parsed  = Json::parse(R"({"z":1,"a":[true,null],"m":{"x":"v"}})");
    bool invalid = false;
    try {
        (void)Json::parse("{");
    } catch (const sculk::jsonc::detail::parse_error&) { invalid = true; }
    failures += check(invalid, "invalid input must throw for each value type");
    failures += check(
        parsed.dump(-1, false, true) == (ordered ? R"({"z":1,"a":[true,null],"m":{"x":"v"}})" : R"({"a":[true,null],"m":{"x":"v"},"z":1})"),
        "nested serialization must follow the configured order"
    );
#endif
    return failures;
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <typename Json>
void trigger_abort(std::string_view test) {
    if (test == "key") {
        typename Json::object_type object;
        (void)object.at("missing");
    } else if (test == "type") {
        Json value = "text";
        (void)value.template get<int>();
    } else if (test == "range") {
        Json value = Json::array({1});
        (void)value.at(std::size_t{2});
    }
}
#endif

template <typename Json>
int check_error_paths() {
    int                        failures = 0;
    typename Json::object_type object;
    Json                       scalar = "text";
    Json                       array  = Json::array({1});
#ifdef JSONC_USE_EXPECTED
    auto key   = object.at("missing");
    auto type  = scalar.template get<int>();
    auto range = array.at(std::size_t{2});
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
    auto code = [](const auto& error) { return error; };
#else
    auto code = [](const auto& error) { return error.mErrorCode; };
#endif
    failures += check(!key && code(key.error()) == sculk::jsonc::detail::error_code::key_error, "missing key must report key_error");
    failures += check(!type && code(type.error()) == sculk::jsonc::detail::error_code::type_error, "type mismatch must report type_error");
    failures += check(!range && code(range.error()) == sculk::jsonc::detail::error_code::out_of_range, "bad index must report out_of_range");
#elif !defined(JSONC_NO_EXCEPTION)
    bool key = false, type = false, range = false;
    try {
        (void)object.at("missing");
    } catch (const sculk::jsonc::detail::key_error&) { key = true; }
    try {
        (void)scalar.template get<int>();
    } catch (const sculk::jsonc::detail::type_error&) { type = true; }
    try {
        (void)array.at(std::size_t{2});
    } catch (const sculk::jsonc::detail::out_of_range&) { range = true; }
    failures += check(key, "missing key must throw key_error");
    failures += check(type, "type mismatch must throw type_error");
    failures += check(range, "bad index must throw out_of_range");
#endif
    return failures;
}
} // namespace

int main(int argc, char** argv) {
#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
    if (argc == 2) {
        std::signal(SIGABRT, [](int) { std::_Exit(86); });
        const std::string_view     test      = argv[1];
        constexpr std::string_view prefix    = "--abort-";
        const auto                 separator = test.find('-', prefix.size());
        if (!test.starts_with(prefix) || separator == std::string_view::npos) { return 1; }
        const auto value_type = test.substr(prefix.size(), separator - prefix.size());
        const auto error      = test.substr(separator + 1);
        if (value_type == "ordered_json") {
            trigger_abort<sculk::jsonc::ordered_json>(error);
        } else if (value_type == "json") {
            trigger_abort<sculk::jsonc::json>(error);
        } else if (value_type == "ordered_jsonc") {
            trigger_abort<sculk::jsonc::ordered_jsonc>(error);
        } else if (value_type == "jsonc") {
            trigger_abort<sculk::jsonc::jsonc>(error);
        }
        return 1;
    }
#else
    (void)argc;
    (void)argv;
#endif
    using json               = sculk::jsonc::ordered_json;
    int         failures     = 0;
    long double float_value  = 0;
    failures                += check(
        sculk::jsonc::detail::parse_float_compat("-12.5", float_value) && float_value == -12.5L,
        "floating-point conversion must update its output"
    );
    failures += check(
        sculk::jsonc::detail::parse_float_compat("1.25e2", float_value) && float_value == 125.0L,
        "floating-point conversion must support exponents"
    );
    failures += check(!sculk::jsonc::detail::parse_float_compat("", float_value), "empty floating-point input must fail");
    failures += check(!sculk::jsonc::detail::parse_float_compat("1.25x", float_value), "trailing floating-point input must fail");
    failures += check(!sculk::jsonc::detail::parse_float_compat("1e99999", float_value), "out-of-range floating-point input must fail");
    failures += check_objects<sculk::jsonc::ordered_json>(true);
    failures += check_objects<sculk::jsonc::json>(false);
    failures += check_objects<sculk::jsonc::ordered_jsonc>(true);
    failures += check_objects<sculk::jsonc::jsonc>(false);
    failures += check_order_conversion();
    failures += check_parse_depth<sculk::jsonc::ordered_json>();
    failures += check_parse_depth<sculk::jsonc::ordered_jsonc>();
    failures += check_error_paths<sculk::jsonc::ordered_json>();
    failures += check_error_paths<sculk::jsonc::json>();
    failures += check_error_paths<sculk::jsonc::ordered_jsonc>();
    failures += check_error_paths<sculk::jsonc::jsonc>();
    json::object_type object;
    object["first"]   = 1;
    object["second"]  = 2;
    failures         += check(object.erase("first"), "existing key must be reported as removed");
    failures         += check(!object.erase("missing"), "missing key must not be reported as removed");
    failures         += check(object.size() == 1 && object.key_index(0) == "second", "removal must preserve remaining order");
    auto copied       = object;
    copied["third"]   = 3;
    failures         += check(object.size() == 1 && copied.key_index(1) == "third", "copied objects must be independent and ordered");
    copied.clear();
    failures += check(copied.empty() && object.size() == 1, "clearing a copy must not affect its source");
    json::object_type unicode;
    unicode["\xc3\xa9"]  = 1;
    failures            += check(
        unicode.dump(-1, false, true).find("\xc3\xa9") != std::string::npos,
        "non-ASCII object keys must remain UTF-8 when ensure_ascii is false"
    );
    failures +=
        check(unicode.dump(0, true, true).find("\\u00e9") != std::string::npos, "non-ASCII object keys must be escaped when ensure_ascii is true");

#ifdef JSONC_NO_EXCEPTION
    auto valid  = json::parse(R"({"first":1,"second":2})");
    failures   += check(valid.has_value(), "valid input must parse");
    if (valid) { failures += check(valid->dump(-1) == R"({"first":1,"second":2})", "serialization must preserve object order"); }
    auto commented  = sculk::jsonc::ordered_jsonc::parse("{\n// key comment\n\"first\":1,\"second\":[true,null]}");
    failures       += check(commented.has_value(), "valid JSONC input must parse");
    if (commented) { failures += check_jsonc(*commented); }
#else
    auto valid  = json::parse(R"({"first":1,"second":2})");
    failures   += check(valid.dump(-1) == R"({"first":1,"second":2})", "serialization must preserve object order");
    failures   += check_jsonc(sculk::jsonc::ordered_jsonc::parse("{\n// key comment\n\"first\":1,\"second\":[true,null]}"));
#endif

#ifdef JSONC_USE_EXPECTED
    auto invalid  = json::parse("{");
    failures     += check(!invalid, "invalid input must fail");
    if (!invalid) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures += check(invalid.error() == sculk::jsonc::detail::error_code::parse_error, "invalid input must report parse_error");
#else
        failures += check(invalid.error().mErrorCode == sculk::jsonc::detail::error_code::parse_error, "invalid input must report parse_error");
#endif
    }
    auto missing  = object.at("missing");
    failures     += check(!missing, "missing key must fail");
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
    struct unwind_guard {
        bool& destroyed;
        ~unwind_guard() { destroyed = true; }
    };
    bool unwound     = false;
    bool parse_error = false;
    try {
        unwind_guard guard{unwound};
        (void)json::parse("{");
    } catch (const sculk::jsonc::detail::parse_error&) { parse_error = true; }
    failures       += check(parse_error, "invalid input must throw parse_error");
    failures       += check(unwound, "exceptions must unwind local objects");
    bool key_error  = false;
    try {
        (void)object.at("missing");
    } catch (const sculk::jsonc::detail::key_error&) { key_error = true; }
    failures += check(key_error, "missing key must throw key_error");
#endif
    return failures == 0 ? 0 : 1;
}
