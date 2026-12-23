// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <sculk/jsonc/libjsonc.hpp>
#include <string>
#include <type_traits>
#include <vector>

using sculk::jsonc::json;
using sculk::jsonc::detail::basic_big_integer;
using sculk::jsonc::detail::basic_high_precision_float;

#ifdef JSONC_USE_EXPECTED
static_assert(!std::is_convertible_v<json, int>);
static_assert(!std::is_convertible_v<json, double>);
static_assert(!std::is_convertible_v<json, std::string>);
static_assert(!std::is_convertible_v<json, std::vector<json>>);
static_assert(!std::is_convertible_v<json, std::map<std::string, json>>);
#else
static_assert(std::is_convertible_v<json, int>);
static_assert(std::is_convertible_v<json, std::string>);
static_assert(std::is_convertible_v<json, std::vector<json>>);
static_assert(std::is_convertible_v<json, std::map<std::string, json>>);
static_assert(static_cast<int>(json(12)) == 12);
static_assert(static_cast<bool>(json(0)) == false);
#endif
static_assert(std::is_convertible_v<json, sculk::jsonc::ordered_json>);
static_assert(std::is_convertible_v<const json&, sculk::jsonc::ordered_json>);
static_assert(std::is_convertible_v<json&, sculk::jsonc::ordered_json>);
static_assert(std::is_convertible_v<const sculk::jsonc::ordered_json&, json>);

namespace {
int failures = 0;

#ifdef JSONC_USE_EXPECTED
struct range_only {
    std::vector<json> values;
    template <typename Iterator>
    range_only(Iterator first, Iterator last) : values(std::move(first), std::move(last)) {}
    auto begin() { return values.begin(); }
    auto end() { return values.end(); }
};
#endif

void check(bool valid, const char* name) {
    if (!valid) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "%s\n", name);
        ++failures;
    }
}

json decimal(std::string_view text) {
    auto number = basic_high_precision_float::from_text(text);
    if (!number) { std::abort(); }
    return {*number};
}

json integer(std::string_view text) {
    auto number = basic_big_integer::from_text(text);
    if (!number) { std::abort(); }
    return {*number};
}

template <typename T>
T get(const json& value) {
#ifdef JSONC_USE_EXPECTED
    auto result = value.get<T>();
    if (!result) { std::abort(); }
    return *result;
#else
    return value.get<T>();
#endif
}

template <typename T>
void rejected(const json& value, const char* name) {
#ifdef JSONC_USE_EXPECTED
    const auto result = value.get<T>();
    check(!result && result.error().category() == sculk::jsonc::error_type::out_of_range, name);
#elif !defined(JSONC_NO_EXCEPTION)
    try {
        (void)value.get<T>();
        check(false, name);
    } catch (const sculk::jsonc::out_of_range&) {
    } catch (...) { check(false, name); }
#else
    (void)value;
    (void)name;
#endif
}
} // namespace

void trigger_numeric_abort(std::string_view probe) {
#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
    if (probe == "negative-unsigned") { (void)json(-0.5).get<unsigned>(); }
    if (probe == "nonfinite-bool") { (void)json(std::numeric_limits<long double>::infinity()).get<bool>(); }
    if (probe == "text-overflow") { (void)decimal("18446744073709551616.0").get<unsigned long long>(); }
    if (probe == "null-string") { (void)json(static_cast<const char*>(nullptr)); }
    if (probe == "null-string-assignment") {
        json value;
        value = static_cast<const char*>(nullptr);
    }
    if (probe == "implicit-overflow") {
        unsigned result = json(-0.5);
        (void)result;
    }
#else
    (void)probe;
#endif
}

