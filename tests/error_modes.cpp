// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include <clocale>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#if defined(JSONC_TEST_AUTO_NO_EXCEPTIONS) && (!defined(JSONC_NO_EXCEPTION) || defined(JSONC_USE_EXPECTED))
#error Automatic exception detection must select the optional mode.
#endif
#if defined(JSONC_TEST_DEFAULT_EXCEPTIONS) && (defined(JSONC_NO_EXCEPTION) || defined(JSONC_USE_EXPECTED))
#error Exceptions-enabled builds must default to exception mode.
#endif

int  check_numeric_conversions();
void trigger_numeric_abort(std::string_view probe);

#ifndef JSONC_NO_EXCEPTION
namespace {
bool fail_next_allocation = false;
}

void* operator new(std::size_t size) {
    if (fail_next_allocation) { throw std::bad_alloc(); }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) { return memory; }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
#endif

#if defined(JSONC_TEST_EXPECTED_EXCEPTIONS) && defined(_MSC_VER)
bool fail_allocation_during(void (*operation)(void*), void* context);
#endif

namespace {

static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::json>);
static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::sorted_jsonc>);
static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::ordered_json>);
static_assert(std::is_nothrow_default_constructible_v<sculk::jsonc::ordered_jsonc>);
static_assert(std::is_same_v<sculk::jsonc::json, sculk::jsonc::ordered_json>);
static_assert(std::is_same_v<sculk::jsonc::jsonc, sculk::jsonc::ordered_jsonc>);
static_assert(std::is_same_v<sculk::jsonc::ordered_jsonc, sculk::jsonc::basic_ordered_jsonc<>>);
static_assert(std::is_same_v<sculk::jsonc::pmr::ordered_jsonc, sculk::jsonc::basic_ordered_jsonc<sculk::jsonc::pmr::allocator_type>>);
static_assert(std::is_same_v<sculk::jsonc::pmr::sorted_jsonc, sculk::jsonc::basic_sorted_jsonc<sculk::jsonc::pmr::allocator_type>>);
static_assert(!std::is_same_v<sculk::jsonc::sorted_jsonc, sculk::jsonc::ordered_jsonc>);
static_assert(!std::is_constructible_v<sculk::jsonc::detail::basic_big_integer, std::string_view>);
static_assert(!std::is_constructible_v<sculk::jsonc::detail::basic_high_precision_float, std::string_view>);
static_assert(noexcept(std::declval<const sculk::jsonc::json&>().is_valueless()));

#if defined(JSONC_TEST_EXPECT_FLOAT_FROM_CHARS)
static_assert(sculk::jsonc::detail::has_float_from_chars<float>);
static_assert(sculk::jsonc::detail::has_float_from_chars<double>);
#elif defined(JSONC_TEST_EXPECT_FLOAT_FALLBACK)
static_assert(!sculk::jsonc::detail::has_float_from_chars<float>);
static_assert(!sculk::jsonc::detail::has_float_from_chars<double>);
#endif

#ifdef JSONC_USE_EXPECTED
using dump_result  = sculk::jsonc::serialization_result<std::string>;
using parse_result = sculk::jsonc::parse_result<sculk::jsonc::json>;
#elif defined(JSONC_NO_EXCEPTION)
using dump_result  = std::string;
using parse_result = std::optional<sculk::jsonc::json>;
#else
using dump_result  = std::string;
using parse_result = sculk::jsonc::json;
#endif
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::json&>().dump()), dump_result>);
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::json::object_type&>().dump()), dump_result>);
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::json::array_type&>().dump()), dump_result>);
static_assert(std::is_same_v<decltype(sculk::jsonc::json::parse("{}")), parse_result>);
#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
using try_dump_result = std::optional<std::string>;
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::json&>().try_dump()), try_dump_result>);
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::json::object_type&>().try_dump()), try_dump_result>);
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::json::array_type&>().try_dump()), try_dump_result>);
#endif

#ifdef JSONC_USE_EXPECTED
struct potentially_throwing_move {
    potentially_throwing_move(potentially_throwing_move&&) noexcept(false) {}
};
static_assert(!noexcept(sculk::jsonc::detail::make_result(std::declval<potentially_throwing_move>(), std::allocator<std::byte>{})));
static_assert(noexcept(sculk::jsonc::detail::make_result(std::declval<potentially_throwing_move&>(), std::allocator<std::byte>{})));
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::generic_error_info&>().category()), sculk::jsonc::error_type>);
static_assert(std::is_same_v<decltype(std::declval<const sculk::jsonc::generic_error_info&>().message()), const std::string&>);
static_assert(noexcept(std::declval<const sculk::jsonc::generic_error_info&>().category()));
static_assert(noexcept(std::declval<const sculk::jsonc::generic_error_info&>().message()));
#else
template <typename T>
concept has_error_message = requires(const T& error) { error.message(); };
static_assert(!has_error_message<sculk::jsonc::generic_error_info>);
static_assert(!has_error_message<sculk::jsonc::parse_error_info>);
static_assert(!has_error_message<sculk::jsonc::serialization_error_info>);
static_assert(sizeof(sculk::jsonc::generic_error_info) == 1);
static_assert(sizeof(sculk::jsonc::parse_error_info) == 1);
static_assert(sizeof(sculk::jsonc::serialization_error_info) == 1);
#endif
#endif

int check(bool condition, const char* message) {
    // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
    if (!condition) { std::fprintf(stderr, "%s\n", message); }
    return condition ? 0 : 1;
}

template <typename F>
int check_diagnostic(F&& operation, std::initializer_list<std::string_view> fragments) {
#if defined(JSONC_USE_EXPECTED)
    const auto result = operation();
    if (result) { return check(false, "operation must fail with a diagnostic"); }
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    const std::string_view message = result.error().message();
#endif
#elif defined(JSONC_NO_EXCEPTION)
    (void)fragments;
    return check(!operation(), "invalid input must return an empty optional");
#else
    std::string message;
    try {
        (void)operation();
        return check(false, "operation must throw a diagnostic");
    } catch (const std::runtime_error& error) { message = error.what(); }
#endif
#if !defined(JSONC_NO_EXCEPTION) || (defined(JSONC_USE_EXPECTED) && !defined(JSONC_EXPECTED_NO_DETAIL_INFO))
    for (const auto fragment : fragments) {
        if (message.find(fragment) == std::string::npos) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(
                stderr,
                "missing diagnostic fragment '%.*s' in '%s'\n",
                static_cast<int>(fragment.size()),
                fragment.data(),
                std::string(message).c_str()
            );
            return 1;
        }
    }
#else
    (void)fragments;
#endif
    return 0;
}

template <typename Object>
auto member_or_insert(Object& object, std::string_view key) -> typename Object::jsonc_type& {
    return object.at(key, typename Object::jsonc_type{});
}

template <typename Json>
int check_parse_diagnostics() {
    struct diagnostic_case {
        std::string_view input;
        std::string_view location;
        std::string_view reason;
    };
    const diagnostic_case cases[] = {
        {"",                           "line 1, column 1 (byte offset 0)",  "expected a JSON value; found end of input" },
        {"{\r\n \"a\" =1}",            "line 2, column 6 (byte offset 8)",  "expected ':' after object key; found \"=\""},
        {"{\r \"a\"=1}",               "line 2, column 5 (byte offset 6)",  "expected ':' after object key"             },
        {"{\"\xc3\xa9\"=0}",           "line 1, column 6 (byte offset 5)",  "expected ':' after object key"             },
        {"/*a\nb*/\t{\"a\"=0}",        "line 2, column 9 (byte offset 12)", "expected ':' after object key"             },
        {std::string_view{"[1\0]", 4}, "byte offset 2",                     R"(found "\x00")"                           },
        {"{\n\"x\": [1,]}",            "line 2, column 9 (byte offset 10)", "trailing comma is not allowed before ']'"  },
        {R"({"x":1,})",                "byte offset 7",                     "trailing comma is not allowed before '}'"  },
        {"[1 2]",                      "byte offset 3",                     "expected ',' or ']' after array element"   },
        {R"({"a":1 "b":2})",           "byte offset 7",                     "expected ',' or '}' after object member"   },
        {R"("\uZ000")",                "byte offset 3",                     "expected four hexadecimal digits"          },
        {R"("\q")",                    "byte offset 2",                     "invalid string escape"                     },
        {R"("\uD800x")",               "byte offset 7",                     "expected a low-surrogate '\\u' escape"     },
        {R"("\uD800\u0041")",          "byte offset 7",                     "expected a low surrogate"                  },
        {R"("\uDC00")",                "byte offset 2",                     "unexpected low surrogate"                  },
        {"\"abc",                      "byte offset 4",                     "unterminated string"                       },
        {"/* *",                       "byte offset 4",                     "unterminated block comment"                },
        {"[1,/*",                      "byte offset 5",                     "unterminated block comment"                },
        {"/x",                         "byte offset 1",                     "expected '*' or '/' after '/'"             },
        {"[1",                         "byte offset 2",                     "unterminated array"                        },
        {R"({"a":1)",                  "byte offset 6",                     "unterminated object"                       },
        {"{x:1}",                      "byte offset 1",                     "expected a double-quoted object key"       },
        {"-",                          "byte offset 1",                     "expected a digit"                          },
        {"tru",                        "byte offset 3",                     "expected 'true'"                           },
        {"fals",                       "byte offset 4",                     "expected 'false'"                          },
        {"nul",                        "byte offset 3",                     "expected 'null'"                           },
        {"trux",                       "byte offset 3",                     "found \"x\""                               },
        {"\"\\",                       "byte offset 2",                     "unterminated string escape"                },
        {"[  ",                        "byte offset 3",                     "unterminated array"                        },
        {"]",                          "byte offset 0",                     "unexpected closing delimiter"              },
        {"@",                          "byte offset 0",                     "expected a JSON value; found \"@\""        },
        {"{} trailing",                "byte offset 3",                     "unexpected trailing input"                 }
    };
    int failures = 0;
    for (const auto& test : cases) {
        failures += check_diagnostic([&] { return Json::parse_full(test.input, false, true); }, {test.location, test.reason});
        failures += check(!Json::validate(test.input, false, true), "validation must reject the same malformed input as parse_full");
    }
    failures += check_diagnostic([] { return Json::parse_full(""); }, {R"(near ">>EOF<<")"});
    failures += check_diagnostic([] { return Json::parse_full("@abc"); }, {R"(near ">>@<<abc")"});
    failures += check_diagnostic([] { return Json::parse_full("[1"); }, {R"(near "[1>>EOF<<")"});
    failures += check_diagnostic([] { return Json::parse_full(std::string_view{"[1\0]", 4}); }, {R"(near "[1>>\x00<<]")"});
    failures += check_diagnostic([] { return Json::parse_full("{\r\n \"a\" =1}"); }, {R"(near "{\r\n \"a\" >>=<<1}")"});
    failures += check_diagnostic([] { return Json::parse_full("{\"\xc3\xa9\"=0}"); }, {R"(near "{\"\xC3\xA9\">>=<<0}")"});
    failures += check_diagnostic(
        [] { return Json::parse_full(std::string(40, ' ') + "@tail" + std::string(40, 'z')); },
        {R"(near "                >>@<<tailzzzzzzzzzzz")"}
    );
#ifdef JSONC_NO_EXCEPTION
    failures += check(Json::parse("{} trailing").has_value(), "parse must continue accepting a value prefix");
#else
    (void)Json::parse("{} trailing");
#endif
    const auto original_limit = sculk::jsonc::get_max_parse_depth();
    if (!sculk::jsonc::set_max_parse_depth(2)) { return failures + check(false, "depth limit must be adjustable"); }
    failures += check_diagnostic([] { return Json::parse("[[[]]]"); }, {"byte offset 2", "maximum nesting depth exceeded (limit: 2)"});
    failures += check(sculk::jsonc::set_max_parse_depth(original_limit), "depth limit must be restored");
    return failures;
}

template <typename Json>
int check_value_diagnostics() {
    int failures = 0;
#if !defined(JSONC_NO_EXCEPTION) || defined(JSONC_USE_EXPECTED)
    typename Json::object_type object;
    const Json                 scalar  = "text";
    const Json                 empty   = Json::array({});
    failures                          += check_diagnostic([&] { return object.at("a\n\"b"); }, {R"(object key "a\n\"b" was not found)"});
    failures                          += check_diagnostic([&] { return object.at("\x80\xff"); }, {R"(object key "\x80\xFF" was not found)"});
    failures                          += check_diagnostic([&] { return empty.at(std::size_t{3}); }, {"array index 3", "size: 0"});
    failures += check_diagnostic([&] { return scalar.template get<int>(); }, {"get<T>() conversion", "signed", "actual type is string"});
    failures += check_diagnostic([&] { return scalar.template as<bool>(); }, {"as<T>() exact access", "expected boolean", "actual type is string"});
    if constexpr (requires { object.get_key_before_comment("x", 0); }) {
        member_or_insert(object, "x") = 1;
        object.add_key_before_comment("x", "comment");
        failures += check_diagnostic([&] { return object.get_key_before_comment("x", 2); }, {"before-comment index 2", "\"x\"", "count: 1"});
        failures += check_diagnostic([&] { return std::as_const(object).key_after_comments("missing"); }, {"no after-comment record", "\"missing\""});
    }
    const Json text  = std::string("ok\xe2\x28\xa1");
    failures        += check_diagnostic([&] { return text.dump(-1, true); }, {"invalid UTF-8 in string value at byte offset 3"});
    member_or_insert(object, std::string("k\xf0")) = Json(1);
    failures += check_diagnostic([&] { return object.dump(-1, true); }, {"invalid UTF-8 in object key at byte offset 1"});
#endif
    return failures;
}

template <typename T, typename... Args>
std::string dump_text(const T& value, Args... args) {
#ifdef JSONC_USE_EXPECTED
    auto result = value.dump(args...);
    if (!result) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "unexpected serialization error\n");
        std::_Exit(EXIT_FAILURE);
    }
    return std::move(*result);
#else
    return value.dump(args...);
#endif
}

template <typename Json>
std::optional<Json> parse_test_value(std::string_view text) {
#ifdef JSONC_NO_EXCEPTION
    auto result = Json::parse_full(text);
    if (!result) { return std::nullopt; }
    return std::move(*result);
#else
    return Json::parse_full(text);
#endif
}

template <typename Json>
int check_merge_operations() {
    struct patch_case {
        std::string_view target;
        std::string_view patch;
        std::string_view expected;
    };
    constexpr patch_case cases[] = {
        {R"({"a":"b"})",       R"({"a":"c"})",                 R"({"a":"c"})"    },
        {R"({"a":"b"})",       R"({"a":null})",                R"({})"           },
        {R"({"a":"b"})",       R"({"b":null})",                R"({"a":"b"})"    },
        {R"({"a":{"b":"c"}})", R"({"a":{"b":null,"c":1}})",    R"({"a":{"c":1}})"},
        {R"({"a":[1,2]})",     R"({"a":[2,3]})",               R"({"a":[2,3]})"  },
        {R"({"a":1})",         R"([1,2])",                     R"([1,2])"        },
        {R"({"a":1})",         "null",                         "null"            },
        {"1",                  R"({"a":null,"b":{"c":null}})", R"({"b":{}})"     },
        {R"({"a":[1,2]})",     R"({"a":{}})",                  R"({"a":{}})"     },
    };
    int failures = 0;
    for (const auto& test : cases) {
        auto value     = parse_test_value<Json>(test.target);
        auto patch     = parse_test_value<Json>(test.patch);
        auto expected  = parse_test_value<Json>(test.expected);
        failures      += check(value && patch && expected, "merge patch test values must parse");
        if (!value || !patch || !expected) { continue; }
        value->merge_patch(*patch);
        failures += check(*value == *expected, "RFC 7396 merge patch result must match");
    }

    auto value     = parse_test_value<Json>(R"({"a":[1,2],"b":1})");
    auto patch     = parse_test_value<Json>(R"({"a":[2,3],"b":null})");
    auto expected  = parse_test_value<Json>(R"({"a":[1,2,3],"b":null})");
    failures      += check(value && patch && expected, "deep merge test values must parse");
    if (value && patch && expected) {
        value->deep_merge(*patch, true);
        failures += check(*value == *expected, "deep merge must retain null and union arrays when requested");
    }
    value    = parse_test_value<Json>(R"({"a":[1,2]})");
    patch    = parse_test_value<Json>(R"({"a":[2,3]})");
    expected = parse_test_value<Json>(R"({"a":[2,3]})");
    if (value && patch && expected) {
        value->deep_merge(*patch);
        failures += check(*value == *expected, "deep merge must replace arrays by default");
    } else {
        failures += check(false, "deep merge test values must parse");
    }
    value    = parse_test_value<Json>(R"({"a":null,"b":{"c":null,"d":1}})");
    expected = parse_test_value<Json>(R"({"b":{"d":1}})");
    if (value && expected) {
        value->merge_patch(*value);
        failures += check(*value == *expected, "self merge patch must use an unchanged source snapshot");
        value->deep_merge(*value, true);
        failures += check(*value == *expected, "self deep merge must preserve the value");
    } else {
        failures += check(false, "self merge test values must parse");
    }

    typename Json::object_type object;
    member_or_insert(object, "nested") = Json::object({
        {"nested", nullptr},
        {"added",  3      }
    });
#ifdef JSONC_USE_EXPECTED
    failures += check(object.merge_patch(member_or_insert(object, "nested")).has_value(), "aliased object patch must succeed");
#else
    object.merge_patch(member_or_insert(object, "nested"));
#endif
    failures += check(!object.contains("nested") && object.contains("added"), "object patch may be stored inside its destination");
    member_or_insert(object, "nested") = Json::object({
        {"added", 4},
        {"new",   5}
    });
#ifdef JSONC_USE_EXPECTED
    failures += check(object.deep_merge(member_or_insert(object, "nested")).has_value(), "aliased object deep merge must succeed");
#else
    object.deep_merge(member_or_insert(object, "nested"));
#endif
    failures += check(object.contains("nested") && object.contains("new"), "deep merge source may be stored inside its destination");
#if !defined(JSONC_NO_EXCEPTION) || defined(JSONC_USE_EXPECTED)
    failures += check_diagnostic([&] { return object.merge_patch(Json(1)); }, {"Type must be an object"});
    failures += check_diagnostic([&] { return object.deep_merge(Json(1)); }, {"Type must be an object"});
#endif
    typename Json::array_type array = {1, 2};
    typename Json::array_type extra = {2, 3};
    array.deep_merge(extra);
    failures += check(array.size() == 3, "array deep merge must append unique elements");

    if constexpr (requires(typename Json::object_type& obj) { obj.add_key_before_comment("a", "note"); }) {
        typename Json::object_type comments;
        member_or_insert(comments, "keep")   = 1;
        member_or_insert(comments, "remove") = 2;
        comments.add_key_before_comment("keep", "keep key");
        comments.add_key_before_comment("remove", "remove key");
        member_or_insert(comments, "keep").before_comments() = {"old value"};
        Json commented                                       = comments;
        commented.before_comments()                          = {"root"};
        typename Json::object_type patch_comments;
        member_or_insert(patch_comments, "keep")                   = 3;
        member_or_insert(patch_comments, "keep").before_comments() = {"new value"};
        member_or_insert(patch_comments, "remove")                 = nullptr;
        patch_comments.add_key_before_comment("keep", "patch key");
        Json comment_patch              = patch_comments;
        comment_patch.before_comments() = {"patch root"};
        commented.merge_patch(comment_patch);
        const auto rendered  = dump_text(commented, -1, false, false);
        failures            += check(
            rendered.find("root") != std::string::npos && rendered.find("keep key") != std::string::npos
                && rendered.find("new value") != std::string::npos,
            "object patch must preserve target comments and copy replacement value comments"
        );
        failures += check(
            rendered.find("patch root") == std::string::npos && rendered.find("patch key") == std::string::npos
                && rendered.find("remove key") == std::string::npos && rendered.find("old value") == std::string::npos,
            "object patch must remove deleted and replaced comments without merging patch object comments"
        );
    }
    return failures;
}

#ifndef JSONC_NO_EXCEPTION
template <typename F>
int check_allocation_failure(F&& operation, const char* message) {
    struct allocation_guard {
        allocation_guard() { fail_next_allocation = true; }
        ~allocation_guard() { fail_next_allocation = false; }
    };
    bool caught = false;
    try {
        allocation_guard guard;
        operation();
    } catch (const std::bad_alloc&) { caught = true; }
    return check(caught, message);
}

#ifdef __APPLE__
template <typename T>
int check_float_conversion_path() {
    constexpr std::string_view text = "1.00000000000000000000000000000000000000000000000000000000000000000000";
    T                          value{};
    if constexpr (sculk::jsonc::detail::has_float_from_chars<T>) {
        bool parsed = false;
        try {
            fail_next_allocation = true;
            parsed               = sculk::jsonc::detail::parse_float_compat(text, value);
            fail_next_allocation = false;
        } catch (const std::bad_alloc&) {
            fail_next_allocation = false;
            return check(false, "available from_chars must not use the allocating fallback");
        }
        return check(parsed && value == T{1}, "available from_chars must parse the value");
    } else {
        return check_allocation_failure(
            [&] { (void)sculk::jsonc::detail::parse_float_compat(text, value); },
            "unavailable from_chars must use the C locale fallback"
        );
    }
}
#endif

int check_allocation_exceptions() {
    using jsonc = sculk::jsonc::sorted_jsonc;
    using sculk::jsonc::ordered_jsonc;
    using sculk::jsonc::value_type;
    using sculk::jsonc::detail::basic_big_integer;
    using sculk::jsonc::detail::basic_high_precision_float;

    const std::string text(128, '9');
    const std::string float_text = "1." + text + "e9999";
    ordered_jsonc     source     = ordered_jsonc::array({1, 2});
    jsonc             destination;
    int               failures = 0;
#ifdef __APPLE__
    failures += check_float_conversion_path<float>();
    failures += check_float_conversion_path<double>();
    failures += check_float_conversion_path<long double>();
#endif
    failures += check_allocation_failure([&] { (void)jsonc(std::string_view(text)); }, "string construction must propagate bad_alloc");
    failures += check_allocation_failure([&] { (void)jsonc(text); }, "string copy must propagate bad_alloc");
    failures += check_allocation_failure([&] { (void)basic_big_integer::from_text(text); }, "big integer construction must propagate bad_alloc");
    failures += check_allocation_failure(
        [&] { (void)basic_high_precision_float::from_text(float_text); },
        "high precision construction must propagate bad_alloc"
    );
    failures += check_allocation_failure([&] { (void)jsonc::from_any_int(text); }, "integer parsing must propagate bad_alloc");
    failures += check_allocation_failure([&] { (void)jsonc::from_any_float(float_text); }, "float parsing must propagate bad_alloc");
    failures += check_allocation_failure([&] { (void)jsonc::from_any_number(text); }, "number parsing must propagate bad_alloc");
    failures += check_allocation_failure(
        [&] { (void)jsonc::parse_full("/* a comment long enough to require allocated storage */ null"); },
        "comment parsing must propagate bad_alloc"
    );
    failures += check_allocation_failure([&] { (void)jsonc(source); }, "cross-configuration copy must propagate bad_alloc");
    failures += check_allocation_failure([&] { destination = source; }, "cross-configuration copy assignment must propagate bad_alloc");
    failures += check_allocation_failure([&] { (void)jsonc(std::move(source)); }, "cross-configuration move must propagate bad_alloc");
    source    = ordered_jsonc::array({1, 2});
    failures += check_allocation_failure([&] { destination = std::move(source); }, "cross-configuration move assignment must propagate bad_alloc");
#ifdef _MSC_VER
    failures += check_allocation_failure([&] { (void)jsonc(value_type::object); }, "object construction must propagate bad_alloc");
    failures += check_allocation_failure([&] { destination.emplace(value_type::object); }, "object emplacement must propagate bad_alloc");
    ordered_jsonc::object_type object;
    member_or_insert(object, "first")  = 1;
    member_or_insert(object, "second") = ordered_jsonc::object({
        {"child", 2}
    });
    object.add_key_before_comment("second", "comment");
    failures += check_allocation_failure([&] { (void)object.erase("first"); }, "ordered object erase must propagate bad_alloc");
    failures += check(object.empty() && !object.has_key_before_comments("second"), "failed ordered object erase must leave an empty object");
    member_or_insert(object, "reused")  = 3;
    failures                           += check(object.contains("reused"), "ordered object must remain usable after a failed erase");
#endif
    using map_type = sculk::jsonc::detail::ordered_string_map<int>;
    if constexpr (!std::is_nothrow_move_constructible_v<map_type>) {
        map_type map;
        map.try_emplace("key", 7);
        const auto move_failure  = check_allocation_failure([&] { (void)map_type(std::move(map)); }, "ordered map move must propagate bad_alloc");
        failures                += move_failure;
        if (move_failure == 0) {
            failures += check(map.contains("key") && map.begin()->second == 7, "failed ordered map move must preserve its source");
        }
    }
    return failures;
}
#endif

int check_jsonc(const sculk::jsonc::ordered_jsonc& value) {
    int        failures = 0;
    const auto rendered = dump_text(value, -1, false, false);
    const auto first    = rendered.find("\"first\"");
    const auto second   = rendered.find("\"second\"");
    failures += check(first != std::string::npos && second != std::string::npos && first < second, "JSONC serialization must preserve object order");
    failures += check(rendered.find("key comment") != std::string::npos, "JSONC serialization must preserve comments");
    failures += check(rendered.find("[true,null]") != std::string::npos, "JSONC serialization must preserve nested values");
    return failures;
}

int check_order_conversion() {
    using jsonc = sculk::jsonc::sorted_jsonc;
    using sculk::jsonc::ordered_jsonc;
    ordered_jsonc::object_type object;
    member_or_insert(object, "key") = ordered_jsonc::array({1, 2});
    object.add_key_before_comment("key", "before key");
    object.add_key_after_comment("key", "after key");
    const ordered_jsonc source = object;
    jsonc               copied(source);
    jsonc               converted = source.operator jsonc();
    jsonc               assigned;
    assigned                  = source;
    ordered_jsonc move_source = source;
    jsonc         moved(std::move(move_source));
    move_source = source;
    jsonc move_assigned;
    move_assigned = std::move(move_source);
    int failures  = 0;
    for (const auto* value : {&copied, &converted, &assigned, &moved, &move_assigned}) {
        const auto text  = dump_text(*value, -1, false, false);
        failures        += check(
            text.find("before key") != std::string::npos && text.find("after key") != std::string::npos && text.find("[1,2]") != std::string::npos,
            "ordering conversion must preserve values and key comments"
        );
    }
    return failures;
}

int check_jsonc_default_order() {
    constexpr std::string_view input   = R"({"z":1,/* keep */"a":2})";
    const auto                 ordered = parse_test_value<sculk::jsonc::jsonc>(input);
    const auto                 sorted  = parse_test_value<sculk::jsonc::sorted_jsonc>(input);
    if (!ordered || !sorted) { return check(false, "both JSONC orderings must parse comments"); }
    const auto ordered_text = dump_text(*ordered, -1, false, false);
    const auto sorted_text  = dump_text(*sorted, -1, false, false);
    int        failures     = check(
        ordered->contains("z") && ordered->contains("a") && ordered_text.find("\"z\"") < ordered_text.find("\"a\"")
            && ordered_text.find("keep") != std::string::npos,
        "default JSONC must preserve insertion order and comments"
    );
    failures += check(
        sorted->contains("z") && sorted->contains("a") && sorted_text.find("\"a\"") < sorted_text.find("\"z\"")
            && sorted_text.find("keep") != std::string::npos,
        "sorted JSONC must sort keys and preserve comments"
    );
    return failures;
}

int check_json_default_order() {
    constexpr std::string_view input   = R"({"z":1,"a":2})";
    const auto                 ordered = parse_test_value<sculk::jsonc::json>(input);
    const auto                 sorted  = parse_test_value<sculk::jsonc::sorted_json>(input);
    if (!ordered || !sorted) { return check(false, "both JSON orderings must parse"); }
    return check(dump_text(*ordered, -1) == input, "default JSON must preserve insertion order")
         + check(dump_text(*sorted, -1) == R"({"a":2,"z":1})", "sorted JSON must sort keys");
}

int check_sorted_iterator_stability() {
    using json = sculk::jsonc::sorted_jsonc;
    json::object_type object;
    member_or_insert(object, "b") = 2;
    member_or_insert(object, "d") = 4;
    auto  it                      = object.begin();
    auto  entry                   = *it;
    auto* value                   = &it->second;
    member_or_insert(object, "a") = 1;
    member_or_insert(object, "c") = 3;
    int failures =
        check(it->first == "b" && &it->second == value && &entry.second == value, "sorted insertion must preserve iterators and references");
    object.erase("d");
    failures += check(it->first == "b" && &it->second == value, "erasing another entry must preserve iterators and references");
    failures += check(object.key_index(0) == "a" && object.key_index(2) == "c", "sorted keys must be sorted");
    return failures;
}

template <typename Json>
int check_parse_depth() {
    int        failures        = 0;
    const auto original_limit  = sculk::jsonc::get_max_parse_depth();
    failures                  += check(original_limit == JSONC_MAX_PARSE_DEPTH, "initial depth limit must match the configured default");
    for (int kind : {0, 1, 2}) {
        std::string input;
        for (std::size_t i = 0; i < JSONC_MAX_PARSE_DEPTH; ++i) { input += (kind == 1 || (kind == 2 && i % 2 == 0)) ? "{\"a\":" : "["; }
        input += '0';
        for (std::size_t i = JSONC_MAX_PARSE_DEPTH; i > 0; --i) { input += (kind == 1 || (kind == 2 && (i - 1) % 2 == 0)) ? "}" : "]"; }
#ifdef JSONC_NO_EXCEPTION
        failures += check(Json::parse(input).has_value(), "maximum nesting depth must parse");
#else
        (void)Json::parse(input);
#endif
        failures += check(Json::validate(input), "maximum nesting depth must validate");
        input.insert(0, kind == 1 ? "{\"a\":" : "[");
        input    += kind == 1 ? "}" : "]";
        failures += check(!Json::validate(input), "excessive nesting must not validate");
#ifdef JSONC_NO_EXCEPTION
        failures += check(!Json::parse(input), "excessive nesting must fail");
#else
        bool rejected = false;
        try {
            (void)Json::parse(input);
        } catch (const sculk::jsonc::parse_error&) { rejected = true; }
        failures += check(rejected, "excessive nesting must throw parse_error");
#endif
    }
    failures += check(!sculk::jsonc::set_max_parse_depth(0), "zero depth limit must be rejected");
    failures += check(sculk::jsonc::get_max_parse_depth() == original_limit, "invalid limit must not change the setting");
    failures += check(sculk::jsonc::set_max_parse_depth(1), "a positive depth limit must be accepted");
    failures += check(Json::validate("0") && Json::validate("{}") && Json::validate("[0]"), "scalars and one container must fit depth one");
    failures += check(!Json::validate("[{}]") && !Json::validate("{\"a\":[]}"), "mixed nesting must exceed depth one");
    failures += check(sculk::jsonc::set_max_parse_depth(2), "depth limit must be adjustable");
    failures += check(Json::validate("[{}]") && Json::validate("{\"a\":[]}"), "mixed nesting must fit depth two");
    failures += check(!Json::validate("[[[]]]"), "depth three must exceed depth two");
#ifdef JSONC_NO_EXCEPTION
    failures += check(Json::parse("[[[]]]").has_value() == false, "parse must use the runtime limit");
    failures += check(Json::parse_full("[{}]").has_value(), "full parse must use the runtime limit");
    failures += check(!Json::parse_full("[{}] trailing"), "full parse must continue rejecting trailing input");
#else
    bool rejected = false;
    try {
        (void)Json::parse("[[[]]]");
    } catch (const sculk::jsonc::parse_error&) { rejected = true; }
    failures += check(rejected, "parse must use the runtime limit");
    (void)Json::parse_full("[{}]");
#endif
    const auto       snapshot = sculk::jsonc::get_max_parse_depth();
    std::string_view snapshot_input("[{}]");
    failures += check(sculk::jsonc::set_max_parse_depth(1), "depth limit must be adjustable after a snapshot");
#ifdef JSONC_NO_EXCEPTION
    failures += check(
        sculk::jsonc::detail::parse_basic_jsonc<true, true>(snapshot_input, false, false, true, 0, {snapshot_input, snapshot}).has_value(),
        "parser must use its captured depth limit"
    );
#else
    (void)sculk::jsonc::detail::parse_basic_jsonc<true, true>(snapshot_input, false, false, true, 0, {snapshot_input, snapshot});
#endif
    failures += check(!Json::validate("[{}]"), "subsequent parses must use the changed limit");
    failures += check(sculk::jsonc::set_max_parse_depth(original_limit), "original depth limit must be restorable");
    return failures;
}

template <typename Json>
int check_parse_validation() {
    int failures  = 0;
    failures     += check(Json::validate(R"({"a":[true,null,"text"]})"), "valid nested input must validate");
    failures     += check(!Json::validate("{} trailing"), "validation must reject trailing input");
    failures     += check(!Json::validate("-"), "an incomplete number must fail validation");
    failures     += check(!Json::validate("[-]"), "an incomplete nested number must fail validation");
    failures     += check(!Json::validate("{  "), "an incomplete object must fail validation");
    failures     += check(!Json::validate("/* *", false, true), "an incomplete comment must fail validation");
    failures     += check(!Json::validate(R"({"a":["\uZZZZ"]})"), "invalid nested Unicode must fail validation");
    failures     += check(!Json::validate(R"({"\uZZZZ":1})"), "an invalid Unicode key must fail validation");
    failures     += check(Json::validate(R"(["\uD834\uDD1E"])"), "a valid surrogate pair must validate");
    failures     += check(!Json::validate(R"(["\uD834\u0041"])"), "an invalid low surrogate must fail validation");
    failures     += check(!Json::validate("[1,/*", false, true), "an incomplete comma comment must fail validation");
    failures     += check(!Json::validate("[1 2]"), "array elements require a comma");
    failures     += check(!Json::validate(R"({"a":1 "b":2})"), "object members require a comma");
    failures     += check(!Json::validate("[1,]"), "trailing commas must be rejected by default");
    failures     += check(Json::validate("[1,]", true), "trailing commas must be accepted when enabled");
    failures     += check(Json::validate("{} // comment", false, true), "ignored comments must be accepted");
#ifndef JSONC_NO_EXCEPTION
    failures += check_allocation_failure(
        [] { (void)Json::validate(R"("a string long enough to require an allocation during parsing")"); },
        "validation must propagate allocation failures"
    );
#endif

#ifdef JSONC_NO_EXCEPTION
    auto parsed_full    = Json::parse_full("{} \n");
    failures           += check(parsed_full.has_value(), "parse_full must accept a complete input with trailing whitespace");
    auto trailing_full  = Json::parse_full("{} trailing");
    failures           += check(!trailing_full, "parse_full must reject trailing input");
#ifdef JSONC_USE_EXPECTED
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
    if (!trailing_full) {
        failures += check(
            trailing_full.error().error_code() == sculk::jsonc::parse_error_code::trailing_input,
            "parse_full trailing input must report trailing_input"
        );
    }
#else
    if (!trailing_full) {
        failures += check(
            trailing_full.error().error_code() == sculk::jsonc::parse_error_code::trailing_input
                && trailing_full.error().message().find("byte offset 3): unexpected trailing input") != std::string::npos,
            "parse_full trailing input must preserve its diagnostic"
        );
    }
#endif
#endif
#else
    bool complete_input_accepted = false;
    try {
        (void)Json::parse_full("{} \n");
        complete_input_accepted = true;
    } catch (const sculk::jsonc::parse_error&) {}
    failures += check(complete_input_accepted, "parse_full must accept a complete input with trailing whitespace");

    bool trailing_input_rejected = false;
    try {
        (void)Json::parse_full("{} trailing");
    } catch (const sculk::jsonc::parse_error&) { trailing_input_rejected = true; }
    failures += check(trailing_input_rejected, "parse_full must reject trailing input");
#endif

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
    for (std::string_view input : {"", "-", "[-]", "{", "[1,]", "[1 2]", R"({"\uZZZZ":1})", R"({"a":["\uZZZZ"]})", "[1,/*"}) {
        failures += check(!Json::parse(input), "invalid input must return an empty optional");
    }
#endif
    return failures;
}

template <typename Json>
int check_objects(bool ordered) {
    using sculk::jsonc::value_type;
    int                        failures = 0;
    typename Json::object_type object;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts a missing member.
    object["z"] = 1;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts a missing member.
    object["a"] = true;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts a missing member.
    object["m"]  = "value";
    failures    += check(object.size() == 3, "insert must add all keys");
    static_assert(std::is_same_v<decltype((object.begin()->first)), const std::string&>);
    static_assert(std::is_same_v<decltype((object.begin()->second)), Json&>);
    static_assert(!std::is_reference_v<decltype(*object.begin())>);
    auto entry  = *object.begin();
    failures   += check(&entry.first == &object.key_index(0), "entry proxies must reference the stored key");
    object.reserve(256);
    failures += check(
        object.size() == 3 && object.contains("z") && object.contains("a") && object.contains("m"),
        "reserving object capacity must preserve entries"
    );
    for (int i = 0; i < 128; ++i) { member_or_insert(object, "temporary_" + std::to_string(i)) = i; }
    for (int i = 0; i < 128; ++i) { failures += check(object.erase("temporary_" + std::to_string(i)), "temporary entry must be erased"); }
    for (auto&& [key, value] : object) {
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
#ifdef JSONC_USE_EXPECTED
    auto converted_result = converted_source.template get<std::map<std::string, int>>();
    if (!converted_result) { return failures + check(false, "explicit map conversion must succeed"); }
    auto converted = std::move(*converted_result);
#else
    std::map<std::string, int> converted = converted_source;
#endif
    failures += check(
        converted.size() == 2 && converted.at("first") == 1 && converted.at("second") == 2,
        "conversion to std::map must be backend-independent"
    );
    auto verify_items = [&](auto& entries) {
        std::size_t count = 0;
        for (auto&& [key, value] : entries) {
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
#ifdef JSONC_USE_EXPECTED
    auto updated_result = converted_source.template get<std::map<std::string, int>>();
    if (!updated_result) { return failures + check(false, "explicit updated map conversion must succeed"); }
    const auto updated = std::move(*updated_result);
#else
    const std::map<std::string, int> updated = converted_source;
#endif
    failures                 += check(updated.at("first") == 7, "items must expose mutable values");
    const Json& const_source  = converted_source;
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
    failures                      += check(value_last->type() == value_type::number_integer_signed, "value iterator must support decrement");
    failures                      += check(object.key_index(0) == (ordered ? "z" : "a"), "first key must follow the configured order");
    failures                      += check(object.key_index(1) == (ordered ? "a" : "m"), "second key must follow the configured order");
    failures                      += check(object.contains("a", value_type::boolean), "typed lookup must match an existing value");
    failures                      += check(!object.contains("a", value_type::string), "typed lookup must reject a different type");
    failures                      += check(!object.contains("missing", value_type::boolean), "typed lookup must reject a missing key");
    member_or_insert(object, "a")  = false;
    failures += check(object.size() == 3 && object.key_index(ordered ? 1 : 0) == "a", "updating a key must not move or duplicate it");
    typename Json::object_type same;
    member_or_insert(same, "m")  = "value";
    member_or_insert(same, "a")  = false;
    member_or_insert(same, "z")  = 1;
    failures                    += check(object == same, "object equality must not depend on insertion order");
    failures                    += check(object == Json(same), "object-to-value equality must not depend on insertion order");
    member_or_insert(same, "z")  = 8;
    failures                    += check(!(object == same), "objects with different values must not compare equal");
    if constexpr (requires(typename Json::object_type& obj) { obj.add_key_before_comment("a", "note"); }) {
        failures            += check(object.add_key_before_comment("a", "note"), "existing keys must accept comments");
        failures            += check(!object.add_key_before_comment("missing", "note"), "missing keys must reject comments");
        failures            += check(object.has_key_before_comments("a"), "added key comment must be available");
        failures            += check(dump_text(object, -1, false, false).find("note") != std::string::npos, "serialization must retain key comments");
        failures            += check(object.add_key_after_comment("a", "after first"), "existing keys must accept after comments");
        failures            += check(object.add_key_after_comment("a", "after second"), "existing keys must accept multiple after comments");
        const auto rendered  = dump_text(object, 2, false, false);
        failures            += check(
            rendered.find("after first") != std::string::npos && rendered.find("after second") != std::string::npos,
            "serialization must retain multiple key after comments"
        );
        typename Json::object_type comment_source;
        member_or_insert(comment_source, "a")       = false;
        member_or_insert(comment_source, "missing") = 0;
        member_or_insert(comment_source, "a").before_comments().push_back("value note");
        failures += check(comment_source.add_key_after_comment("a", "key note"), "source key comment must be added");
        failures += check(comment_source.add_key_before_comment("missing", "missing note"), "missing key comment must be added to source");
        object.merge_comments(comment_source);
        object.move_comments_to_before();
        const auto merged_comments  = dump_text(object, -1, false, false);
        failures                   += check(
            merged_comments.find("key note") != std::string::npos && merged_comments.find("value note") != std::string::npos,
            "merging and moving comments must preserve comments on existing keys"
        );
        failures += check(
            !object.contains("missing") && merged_comments.find("missing note") == std::string::npos,
            "merging comments must not add missing keys"
        );
    }
    auto copy                    = object;
    failures                    += check(copy.erase("a") && !copy.contains("a") && object.contains("a"), "copy and erase must be independent");
    member_or_insert(copy, "a")  = true;
    failures                    += check(copy.key_index(ordered ? 2 : 0) == "a", "reinsertion must follow the configured order");
    copy                         = copy;
    failures                    += check(copy.size() == 3 && copy.contains("z"), "self-assignment must preserve entries");
    auto moved                   = std::move(copy);
    failures                    += check(moved.size() == 3 && moved.contains("a") && moved.contains("z"), "moving an object must preserve entries");
    moved.clear();
    failures += check(moved.empty() && object.size() == 3, "clearing a moved copy must not affect its source");
    failures += check(object.at("new", Json(42)).type() == value_type::number_integer_signed, "fallback lookup must insert the supplied value");
    failures += check(object.contains("new") && dump_text(object.at("new", Json(7)), -1) == "42", "fallback lookup must preserve an existing value");

    typename Json::object_type many;
    for (int i = 0; i < 256; ++i) { member_or_insert(many, std::to_string(i)) = i; }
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
            dump_text(*parsed, -1, false, true)
                == (ordered ? R"({"z":1,"a":[true,null],"m":{"x":"v"}})" : R"({"a":[true,null],"m":{"x":"v"},"z":1})"),
            "nested serialization must follow the configured order"
        );
    }
#else
    auto parsed  = Json::parse(R"({"z":1,"a":[true,null],"m":{"x":"v"}})");
    bool invalid = false;
    try {
        (void)Json::parse("{");
    } catch (const sculk::jsonc::parse_error&) { invalid = true; }
    failures += check(invalid, "invalid input must throw for each value type");
    failures += check(
        dump_text(parsed, -1, false, true) == (ordered ? R"({"z":1,"a":[true,null],"m":{"x":"v"}})" : R"({"a":[true,null],"m":{"x":"v"},"z":1})"),
        "nested serialization must follow the configured order"
    );
#endif
    return failures;
}

#if defined(JSONC_NO_EXCEPTION)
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
    } else if (test == "utf8") {
        (void)Json(std::string("\xf0")).dump(-1, false);
    } else if (test == "object_utf8") {
        typename Json::object_type object;
        member_or_insert(object, std::string("\xf0")) = 1;
        (void)object.dump(-1, true);
    } else if (test == "array_utf8") {
        typename Json::array_type array;
        array.push_back(Json(std::string("\xf0")));
        (void)array.dump(-1, true);
    } else if (test == "comment") {
        if constexpr (requires(Json value) { value.set_before_comments({}); }) {
            Json value = 1;
            value.set_before_comments({"bad */ comment"});
            typename Json::array_type array;
            array.push_back(value);
            (void)array.dump(-1, false, false, true, false);
        }
    }
}
#endif

template <typename T>
int check_invalid_ascii_dump(const T& value) {
    int failures = check(!value.validate_ascii(), "invalid UTF-8 must fail validation");
    for (bool ensure_ascii : {false, true}) {
#ifdef JSONC_USE_EXPECTED
        auto result = value.dump(-1, ensure_ascii);
        if (result) { return failures + check(false, "invalid UTF-8 must return an error"); }
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures +=
            check(result.error().error_code() == sculk::jsonc::serialization_error_code::invalid_utf8, "serialization error code must be preserved");
#else
        failures += check(
            result.error().error_code() == sculk::jsonc::serialization_error_code::invalid_utf8
                && result.error().message().find("invalid UTF-8 in ") != std::string::npos
                && result.error().message().find("byte offset") != std::string::npos,
            "serialization error category and message must be preserved"
        );
#endif
#elif defined(JSONC_NO_EXCEPTION)
        auto result  = value.try_dump(-1, ensure_ascii);
        failures    += check(!result, "try_dump must return an empty optional for invalid UTF-8");
#else
        try {
            (void)value.dump(-1, ensure_ascii);
            failures += check(false, "invalid UTF-8 must throw serialization_error");
        } catch (const sculk::jsonc::serialization_error&) {}
#endif
    }
    return failures;
}

template <typename T>
int check_non_finite_dump(const T& value, std::string_view expected_path = "$") {
#ifdef JSONC_USE_EXPECTED
    auto result = value.dump(-1);
    if (result) { return check(false, "non-finite floating-point values must fail serialization"); }
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
    return check(
        result.error().error_code() == sculk::jsonc::serialization_error_code::non_finite_number,
        "non-finite value must report a serialization error"
    );
#else
    return check(
        result.error().error_code() == sculk::jsonc::serialization_error_code::non_finite_number
            && result.error().message().find("non-finite floating-point value") != std::string::npos
            && result.error().message().find(std::format("at {}", expected_path)) != std::string::npos,
        "non-finite value must report a detailed serialization error"
    );
#endif
#elif defined(JSONC_NO_EXCEPTION)
    return check(!value.try_dump(-1), "try_dump must reject non-finite floating-point values");
#else
    try {
        (void)value.dump(-1);
        return check(false, "non-finite floating-point values must throw serialization_error");
    } catch (const sculk::jsonc::serialization_error& error) {
        return check(
            std::string_view(error.what()).find("non-finite floating-point value") != std::string_view::npos
                && std::string_view(error.what()).find(std::format("at {}", expected_path)) != std::string_view::npos,
            "serialization error must identify the non-finite value and its path"
        );
    }
#endif
}

template <typename Json>
int check_serialization_errors() {
    int failures = 0;
    for (const std::string_view invalid : {"\xf0", "\xe2\x82", "\x80", "\xc0\x80", "\xe2\x28\xa1", "\xed\xa0\x80", "\xf4\x90\x80\x80"}) {
        Json value  = std::string(invalid);
        failures   += check_invalid_ascii_dump(value);
    }
    typename Json::object_type object;
    member_or_insert(object, std::string("\xf0"))  = 1;
    failures                                      += check_invalid_ascii_dump(object);
    typename Json::array_type array;
    array.push_back(Json(42));
    array.push_back(Json(object));
    failures    += check_invalid_ascii_dump(array);
    Json nested  = Json::object({
        {"array", Json(array)}
    });
    failures    += check_invalid_ascii_dump(nested);
    object.clear();
    member_or_insert(object, "value")  = std::string("\xe2\x82");
    failures                          += check_invalid_ascii_dump(object);
    array.clear();
    array.push_back(Json(object));
    failures += check_invalid_ascii_dump(array);
    failures += check(dump_text(Json("ok"), -1, true) == "\"ok\"", "serialization must remain usable after an error");
    failures += check(Json("ok").validate_ascii(), "valid UTF-8 must pass validation");
    failures += check(dump_text(Json(""), -1, true) == "\"\"", "empty strings must serialize correctly");
    failures += check(dump_text(Json(), -1, true) == "null", "null must serialize correctly");
    failures += check_non_finite_dump(Json(std::numeric_limits<long double>::quiet_NaN()));
    failures += check_non_finite_dump(Json(std::numeric_limits<long double>::infinity()));
    typename Json::array_type non_finite_array;
    non_finite_array.push_back(Json(-std::numeric_limits<long double>::infinity()));
    failures += check_non_finite_dump(non_finite_array, "$[0]");
#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
    auto valid_try_dump  = Json("ok").try_dump(-1, true);
    failures            += check(valid_try_dump && *valid_try_dump == "\"ok\"", "try_dump must serialize valid UTF-8");
#endif
    return failures;
}

template <typename T, typename... Args>
auto diagnostic_dump(const T& value, Args... args) {
#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
    return value.try_dump(args...);
#else
    return value.dump(args...);
#endif
}

template <typename Json>
int check_comment_serialization_safety() {
    int  failures = 0;
    Json value    = 1;
    value.set_before_comments({"first\nsecond\r\nthird"});
    auto text   = dump_text(value, 2, false, false, false);
    auto parsed = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed.has_value(), "multiline comment must serialize as valid JSONC");
    if (parsed) {
        const auto& result = *parsed;
#else
    {
        const auto& result = parsed;
#endif
        failures += check(
            result.before_comments() == std::vector<std::string>({"first", "second", "third"}),
            "embedded line breaks must become comment lines"
        );
    }
    value.set_before_comments({"safe */ text"});
    failures +=
        check(dump_text(value, 2, false, false, false).find("// safe */ text") != std::string::npos, "line comments must retain block terminators");
    value.set_before_comments({"one */ two", "three"});
    text   = dump_text(value, 2, false, false, false);
    parsed = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed && parsed->before_comments() == value.before_comments(), "line comment terminators must round trip");
#else
    failures += check(parsed.before_comments() == value.before_comments(), "line comment terminators must round trip");
#endif
    text      = dump_text(value);
    failures += check(text.find("one  two") != std::string::npos, "block comment terminators must be removed by default");
    failures += check(value.before_comments().front() == "one */ two", "sanitization must not mutate stored comments");
    parsed    = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed && parsed->template get<int>() == 1, "sanitized global comments must parse");
#else
    failures += check(parsed.template get<int>() == 1, "sanitized global comments must parse");
#endif
    auto from_file = Json::parse_full("// first */ text\n// second\n1");
#ifdef JSONC_NO_EXCEPTION
    if (from_file) {
        text = dump_text(*from_file);
#else
    {
        text = dump_text(from_file);
#endif
        failures       += check(text.find("first  text") != std::string::npos, "parsed line comments must be sanitized when converted to a block");
        auto roundtrip  = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
        failures += check(roundtrip && roundtrip->template get<int>() == 1, "sanitized parsed comments must round trip");
#else
        failures += check(roundtrip.template get<int>() == 1, "sanitized parsed comments must round trip");
#endif
    }
#ifdef JSONC_NO_EXCEPTION
    else {
        failures += check(false, "source line comments must parse");
    }
#endif
    value.set_before_comments({"nested **// marker", "another */ marker"});
    text      = dump_text(value);
    failures += check(text.find("nested  marker") != std::string::npos, "sanitization must remove newly formed terminators");
    parsed    = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed && parsed->template get<int>() == 1, "nested terminators must not escape block comments");
#else
    failures += check(parsed.template get<int>() == 1, "nested terminators must not escape block comments");
#endif
    typename Json::object_type object;
    member_or_insert(object, "key") = 1;
    object.set_key_after_comments("key", {"bad */ text"});
    Json                      nested = object;
    typename Json::array_type array;
    Json                      element = 1;
    element.set_before_comments({"bad */ comment"});
    array.push_back(element);
    failures += check(dump_text(object, -1) == "{\"key\"/* bad  text */:1}", "object comments must be sanitized by default");
    failures += check(dump_text(array, -1) == "[/* bad  comment */1]", "array comments must be sanitized by default");
    object.set_key_after_comments("key", {"**//:0,\"injected\":true,/*"});
    text   = dump_text(object, -1);
    parsed = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed && parsed->size() == 1, "sanitization must prevent injection via newly formed terminators");
#else
    failures += check(parsed.size() == 1, "sanitization must prevent injection via newly formed terminators");
#endif
    object.set_key_after_comments("key", {"bad */ text"});
#ifdef JSONC_USE_EXPECTED
    auto error  = nested.dump(-1, false, false, true, true, false);
    failures   += check(!error, "block comment terminator must return serialization error");
    if (!error) {
        failures += check(
            error.error().error_code() == sculk::jsonc::serialization_error_code::invalid_comment_marker,
            "block terminator must report invalid_comment_marker"
        );
    }
    failures += check(!array.dump(-1, false, false, true, false), "invalid array comment must return serialization error");
    failures += check(!object.dump(-1, false, false, true, false), "invalid object comment must return serialization error");
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    if (!error) { failures += check(error.error().message().find("*/") != std::string::npos, "comment error must identify terminator"); }
#endif
#elif defined(JSONC_NO_EXCEPTION)
    failures += check(!nested.try_dump(-1, false, false, true, true, false), "block comment terminator must make try_dump fail");
    failures += check(!array.try_dump(-1, false, false, true, false), "invalid array comment must make try_dump fail");
    failures += check(!object.try_dump(-1, false, false, true, false), "invalid object comment must make try_dump fail");
    failures += check(array.try_dump(-1).has_value(), "array try_dump must sanitize comments by default");
#else
try {
    (void)nested.dump(-1, false, false, true, true, false);
    failures += check(false, "block comment terminator must throw");
} catch (const sculk::jsonc::serialization_error& error) {
    failures += check(std::string_view(error.what()).find("*/") != std::string_view::npos, "comment error must identify terminator");
}
try {
    (void)array.dump(-1, false, false, true, false);
    failures += check(false, "invalid array comment must throw");
} catch (const sculk::jsonc::serialization_error&) {}
try {
    (void)object.dump(-1, false, false, true, false);
    failures += check(false, "invalid object comment must throw");
} catch (const sculk::jsonc::serialization_error&) {}
#endif
    failures += check(dump_text(nested, -1, false, true) == "{\"key\":1}", "ignored comments must not prevent serialization");
    value.set_before_comments({"one */ two", "three"});
#ifdef JSONC_USE_EXPECTED
    failures += check(!value.dump(2, false, false, true, true, false), "invalid global block comment must return an error");
#elif defined(JSONC_NO_EXCEPTION)
    failures += check(!value.try_dump(2, false, false, true, true, false), "invalid global block comment must fail try_dump");
#else
try {
    (void)value.dump(2, false, false, true, true, false);
    failures += check(false, "invalid global block comment must throw");
} catch (const sculk::jsonc::serialization_error&) {}
#endif
    value.set_before_comments({std::string("bad\0comment", 11)});
#ifdef JSONC_USE_EXPECTED
    failures += check(!value.dump(2, false, false, false, true), "NUL in a global comment must be rejected");
#elif defined(JSONC_NO_EXCEPTION)
    failures += check(!value.try_dump(2, false, false, false, true), "NUL in a global comment must make try_dump fail");
#else
try {
    (void)value.dump(2, false, false, false, true);
    failures += check(false, "NUL in a global comment must throw");
} catch (const sculk::jsonc::serialization_error&) {}
#endif
    value.set_before_comments({"good", std::string("bad \x80", 5)});
    failures += check_diagnostic(
        [&] { return diagnostic_dump(value); },
        {"invalid UTF-8", "global before comment", "line 2", "byte offset 4", "invalid leading byte", "\\x80"}
    );
    failures            += check(dump_text(value, 2, false, true) == "1", "ignored invalid comment must not fail");
    failures            += check(dump_text(value, 2, false, false, true, false) == "1", "excluded global comment must not fail");
    auto parsed_invalid  = Json::parse_full(std::string("// bad \x80\n1", 10));
#ifdef JSONC_NO_EXCEPTION
    if (parsed_invalid) {
        failures += check_diagnostic([&] { return diagnostic_dump(*parsed_invalid); }, {"global before comment", "invalid UTF-8"});
    } else {
        failures += check(false, "invalid UTF-8 comment input must reach serialization");
    }
#else
    failures += check_diagnostic([&] { return diagnostic_dump(parsed_invalid); }, {"global before comment", "invalid UTF-8"});
#endif
    value.clear_before_comments();
    value.set_after_comments({std::string("\xc3", 1)});
    failures += check_diagnostic([&] { return diagnostic_dump(value, 2, true); }, {"global after comment", "byte offset 0", "truncated sequence"});
    value.set_after_comments({std::string("\xff", 1)});
    failures += check_diagnostic([&] { return diagnostic_dump(value); }, {"global after comment", "byte offset 0", "NUL or 0xFF"});
    value.set_after_comments({"\xc3\xa9"});
    failures             += check(dump_text(value, 2, true).find("\xc3\xa9") != std::string::npos, "valid UTF-8 comments must remain unchanged");
    Json invalid_element  = "a\xe2\x28\xa1";
    Json deep             = Json::object({
        {"outer", Json::array({invalid_element})}
    });
    failures             += check_diagnostic(
        [&] { return diagnostic_dump(deep); },
        {"invalid UTF-8 in string value", "$[\"outer\"][0]", "byte offset 2", "invalid continuation byte", "\\xE2"}
    );
    typename Json::object_type invalid_key;
    member_or_insert(invalid_key, std::string("key\x80", 4))  = 1;
    failures                                                 += check_diagnostic(
        [&] { return diagnostic_dump(invalid_key); },
        {"invalid UTF-8 in object key", R"($["key\x80"])", "byte offset 3", "invalid leading byte"}
    );
    Json commented = 1;
    commented.set_after_comments({std::string("bad \x80", 5)});
    Json with_comment  = Json::object({
        {"outer", Json::array({commented})}
    });
    failures          += check_diagnostic(
        [&] { return diagnostic_dump(with_comment); },
        {"$[\"outer\"][0]", "after element comment", "invalid UTF-8", "byte offset 4"}
    );
    object.set_key_before_comments("key", {std::string("\x80", 1)});
    failures += check_diagnostic([&] { return diagnostic_dump(object); }, {R"($["key"])", "before key comment", "invalid UTF-8"});
    object.set_key_before_comments("key", {});
    member_or_insert(object, "key").set_before_comments({std::string("\x80", 1)});
    failures += check_diagnostic([&] { return diagnostic_dump(object); }, {R"($["key"])", "before value comment", "invalid UTF-8"});
    member_or_insert(object, "key").clear_before_comments();
    object.set_key_after_comments("key", {"bad */ text"});
    failures += check_diagnostic(
        [&] { return diagnostic_dump(object, -1, false, false, true, false); },
        {R"($["key"])", "after key comment", "line 1", "byte offset 4", "'*/'"}
    );
    return failures;
}