int check_numeric_conversions() {
    const char* text_pointer = "text";
    const json  literal("text");
    const json  pointer(text_pointer);
    const json  null_value(nullptr);
    check(literal.is_string() && pointer.is_string() && null_value.is_null(), "string pointers and nullptr construct the correct types");
    check(get<json::string_type>(literal) == "text" && get<json::string_type>(pointer) == "text", "string pointer construction preserves text");
    const json source = json::object({
        {"first", json::array({1, 2})}
    });
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): materialize the cross-configuration conversion under test.
    const sculk::jsonc::ordered_json converted = source;
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): materialize the conversion back to the original configuration.
    const json round_trip = converted;
    check(round_trip == source, "implicit conversion between JSON configurations");
    const auto explicit_conversion = source.operator sculk::jsonc::ordered_json();
    check(json(explicit_conversion) == source, "explicit JSON configuration conversion operator");

#ifdef JSONC_USE_EXPECTED
    const auto numbers = json::array({1, 2.75, true}).get<std::vector<int>>();
    check(numbers && *numbers == std::vector<int>({1, 2, 1}), "expected vector element conversion");
    const auto mapping = json::object({
                                          {"a", 1   },
                                          {"b", 2.75}
    })
                             .get<std::map<std::string, int>>();
    check(
        mapping
            && *mapping
                   == std::map<std::string, int>({
                       {"a", 1},
                       {"b", 2}
    }),
        "expected map value conversion"
    );
    const auto nested = json::array({
                                        json::object({{"a", 3}}
                                        )
    })
                            .get<std::vector<std::map<std::string, int>>>();
    check(nested && nested->size() == 1 && nested->front().at("a") == 3, "expected nested conversion");
    const json array  = json::array({
        1,
        json::object({{"a", 2}}
        )
    });
    const auto copies = array.get<std::vector<json>>();
    check(
        copies && copies->size() == 2
            && copies->at(1)
                   == json::object({
                       {"a", 2}
    }),
        "expected JSON element copies"
    );
    const auto configs = array.get<std::vector<sculk::jsonc::ordered_json>>();
    check(
        configs && configs->size() == 2
            && json(configs->at(1))
                   == json::object({
                       {"a", 2}
    }),
        "expected JSON configuration element copies"
    );
    const auto object_copies = source.get<std::map<std::string, json>>();
    check(object_copies && object_copies->at("first") == json::array({1, 2}), "expected JSON mapped copies");
    const auto fallback = array.get<range_only>();
    check(
        fallback && fallback->values.size() == 2
            && fallback->values.at(1)
                   == json::object({
                       {"a", 2}
    }),
        "expected original range constructor"
    );

    const auto bad_element = json::array({1, "wrong"}).get<std::vector<int>>();
    check(!bad_element && bad_element.error().category() == sculk::jsonc::error_type::type_error, "expected vector element type failure");
    const auto bad_mapped = json::object({
                                             {"valid",   1 },
                                             {"invalid", -1}
    })
                                .get<std::map<std::string, unsigned>>();
    check(!bad_mapped && bad_mapped.error().category() == sculk::jsonc::error_type::out_of_range, "expected map value range failure");
    const auto bad_nested = json::array(
                                {
                                    json::object({{"a", json::array({1, "wrong"})}}
                                    )
    }
    ).get<std::vector<std::map<std::string, std::vector<int>>>>();
    check(!bad_nested && bad_nested.error().category() == sculk::jsonc::error_type::type_error, "expected nested element failure propagation");