template <typename Json>
int check_nested_comment_serialization() {
    typename Json::object_type object;
    member_or_insert(object, "a")                   = Json::array({
        1,
        Json::object({{"x", "line\n"}}
        )
    });
    member_or_insert(object, "a").before_comments() = {"v\none", "two"};
    member_or_insert(object, "a").after_comments()  = {"end\none", "two"};
    object.key_before_comments("a")                 = {"key\nfirst", "second"};
    object.key_after_comments("a")                  = {"suffix\nfirst", "second"};
    Json value                                      = object;
    value.before_comments()                         = {"global\none", "two"};
    constexpr std::string_view expected             = "// global\n// one\n// two\n"
                                                      "{\n"
                                                      "  // key\n  // first\n  // second\n"
                                                      "  \"a\" /*\n  * suffix\n  * first\n  * second\n  */  : "
                                                      "/*\n    * v\n    * one\n    * two\n    */ [\n"
                                                      "    1,\n"
                                                      "    {\n      \"x\": \"line\\n\"\n    }\n"
                                                      "  ] // end\n  // one\n  // two\n"
                                                      "}";
    int                        failures             = check(
        dump_text(value, 2, false, false, false) == expected,
        "nested serialization must preserve the exact indentation of multiline comment content"
    );
    auto parsed = Json::parse_full(R"({ /* old */ "k": /* before */ 1 /* after */, /* key */ "k": /* new */ [1,2] /* done */ })");
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed.has_value(), "duplicate keys with comments must parse");
    if (parsed) {
        failures += check(dump_text(*parsed, -1) == "{\"k\":/* new */[1,2]/* done */}", "last duplicate value and comments must be retained");
    }
#else
    failures += check(dump_text(parsed, -1) == "{\"k\":/* new */[1,2]/* done */}", "last duplicate value and comments must be retained");
#endif
    return failures;
}

template <typename Json>
int check_empty_comment_lines() {
    const std::vector<std::string> expected = {"111", "", "333"};
    Json                           value    = 1;
    value.add_before_comment("");
    value.add_before_comment("111");
    value.add_before_comment("");
    value.add_before_comment("333");
    value.add_before_comment("");
    int failures =
        check(value.before_comments() == std::vector<std::string>({"111", "", "333", ""}), "incremental blank comment lines must be retained");
    for (const int indent : {-1, 2}) {
        const auto text   = dump_text(value, indent);
        auto       parsed = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
        failures += check(parsed.has_value(), "comments with blank lines must parse");
        if (!parsed) { continue; }
        const auto& result = *parsed;
#else
        const auto& result = parsed;
#endif
        failures += check(result.before_comments() == expected, "interior blank comment lines must survive serialization");
    }
    value.set_before_comments({"", "111", "", "333", ""});
    failures += check(value.before_comments() == expected, "setter must trim edge blanks but retain interior blanks");
    value.set_after_comments({"", ""});
    failures += check(!value.has_after_comments(), "all-empty comment list must be discarded");
    value.add_after_comment("111\n\n333");
    failures += check(value.after_comments() == expected, "multiline additions must retain interior blanks");
    for (const std::string_view input : {"//\n// 111\n//\n// 333\n//\n1", "/*\n *\n * 111\n *\n * 333\n *\n */1"}) {
        auto parsed = Json::parse_full(input);
#ifdef JSONC_NO_EXCEPTION
        failures += check(parsed.has_value(), "comment with edge and interior blank lines must parse");
        if (!parsed) { continue; }
        const auto& result = *parsed;
#else
        const auto& result = parsed;
#endif
        failures += check(result.before_comments() == expected, "parser must discard edge blanks and retain interior blanks");
    }
    typename Json::object_type object;
    member_or_insert(object, "k") = 1;
    object.add_key_before_comment("k", "111");
    object.add_key_before_comment("k", "");
    object.add_key_before_comment("k", "333");
    object.set_key_after_comments("k", {"", "111", "", "333", ""});
    failures += check(
        object.key_before_comments("k") == expected && object.key_after_comments("k") == expected,
        "key comments must retain interior blank lines"
    );
    auto parsed_object = Json::parse_full(dump_text(Json(object), 2));
#ifdef JSONC_NO_EXCEPTION
    failures += check(parsed_object.has_value(), "key comments with blank lines must parse");
    if (parsed_object) {
        const auto& result = *parsed_object;
#else
    {
        const auto& result = parsed_object;
#endif
#ifdef JSONC_USE_EXPECTED
        auto before  = result.get_key_before_comments("k");
        auto after   = result.get_key_after_comments("k");
        failures    += check(before && after && *before == expected && *after == expected, "key comment blank lines must round trip");
#else
        failures += check(
            result.get_key_before_comments("k") == expected && result.get_key_after_comments("k") == expected,
            "key comment blank lines must round trip"
        );
#endif
    }
    return failures;
}

template <typename Json>
int check_block_comment_roundtrip() {
    struct comment_case {
        std::string_view input;
        std::string_view expected;
    };
    constexpr comment_case cases[] = {
        {"/* note */1",        "note"  },
        {"/*note*/1",          "note"  },
        {"/* note  */1",       "note " },
        {"/* note\t*/1",       "note\t"},
        {"/*\n * note \n */1", "note " },
        {"// note \n1",        "note " },
    };
    int failures = 0;
    for (const auto& test : cases) {
        auto parsed = Json::parse_full(test.input);
#ifdef JSONC_NO_EXCEPTION
        failures += check(parsed.has_value(), "comment input must parse");
        if (!parsed) { continue; }
        const auto& value = *parsed;
#else
        const auto& value = parsed;
#endif
        const auto& comments  = value.before_comments();
        failures             += check(comments.size() == 1 && comments.front() == test.expected, "comment whitespace must be parsed correctly");
    }

    typename Json::object_type object;
    member_or_insert(object, "k") = 1;
    object.add_key_before_comment("k", "key");
    object.add_key_after_comment("k", "key after ");
    member_or_insert(object, "k").before_comments() = {"note"};
    member_or_insert(object, "k").after_comments()  = {"after "};
    std::string text                                = dump_text(Json(object), -1);
    for (int i = 0; i < 3; ++i) {
        auto parsed = Json::parse_full(text);
#ifdef JSONC_NO_EXCEPTION
        failures += check(parsed.has_value(), "serialized comments must parse");
        if (!parsed) { break; }
        const auto& value = *parsed;
#else
        const auto& value = parsed;
#endif
        const auto next  = dump_text(value, -1);
        failures        += check(next == text, "block comments must remain stable across serialization round trips");
        text             = next;
    }
    auto comma_parsed = Json::parse_full("[1,/* comma */2]");
#ifdef JSONC_NO_EXCEPTION
    failures += check(comma_parsed.has_value(), "comment after a comma must parse");
    if (comma_parsed) {
        const auto comma_text = dump_text(*comma_parsed, -1);
#else
    {
        const auto comma_text = dump_text(comma_parsed, -1);
#endif
        failures += check(comma_text.find("comma  */") == std::string::npos, "comment after a comma must not gain a space");
    }
    return failures;
}

template <typename Json>
int check_scientific_number_parsing() {
    constexpr std::string_view inputs[] = {
        "1e0",
        "1e+0",
        "1E-0",
        "0e0",
        "-0e0",
        "1.200e0",
        "1e40",
        "1e400",
        "1e+400",
        "1e-400",
        "-1.250e+20",
        "1e9999999999999999999990",
        "1e-9999999999999999999990"
    };
    int failures = 0;
    for (const auto input : inputs) {
        for (const bool keep_precision : {false, true}) {
            const auto reference  = Json::from_any_float(input, keep_precision);
            failures             += check(reference.has_value(), "valid scientific number must construct from text");
            if (!reference) { continue; }
            if (input == "1e9999999999999999999990" || input == "1e-9999999999999999999990") {
                failures += check(dump_text(*reference, -1) == input, "out-of-range scientific number must retain its full text");
            }
            auto parsed = Json::parse_full(input, false, false, keep_precision);
#ifdef JSONC_NO_EXCEPTION
            failures += check(parsed.has_value(), "valid scientific number must parse");
            if (!parsed) { continue; }
            const auto& value = *parsed;
#else
            const auto& value = parsed;
#endif
            if (dump_text(value, -1) != dump_text(*reference, -1)) {
                // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
                std::fprintf(stderr, "scientific number changed during parsing: %.*s\n", static_cast<int>(input.size()), input.data());
                ++failures;
            }
        }
    }
    auto nested = Json::parse_full("[1e0,1e9999999999999999999990]");
#ifdef JSONC_NO_EXCEPTION
    failures += check(nested.has_value(), "nested scientific numbers must parse");
    if (nested) {
        const auto nested_text = dump_text(*nested, -1);
#else
    {
        const auto nested_text = dump_text(nested, -1);
#endif
        failures += check(nested_text == "[1,1e9999999999999999999990]", "nested scientific numbers must preserve their values");
    }
    return failures;
}

template <typename Json>
int check_float_precision() {
    struct precision_case {
        std::string_view input;
        bool             high_precision{};
    };
    constexpr precision_case cases[] = {
        {"1e0",                                                            false},
        {"1.000e+2",                                                       false},
        {"1.0e-1",                                                         false},
        {"123400e-3",                                                      false},
        {"123.450000e-2",                                                  false},
        {"1e+00020",                                                       false},
        {"-1e0",                                                           false},
        {"0.000e2",                                                        false},
        {"0.00100",                                                        false},
        {"100.00",                                                         false},
        {"-0.00",                                                          false},
        {"1.2345678901234567890123456789012345678901234567890123456789e2", true },
        {"123.45678901234567890123456789012345678901234567890123456789",   true },
        {"12345678901234567890123456789012345678901234567890123456789.00", true },
    };
    int failures = 0;
    for (const auto& test : cases) {
        for (const bool keep_precision : {false, true}) {
            const auto check_value = [&](const Json& value) {
                const bool should_preserve = keep_precision && test.high_precision;
                if (value.is_number_high_precision_float() != should_preserve) {
                    // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
                    std::fprintf(
                        stderr,
                        "incorrect float representation: %.*s (keep=%d)\n",
                        static_cast<int>(test.input.size()),
                        test.input.data(),
                        keep_precision
                    );
                    ++failures;
                }
                if (should_preserve) { failures += check(dump_text(value, -1) == test.input, "inexact float must retain its full original text"); }
            };
            const auto from_float   = Json::from_any_float(test.input, keep_precision);
            const auto from_number  = Json::from_any_number(test.input, keep_precision);
            failures               += check(from_float.has_value() && from_number.has_value(), "valid float must construct from text");
            if (from_float) { check_value(*from_float); }
            if (from_number) { check_value(*from_number); }
            auto parsed = Json::parse_full(test.input, false, false, keep_precision);
#ifdef JSONC_NO_EXCEPTION
            failures += check(parsed.has_value(), "valid float must parse");
            if (parsed) { check_value(*parsed); }
#else
            check_value(parsed);
#endif
        }
    }
    return failures;
}

template <typename Json>
int check_string_escaping() {
    constexpr std::string_view input  = R"("plain\u0000\u00e9\ud83d\ude00\\\"tail")";
    auto                       parsed = Json::parse_full(input);
#ifdef JSONC_NO_EXCEPTION
    if (!parsed) { return check(false, "escaped string must parse"); }
    const auto& value = *parsed;
#else
    const auto& value = parsed;
#endif
    return check(dump_text(value, -1, true) == input, "mixed string escapes and Unicode must serialize identically");
}

template <typename Json>
int check_error_paths() {
    int                        failures = 0;
    typename Json::object_type object;
    Json                       scalar = "text";
    Json                       array  = Json::array({1});
#ifdef JSONC_USE_EXPECTED
    auto key    = object.at("missing");
    auto type   = scalar.template get<int>();
    auto range  = array.at(std::size_t{2});
    auto code   = [](const auto& error) { return error.category(); };
    failures   += check(!key && code(key.error()) == sculk::jsonc::error_type::key_error, "missing key must report key_error");
    failures   += check(!type && code(type.error()) == sculk::jsonc::error_type::type_error, "type mismatch must report type_error");
    failures   += check(!range && code(range.error()) == sculk::jsonc::error_type::out_of_range, "bad index must report out_of_range");
#elif !defined(JSONC_NO_EXCEPTION)
    bool key = false, type = false, range = false;
    try {
        (void)object.at("missing");
    } catch (const sculk::jsonc::key_error&) { key = true; }
    try {
        (void)scalar.template get<int>();
    } catch (const sculk::jsonc::type_error&) { type = true; }
    try {
        (void)array.at(std::size_t{2});
    } catch (const sculk::jsonc::out_of_range&) { range = true; }
    failures += check(key, "missing key must throw key_error");
    failures += check(type, "type mismatch must throw type_error");
    failures += check(range, "bad index must throw out_of_range");
#endif
    return failures;
}

int check_parse_error_codes() {
#if defined(JSONC_USE_EXPECTED) || !defined(JSONC_NO_EXCEPTION)
    using sculk::jsonc::parse_error_code;
    struct parse_case {
        std::string_view input;
        parse_error_code code;
    };
    constexpr parse_case cases[] = {
        {"",                 parse_error_code::expected_value           },
        {"tX",               parse_error_code::invalid_literal          },
        {"-",                parse_error_code::invalid_number           },
        {"1 2",              parse_error_code::trailing_input           },
        {"[1,]",             parse_error_code::trailing_comma           },
        {"{1:2}",            parse_error_code::expected_object_key      },
        {"{\"a\" 1}",        parse_error_code::expected_colon           },
        {"[1 2]",            parse_error_code::expected_array_separator },
        {R"({"a":1 "b":2})", parse_error_code::expected_object_separator},
        {"[",                parse_error_code::unterminated_array       },
        {"{",                parse_error_code::unterminated_object      },
        {"\"",               parse_error_code::unterminated_string      },
        {R"("\z")",          parse_error_code::invalid_escape           },
        {R"("\uQ123")",      parse_error_code::invalid_unicode_escape   },
        {R"("\uD800x")",     parse_error_code::invalid_surrogate        },
        {"/x",               parse_error_code::invalid_comment          },
        {"/*",               parse_error_code::unterminated_comment     },
        {"\xff",             parse_error_code::unexpected_end_marker    },
    };
    int failures = 0;
    for (const auto& test : cases) {
#ifdef JSONC_USE_EXPECTED
        auto result  = sculk::jsonc::jsonc::parse_full(test.input);
        failures    += check(
            !result && result.error().category() == sculk::jsonc::error_type::parse_error && result.error().error_code() == test.code,
            "parse error code must identify the stopping reason"
        );
#else
        try {
            (void)sculk::jsonc::jsonc::parse_full(test.input);
            failures += check(false, "invalid input must throw parse_error");
        } catch (const sculk::jsonc::parse_error& error) {
            failures += check(error.error_code() == test.code, "parse exception must identify the stopping reason");
        }
#endif
    }
#ifdef JSONC_USE_EXPECTED
    auto comment  = sculk::jsonc::json::parse_full("// comment\n1");
    failures     += check(
        !comment && comment.error().error_code() == parse_error_code::comments_not_allowed,
        "disallowed comment must report comments_not_allowed"
    );
#else
    try {
        (void)sculk::jsonc::json::parse_full("// comment\n1");
        failures += check(false, "disallowed comment must throw");
    } catch (const sculk::jsonc::parse_error& error) {
        failures += check(error.error_code() == parse_error_code::comments_not_allowed, "disallowed comment must report comments_not_allowed");
    }
#endif
    const auto old_depth = sculk::jsonc::get_max_parse_depth();
    if (sculk::jsonc::set_max_parse_depth(1)) {
#ifdef JSONC_USE_EXPECTED
        auto depth = sculk::jsonc::json::parse_full("[[]]");
        failures +=
            check(!depth && depth.error().error_code() == parse_error_code::max_depth_exceeded, "nested input must report max_depth_exceeded");
#else
        try {
            (void)sculk::jsonc::json::parse_full("[[]]");
            failures += check(false, "excessive nesting must throw");
        } catch (const sculk::jsonc::parse_error& error) {
            failures += check(error.error_code() == parse_error_code::max_depth_exceeded, "nested input must report max_depth_exceeded");
        }
#endif
        (void)sculk::jsonc::set_max_parse_depth(old_depth);
    }
    return failures;
#else
    return 0;
#endif
}
} // namespace

int main(int argc, char** argv) {
#if defined(JSONC_USE_EXPECTED) && !defined(JSONC_EXPECTED_NO_DETAIL_INFO)
    std::string                          diagnostic = "owned diagnostic";
    const sculk::jsonc::parse_error_info error(sculk::jsonc::parse_error_code::trailing_input, diagnostic);
    diagnostic.clear();
    if (error.category() != sculk::jsonc::error_type::parse_error || error.error_code() != sculk::jsonc::parse_error_code::trailing_input
        || error.message() != "owned diagnostic") {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "error accessors must return the category and owned message\n");
        return 1;
    }
#endif
#if defined(JSONC_NO_EXCEPTION)
    if (argc == 2) {
        if (std::signal(SIGABRT, [](int) { std::_Exit(86); }) == SIG_ERR) { return 1; }
        const std::string_view     test      = std::span(argv, static_cast<std::size_t>(argc)).subspan(1).front();
        constexpr std::string_view prefix    = "--abort-";
        const auto                 separator = test.find('-', prefix.size());
        if (!test.starts_with(prefix) || separator == std::string_view::npos) { return 1; }
        const auto value_type = test.substr(prefix.size(), separator - prefix.size());
        const auto error      = test.substr(separator + 1);
#if defined(JSONC_TEST_EXPECTED_EXCEPTIONS) && defined(_MSC_VER)
        if (value_type == "invalid") {
            sculk::jsonc::ordered_jsonc value(42);
            if (!fail_allocation_during(
                    +[](void* context) { static_cast<sculk::jsonc::ordered_jsonc*>(context)->emplace(sculk::jsonc::value_type::object); },
                    &value
                )
                || !value.is_valueless()) {
                return 1;
            }
            if (error == "size") { (void)value.size(); }
            if (error == "begin") { (void)value.begin(); }
            if (error == "end") { (void)std::as_const(value).crend(); }
            if (error == "dump") { return value.dump().has_value() ? 1 : 2; }
            if (error == "as") { return value.as<std::int64_t>().has_value() ? 1 : 2; }
            if (error == "clear") { return value.clear().has_value() ? 1 : 2; }
            return 1;
        }
#endif
        if (value_type == "numeric") {
            trigger_numeric_abort(error);
        } else if (value_type == "ordered_json") {
            trigger_abort<sculk::jsonc::ordered_json>(error);
        } else if (value_type == "json") {
            trigger_abort<sculk::jsonc::json>(error);
        } else if (value_type == "sorted_json") {
            trigger_abort<sculk::jsonc::sorted_json>(error);
        } else if (value_type == "ordered_jsonc") {
            trigger_abort<sculk::jsonc::ordered_jsonc>(error);
        } else if (value_type == "jsonc") {
            trigger_abort<sculk::jsonc::jsonc>(error);
        } else if (value_type == "sorted_jsonc") {
            trigger_abort<sculk::jsonc::sorted_jsonc>(error);
        }
        return 1;
    }
#else
    (void)argc;
    (void)argv;
#endif
    using json   = sculk::jsonc::ordered_json;
    int failures = 0;
    {
        json value;
        failures += check(!value.is_valueless(), "a default value must have an active alternative");
#ifdef JSONC_USE_EXPECTED
        failures += check(value.check_valid().has_value(), "check_valid must succeed for a valid value");
#else
        value.check_valid();
#endif
    }
#if defined(JSONC_TEST_EXPECTED_EXCEPTIONS) && defined(_MSC_VER)
    {
        sculk::jsonc::ordered_jsonc value(42);
        const bool                  failed = fail_allocation_during(
            +[](void* context) { static_cast<sculk::jsonc::ordered_jsonc*>(context)->emplace(sculk::jsonc::value_type::object); },
            &value
        );
        failures    += check(failed && value.is_valueless(), "failed emplacement must leave the value valueless");
        auto result  = value.check_valid();
        failures    += check(
            !result && result.error().category() == sculk::jsonc::error_type::invalid_state
                && result.error().message().find("no active alternative") != std::string::npos,
            "check_valid must report the expected invalid-state error"
        );
        value.emplace(sculk::jsonc::value_type::null);
        failures += check(!value.is_valueless() && value.check_valid().has_value(), "emplacement must restore a valid value");
    }
#endif
    failures += check_numeric_conversions();
    failures += check_parse_error_codes();
    failures += check(
        sculk::jsonc::detail::same_decimal_value("1.0e+9223372036854775807", "1e9223372036854775807")
            && sculk::jsonc::detail::same_decimal_value("0e999999999999999999999", "-0.0e-999999999999999999999"),
        "decimal comparison must handle extreme exponents and zero"
    );
    failures += check(
        !sculk::jsonc::detail::same_decimal_value("10e9223372036854775807", "1e9223372036854775808")
            && !sculk::jsonc::detail::same_decimal_value("0.1e-9223372036854775808", "1e-9223372036854775809"),
        "decimal comparison must conservatively reject exponent overflow"
    );
    failures += check(dump_text(json(std::numeric_limits<std::int64_t>::min()), -1) == "-9223372036854775808", "minimum integer serialization");
    failures += check(dump_text(json(std::numeric_limits<std::uint64_t>::max()), -1) == "18446744073709551615", "maximum integer serialization");
    failures += check(dump_text(json(true), -1) == "true", "boolean serialization");
    long double float_value  = 0;
    failures                += check(
        sculk::jsonc::detail::parse_float_compat("-12.5", float_value) && float_value == -12.5L,
        "floating-point conversion must update its output"
    );
    failures += check(
        sculk::jsonc::detail::parse_float_compat("1.25e2", float_value) && float_value == 125.0L,
        "floating-point conversion must support exponents"
    );
    failures       += check(!sculk::jsonc::detail::parse_float_compat("", float_value), "empty floating-point input must fail");
    failures       += check(!sculk::jsonc::detail::parse_float_compat("1.25x", float_value), "trailing floating-point input must fail");
    failures       += check(!sculk::jsonc::detail::parse_float_compat("1e99999", float_value), "out-of-range floating-point input must fail");
    float  float32  = 0;
    double float64  = 0;
    failures       += check(
        sculk::jsonc::detail::parse_float_compat("1.25e2", float32) && float32 == 125.0f
            && sculk::jsonc::detail::parse_float_compat("1.25e2", float64) && float64 == 125.0,
        "float and double parsing must use the available conversion path"
    );
#if defined(__MINGW32__) && defined(__GLIBCXX__) && __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
    failures += check(
        sculk::jsonc::detail::parse_float_compat("0.1", float_value) && float_value == 0.1L,
        "MinGW long double parsing must retain extended precision"
    );
    failures += check(
        !sculk::jsonc::detail::parse_float_compat("+1.0", float_value) && !sculk::jsonc::detail::parse_float_compat(" 1.0", float_value)
            && !sculk::jsonc::detail::parse_float_compat("1e-99999", float_value),
        "MinGW long double parsing must reject invalid or out-of-range input"
    );
    failures += check(
        sculk::jsonc::detail::parse_float_compat("1e400", float_value) && float_value == 1e400L
            && sculk::jsonc::detail::parse_float_compat("1e-400", float_value) && float_value == 1e-400L
            && sculk::jsonc::detail::parse_float_compat("1e-4950", float_value) && float_value == 1e-4950L,
        "MinGW long double parsing must support its extended range and subnormal values"
    );
    failures += check(
        sculk::jsonc::detail::parse_float_compat("-0.0e-9999", float_value) && float_value == 0.0L && std::signbit(float_value),
        "MinGW long double parsing must preserve negative zero"
    );
    const int previous_rounding  = std::fegetround();
    failures                    += check(previous_rounding != -1 && std::fesetround(FE_DOWNWARD) == 0, "rounding mode must be configurable");
    failures                    += check(
        sculk::jsonc::detail::parse_float_compat("0.1", float_value) && float_value == 0.1L && std::fegetround() == FE_DOWNWARD,
        "MinGW long double parsing must round to nearest and restore the caller's rounding mode"
    );
    if (previous_rounding != -1) { failures += check(std::fesetround(previous_rounding) == 0, "rounding mode must be restored"); }
    const int previous_thread_locale = _configthreadlocale(_ENABLE_PER_THREAD_LOCALE);
    if (previous_thread_locale == -1) { return failures + check(false, "thread locale must be configurable"); }
    const char* const locale_before = std::setlocale(LC_NUMERIC, nullptr);
    if (locale_before == nullptr) { std::abort(); }
    const std::string saved_mingw_locale  = locale_before;
    const char* const german_locale       = std::setlocale(LC_NUMERIC, "German_Germany.1252");
    failures                             += check(german_locale != nullptr, "German numeric locale must be available");
    if (german_locale != nullptr) {
        failures += check(
            sculk::jsonc::detail::parse_float_compat("0.1", float_value) && float_value == 0.1L
                && std::string_view(std::localeconv()->decimal_point) == "," && _configthreadlocale(0) == _ENABLE_PER_THREAD_LOCALE,
            "MinGW long double parsing must preserve the caller's thread locale"
        );
    }
    failures += check(std::setlocale(LC_NUMERIC, saved_mingw_locale.c_str()) != nullptr, "thread numeric locale must be restored");
    failures += check(_configthreadlocale(previous_thread_locale) != -1, "thread locale mode must be restored");
    failures += check(
        sculk::jsonc::detail::parse_float_compat("0.1", float_value) && float_value == 0.1L && _configthreadlocale(0) == previous_thread_locale,
        "MinGW long double parsing must restore the original thread locale mode"
    );
#endif
#ifdef __APPLE__
    const auto* current_locale = std::setlocale(LC_NUMERIC, nullptr);
    if (current_locale == nullptr) { return failures + check(false, "current numeric locale must be available"); }
    const std::string saved_locale   = current_locale;
    bool              changed_locale = false;
    for (const char* locale : {"de_DE.UTF-8", "fr_FR.UTF-8"}) {
        if (std::setlocale(LC_NUMERIC, locale) != nullptr) {
            changed_locale = true;
            break;
        }
    }
    failures += check(changed_locale, "a non-C numeric locale must be available to test Apple fallback");
    failures += check(
        sculk::jsonc::detail::parse_float_c_locale("1.25e2", float_value) && float_value == 125.0L,
        "Apple fallback must parse JSON decimals independently of the global numeric locale"
    );
    failures            += check(!sculk::jsonc::detail::parse_float_c_locale("", float_value), "Apple fallback must reject empty input");
    failures            += check(!sculk::jsonc::detail::parse_float_c_locale("1.25x", float_value), "Apple fallback must reject trailing input");
    failures            += check(!sculk::jsonc::detail::parse_float_c_locale("1e99999", float_value), "Apple fallback must reject overflow");
    const auto decimal   = json::from_any_float("1.25", true);
    const auto overflow  = json::from_any_float("1.25e99999", true);
    const auto precise   = json::from_any_float("1.23456789012345678901234567890123456789", true);
    failures += check(decimal && decimal->is_number_normal_float(), "locale-independent JSON float must retain its numeric representation");
    failures += check(overflow && overflow->is_number_high_precision_float(), "overflow must retain its textual representation");
    failures += check(precise && precise->is_number_high_precision_float(), "high-precision input must retain its textual representation");
    failures += check(!json::from_any_float("1.25x").has_value(), "invalid floating-point input must be rejected");
    failures += check(std::setlocale(LC_NUMERIC, saved_locale.c_str()) != nullptr, "numeric locale must be restored");
#endif
    failures += check(!json::from_any_int("").has_value(), "empty integer text must not create an invalid numeric value");
    failures += check(!json::from_any_number("").has_value(), "empty number text must not create an invalid numeric value");
    failures += check(
        sculk::jsonc::detail::basic_big_integer::from_text("18446744073709551616").has_value(),
        "valid integer text must create a big-integer representation"
    );
    failures += check(
        !sculk::jsonc::detail::basic_big_integer::from_text("1.0").has_value()
            && !sculk::jsonc::detail::basic_big_integer::from_text("01").has_value()
            && !sculk::jsonc::detail::basic_big_integer::from_text("1x").has_value(),
        "invalid integer text must not create a big-integer representation"
    );
    failures += check(
        sculk::jsonc::detail::basic_high_precision_float::from_text("1.25e9999").has_value(),
        "valid floating-point text must create a high-precision representation"
    );
    failures += check(
        !sculk::jsonc::detail::basic_high_precision_float::from_text("1").has_value()
            && !sculk::jsonc::detail::basic_high_precision_float::from_text("1.0x").has_value(),
        "invalid floating-point text must not create a high-precision representation"
    );
    failures += check_objects<sculk::jsonc::ordered_json>(true);
    failures += check_objects<sculk::jsonc::sorted_json>(false);
    failures += check_objects<sculk::jsonc::ordered_jsonc>(true);
    failures += check_objects<sculk::jsonc::sorted_jsonc>(false);
    failures += check_order_conversion();
    failures += check_json_default_order();
    failures += check_jsonc_default_order();
    failures += check_sorted_iterator_stability();
    failures += check_merge_operations<sculk::jsonc::ordered_json>();
    failures += check_merge_operations<sculk::jsonc::sorted_json>();
    failures += check_merge_operations<sculk::jsonc::ordered_jsonc>();
    failures += check_merge_operations<sculk::jsonc::sorted_jsonc>();
#ifndef JSONC_NO_EXCEPTION
    failures += check_allocation_exceptions();
#endif
    failures += check_parse_depth<sculk::jsonc::ordered_json>();
    failures += check_parse_depth<sculk::jsonc::sorted_json>();
    failures += check_parse_depth<sculk::jsonc::ordered_jsonc>();
    failures += check_parse_depth<sculk::jsonc::sorted_jsonc>();
    failures += check_parse_validation<sculk::jsonc::ordered_json>();
    failures += check_parse_validation<sculk::jsonc::sorted_json>();
    failures += check_parse_validation<sculk::jsonc::ordered_jsonc>();
    failures += check_parse_validation<sculk::jsonc::sorted_jsonc>();
    failures += check_parse_diagnostics<sculk::jsonc::ordered_json>();
    failures += check_parse_diagnostics<sculk::jsonc::sorted_json>();
    failures += check_parse_diagnostics<sculk::jsonc::ordered_jsonc>();
    failures += check_parse_diagnostics<sculk::jsonc::sorted_jsonc>();
    failures += check_value_diagnostics<sculk::jsonc::ordered_json>();
    failures += check_value_diagnostics<sculk::jsonc::sorted_json>();
    failures += check_value_diagnostics<sculk::jsonc::ordered_jsonc>();
    failures += check_value_diagnostics<sculk::jsonc::sorted_jsonc>();
    failures += check_diagnostic([] { return sculk::jsonc::json::parse("/* comment */1"); }, {"byte offset 0", "comments are not allowed"});
    failures += check_error_paths<sculk::jsonc::ordered_json>();
    failures += check_error_paths<sculk::jsonc::sorted_json>();
    failures += check_error_paths<sculk::jsonc::ordered_jsonc>();
    failures += check_error_paths<sculk::jsonc::sorted_jsonc>();
    failures += check_serialization_errors<sculk::jsonc::ordered_json>();
    failures += check_serialization_errors<sculk::jsonc::sorted_json>();
    failures += check_serialization_errors<sculk::jsonc::ordered_jsonc>();
    failures += check_serialization_errors<sculk::jsonc::sorted_jsonc>();
    failures += check_nested_comment_serialization<sculk::jsonc::ordered_jsonc>();
    failures += check_nested_comment_serialization<sculk::jsonc::sorted_jsonc>();
    failures += check_comment_serialization_safety<sculk::jsonc::ordered_jsonc>();
    failures += check_comment_serialization_safety<sculk::jsonc::sorted_jsonc>();
    failures += check_block_comment_roundtrip<sculk::jsonc::ordered_jsonc>();
    failures += check_block_comment_roundtrip<sculk::jsonc::sorted_jsonc>();
    failures += check_empty_comment_lines<sculk::jsonc::ordered_jsonc>();
    failures += check_empty_comment_lines<sculk::jsonc::sorted_jsonc>();
    failures += check_scientific_number_parsing<sculk::jsonc::ordered_json>();
    failures += check_scientific_number_parsing<sculk::jsonc::sorted_json>();
    failures += check_scientific_number_parsing<sculk::jsonc::ordered_jsonc>();
    failures += check_scientific_number_parsing<sculk::jsonc::sorted_jsonc>();
    failures += check_float_precision<sculk::jsonc::ordered_json>();
    failures += check_float_precision<sculk::jsonc::sorted_json>();
    failures += check_float_precision<sculk::jsonc::ordered_jsonc>();
    failures += check_float_precision<sculk::jsonc::sorted_jsonc>();
    failures += check_string_escaping<sculk::jsonc::ordered_json>();
    failures += check_string_escaping<sculk::jsonc::sorted_json>();
    failures += check_string_escaping<sculk::jsonc::ordered_jsonc>();
    failures += check_string_escaping<sculk::jsonc::sorted_jsonc>();
    json::object_type object;
    member_or_insert(object, "first")   = 1;
    member_or_insert(object, "second")  = 2;
    failures                           += check(object.erase("first"), "existing key must be reported as removed");
    failures                           += check(!object.erase("missing"), "missing key must not be reported as removed");
    failures                           += check(object.size() == 1 && object.key_index(0) == "second", "removal must preserve remaining order");
    auto copied                         = object;
    member_or_insert(copied, "third")   = 3;
    failures += check(object.size() == 1 && copied.key_index(1) == "third", "copied objects must be independent and ordered");
    copied.clear();
    failures += check(copied.empty() && object.size() == 1, "clearing a copy must not affect its source");
    json::object_type unicode;
    member_or_insert(unicode, "\xc3\xa9")  = 1;
    failures                              += check(
        dump_text(unicode, -1, false, true).find("\xc3\xa9") != std::string::npos,
        "non-ASCII object keys must remain UTF-8 when ensure_ascii is false"
    );
    failures += check(
        dump_text(unicode, 0, true, true).find("\\u00e9") != std::string::npos,
        "non-ASCII object keys must be escaped when ensure_ascii is true"
    );
    const std::string valid_utf8  = "\xc2\x80\xe0\xa0\x80\xed\x9f\xbf\xf0\x90\x80\x80\xf4\x8f\xbf\xbf";
    failures                     += check(
        dump_text(json(valid_utf8), -1, true) == R"("\u0080\u0800\ud7ff\ud800\udc00\udbff\udfff")",
        "valid UTF-8 boundaries must be escaped correctly"
    );
    for (const std::string_view invalid : {"\xf0", "\xe2\x82", "\x80", "\xc0\x80", "\xe2\x28\xa1", "\xed\xa0\x80", "\xf4\x90\x80\x80"}) {
        failures += check(!sculk::jsonc::detail::valid_utf8(invalid), "malformed UTF-8 must be rejected");
    }

#ifdef JSONC_NO_EXCEPTION
    auto valid  = json::parse(R"({"first":1,"second":2})");
    failures   += check(valid.has_value(), "valid input must parse");
    if (valid) { failures += check(dump_text(*valid, -1) == R"({"first":1,"second":2})", "serialization must preserve object order"); }
    auto commented  = sculk::jsonc::ordered_jsonc::parse("{\n// key comment\n\"first\":1,\"second\":[true,null]}");
    failures       += check(commented.has_value(), "valid JSONC input must parse");
    if (commented) { failures += check_jsonc(*commented); }
#else
    auto valid  = json::parse(R"({"first":1,"second":2})");
    failures   += check(dump_text(valid, -1) == R"({"first":1,"second":2})", "serialization must preserve object order");
    failures   += check_jsonc(sculk::jsonc::ordered_jsonc::parse("{\n// key comment\n\"first\":1,\"second\":[true,null]}"));
#endif

#ifdef JSONC_USE_EXPECTED
    auto invalid  = json::parse("{");
    failures     += check(!invalid, "invalid input must fail");
    if (!invalid) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures +=
            check(invalid.error().error_code() == sculk::jsonc::parse_error_code::unterminated_object, "invalid input must report parse_error");
#else
        failures +=
            check(invalid.error().error_code() == sculk::jsonc::parse_error_code::unterminated_object, "invalid input must report parse_error");
#endif
    }
    auto invalid_nested  = json::parse(R"({"a":[0,{"b":"\uZZZZ"}]})");
    failures            += check(!invalid_nested, "invalid nested Unicode must fail");
    if (!invalid_nested) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures += check(
            invalid_nested.error().error_code() == sculk::jsonc::parse_error_code::invalid_unicode_escape,
            "nested parse error code must be preserved"
        );