#endif
    check(get<int>(json(12.75)) == 12, "positive truncation");
    check(get<int>(json(-12.75)) == -12, "negative truncation");
    check(get<int>(decimal("12.75")) == 12, "text truncation");
    check(get<int>(decimal("-0.5")) == 0, "text negative fraction");
    check(get<unsigned>(json(-0.0)) == 0, "negative zero");
    check(get<unsigned>(decimal("-0.0")) == 0, "text negative zero");
    check(!get<bool>(decimal("-0.000e999999999999999999999")), "text zero with huge exponent");
    check(get<bool>(decimal("1e-999999999999999999999")), "nonzero text below machine range");
    check(!get<bool>(json(0)) && get<bool>(json(-2)), "numeric boolean conversion");
    check(get<int>(json(true)) == 1 && get<double>(json(false)) == 0, "boolean numeric conversion");
    check(get<unsigned long long>(integer("18446744073709551615")) == std::numeric_limits<unsigned long long>::max(), "exact uint64 maximum");
    check(get<unsigned long long>(decimal("18446744073709551615.0")) == std::numeric_limits<unsigned long long>::max(), "decimal uint64 maximum");
    check(get<long long>(decimal("-9223372036854775808.0")) == std::numeric_limits<long long>::lowest(), "decimal int64 minimum");
    check(
        get<char8_t>(json(65)) == u8'A' && get<char16_t>(json(65)) == u'A' && get<char32_t>(json(65)) == U'A' && get<wchar_t>(json(65)) == L'A',
        "character arithmetic targets"
    );
    check(get<signed char>(decimal("127.0")) == 127, "small signed maximum");
    check(get<unsigned char>(decimal("255.0")) == 255, "small unsigned maximum");
    check(get<float>(decimal("16777217.0")) == 16777216.0f, "allowed rounding");
    check(get<float>(decimal("1e-45")) == std::numeric_limits<float>::denorm_min(), "text conversion preserves float subnormal");
    check(get<double>(decimal("5e-324")) == std::numeric_limits<double>::denorm_min(), "text conversion preserves double subnormal");
    check(get<float>(decimal("1e-999999999999999999999")) == 0, "allowed extreme underflow");
    check(std::signbit(get<float>(decimal("-1e-999999999999999999999"))), "underflow preserves sign");
    check(
        get<double>(decimal("-1e-999999999999999999999")) == 0 && std::signbit(get<double>(decimal("-1e-999999999999999999999"))),
        "double underflow preserves sign"
    );
    check(
        get<long double>(decimal("-1e-999999999999999999999")) == 0 && std::signbit(get<long double>(decimal("-1e-999999999999999999999"))),
        "long double underflow preserves sign"
    );
    check(get<float>(decimal("340282346638528859811704183484516925440.0")) == std::numeric_limits<float>::max(), "exact float maximum");
    rejected<unsigned>(json(-0.5), "negative floating to unsigned");
    rejected<unsigned>(decimal("-0.5"), "negative textual floating to unsigned");
    rejected<unsigned>(json(-1), "negative integral to unsigned");
    rejected<signed char>(json(127.5), "range check before truncation");
    rejected<signed char>(decimal("127.0000000000000000000001"), "exact small upper boundary");
    rejected<long long>(decimal("9223372036854775807.00000000000000001"), "exact int64 upper boundary");
    rejected<long long>(decimal("-9223372036854775808.00000000000000001"), "exact int64 lower boundary");
    rejected<unsigned long long>(integer("18446744073709551616"), "uint64 integer overflow");
    rejected<unsigned long long>(decimal("18446744073709551615.00000000000000001"), "exact uint64 upper boundary");
    rejected<unsigned long long>(json(18446744073709551616.0L), "rounded machine upper bound");
    rejected<int>(decimal("1e999999999999999999999"), "huge exponent integer overflow");
    rejected<float>(decimal("340282346638528859811704183484516925440.00000000001"), "exact float upper boundary");
    rejected<float>(decimal("1e999999999999999999999"), "huge exponent floating overflow");
    const json infinity(std::numeric_limits<long double>::infinity());
    const json nan(std::numeric_limits<long double>::quiet_NaN());
    check(std::isinf(get<long double>(infinity)), "same-type infinity");
    check(std::isnan(get<long double>(nan)), "same-type nan");
    rejected<int>(infinity, "infinite integer conversion");
    rejected<bool>(nan, "nan boolean conversion");
    rejected<bool>(infinity, "infinite boolean conversion");
    rejected<float>(infinity, "nonfinite narrowing conversion");
#ifndef JSONC_USE_EXPECTED
    int implicit = json(12.75);
    check(implicit == 12, "implicit truncation shares get");
#ifndef JSONC_NO_EXCEPTION
    try {
        unsigned invalid = json(-0.5);
        (void)invalid;
        check(false, "implicit range rejection");
    } catch (const sculk::jsonc::out_of_range&) {}
#endif
#endif
    return failures;
}