#else
        failures += check(
            invalid_nested.error().error_code() == sculk::jsonc::parse_error_code::invalid_unicode_escape
                && invalid_nested.error().message().find("expected four hexadecimal digits") != std::string::npos,
            "nested parse error details must be preserved"
        );
#endif
    }
    auto invalid_key  = json::parse(R"({"\uZZZZ":1})");
    failures         += check(!invalid_key, "invalid Unicode in an object key must fail");
    if (!invalid_key) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures += check(
            invalid_key.error().error_code() == sculk::jsonc::parse_error_code::invalid_unicode_escape,
            "invalid key must retain parse error code"
        );
#else
        failures += check(
            invalid_key.error().message().find("byte offset 4") != std::string::npos
                && invalid_key.error().message().find("expected four hexadecimal digits") != std::string::npos,
            "invalid key must retain its diagnostic"
        );
#endif
    }
    auto missing  = object.at("missing");
    failures     += check(!missing, "missing key must fail");
    if (!missing) {
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
        failures += check(missing.error().category() == sculk::jsonc::error_type::key_error, "missing key must report key_error");
#else
        failures += check(missing.error().category() == sculk::jsonc::error_type::key_error, "missing key must report key_error");
#endif
    }
#elif defined(JSONC_NO_EXCEPTION)
    failures += check(!json::parse("{"), "invalid input must return an empty optional");
    failures += check(!json::parse(R"({"a":[0,{"b":"\uZZZZ"}]})"), "invalid nested Unicode must return an empty optional");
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
    } catch (const sculk::jsonc::parse_error&) { parse_error = true; }
    failures       += check(parse_error, "invalid input must throw parse_error");
    failures       += check(unwound, "exceptions must unwind local objects");
    bool key_error  = false;
    try {
        (void)object.at("missing");
    } catch (const sculk::jsonc::key_error&) { key_error = true; }
    failures += check(key_error, "missing key must throw key_error");
#endif
    return failures == 0 ? 0 : 1;
}