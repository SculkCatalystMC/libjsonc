// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "config.hpp"
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
#include <optional>
#endif

#ifdef JSONC_USE_EXPECTED
#include <expected>
#include <functional>
#endif

#ifndef JSONC_NO_EXCEPTION
#include <stdexcept>
#endif

namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail {

inline std::string diagnostic_quote(std::string_view text) {
    std::string           result{"\""};
    constexpr std::size_t limit = 64;
    for (const char byte : text.substr(0, limit)) {
        const auto c = static_cast<unsigned char>(byte);
        switch (c) {
        case '"':
            result += "\\\"";
            break;
        case '\\':
            result += "\\\\";
            break;
        case '\n':
            result += "\\n";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\t':
            result += "\\t";
            break;
        default:
            if (c < 0x20 || c >= 0x7F) {
                result += std::format("\\x{:02X}", c);
            } else {
                result.push_back(static_cast<char>(c));
            }
        }
    }
    if (text.size() > limit) { result += "..."; }
    result.push_back('"');
    return result;
}

inline std::string diagnostic_token(std::string_view input) { return input.empty() ? "end of input" : diagnostic_quote(input.substr(0, 1)); }

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail


namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE {

/** Stable categories shared by exceptions and expected-mode errors. */
enum class error_type : std::uint8_t {
    out_of_range        = 0,
    type_error          = 1,
    key_error           = 2,
    parse_error         = 3,
    serialization_error = 4,
    invalid_state       = 5,
};

/** Stable reasons for the point at which parsing stopped. */
enum class parse_error_code : std::uint8_t {
    expected_value            = 1,
    invalid_literal           = 2,
    invalid_number            = 3,
    trailing_input            = 4,
    trailing_comma            = 5,
    expected_object_key       = 6,
    expected_colon            = 7,
    expected_array_separator  = 8,
    expected_object_separator = 9,
    unterminated_array        = 10,
    unterminated_object       = 11,
    unterminated_string       = 12,
    invalid_escape            = 13,
    invalid_unicode_escape    = 14,
    invalid_surrogate         = 15,
    invalid_comment           = 16,
    unterminated_comment      = 17,
    comments_not_allowed      = 18,
    unexpected_end_marker     = 19,
    max_depth_exceeded        = 20,
};

/** Stable reasons why serialization could not complete. */
enum class serialization_error_code : std::uint8_t {
    invalid_utf8              = 1,
    invalid_comment_marker    = 2,
    invalid_comment_character = 3,
    non_finite_number         = 4,
};

// Keep category() a non-static member consistently across all error information types.
// NOLINTBEGIN(readability-convert-member-functions-to-static)
#ifndef JSONC_NO_EXCEPTION
/**
 * Exception reported for an out-of-range index when exceptions are enabled.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class out_of_range : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
    [[nodiscard]] error_type category() const noexcept { return error_type::out_of_range; }
};

/**
 * Exception reported when an operation is incompatible with a value's type.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class type_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
    [[nodiscard]] error_type category() const noexcept { return error_type::type_error; }
};

/**
 * Exception reported when an object key or its comment record is unavailable.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class key_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
    [[nodiscard]] error_type category() const noexcept { return error_type::key_error; }
};

/** Exception reported when a failed mutation leaves a JSON value without an active alternative. */
class invalid_state : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
    [[nodiscard]] error_type category() const noexcept { return error_type::invalid_state; }
};

/**
 * Exception reported for malformed input, with a specific parse error code.
 */
class parse_error : public std::runtime_error {
public:
    parse_error(parse_error_code code, std::string_view message) : std::runtime_error(std::string(message)), error_code_(code) {}

    [[nodiscard]] error_type       category() const noexcept { return error_type::parse_error; }
    [[nodiscard]] parse_error_code error_code() const noexcept { return error_code_; }

private:
    parse_error_code error_code_{};
};

/** Exception reported for invalid UTF-8 or comments that cannot be serialized safely. */
class serialization_error : public std::runtime_error {
public:
    serialization_error(serialization_error_code code, std::string_view message) : std::runtime_error(std::string(message)), error_code_(code) {}

    [[nodiscard]] error_type               category() const noexcept { return error_type::serialization_error; }
    [[nodiscard]] serialization_error_code error_code() const noexcept { return error_code_; }

private:
    serialization_error_code error_code_{};
};

#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) throw TYPE(EXCEPTION)
#define JSONC_DETAIL_PARSE_ERROR(CODE, ERROR)         throw parse_error(parse_error_code::CODE, std::format("jsonc parse error: {}", ERROR))
#define JSONC_DETAIL_SERIALIZATION_ERROR(CODE, ERROR) throw serialization_error(CODE, ERROR)
#define JSONC_RESULT(...)                             __VA_ARGS__
#define JSONC_PARSE_RESULT(...)                       __VA_ARGS__
#define JSONC_SERIALIZATION_RESULT(...)               __VA_ARGS__
#define JSONC_DETAIL_MAKE_RESULT(...)                 __VA_ARGS__
#define JSONC_DETAIL_MAKE_VOID_RESULT()
#elif defined(JSONC_USE_EXPECTED)
/** Error information for type, key, range, and invalid-state errors. */
class generic_error_info {
public:
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    explicit generic_error_info(error_type type, std::string_view message) : type_(type), message_(message) {}
    [[nodiscard]] const std::string& message() const noexcept { return message_; }
#else
    explicit generic_error_info(error_type type) noexcept : type_(type) {}
#endif
    [[nodiscard]] error_type category() const noexcept { return type_; }

private:
    error_type type_;
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    std::string message_;
#endif
};

/** Parse error information, including its specific reason. */
class parse_error_info {
public:
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    explicit parse_error_info(parse_error_code code, std::string_view message) : code_(code), message_(message) {}
    [[nodiscard]] const std::string& message() const noexcept { return message_; }
#else
    explicit parse_error_info(parse_error_code code) noexcept : code_(code) {}
#endif
    [[nodiscard]] error_type       category() const noexcept { return error_type::parse_error; }
    [[nodiscard]] parse_error_code error_code() const noexcept { return code_; }

private:
    parse_error_code code_;
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    std::string message_;
#endif
};

/** Serialization error information, including its specific reason. */
class serialization_error_info {
public:
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    explicit serialization_error_info(serialization_error_code code, std::string_view message) : code_(code), message_(message) {}
    [[nodiscard]] const std::string& message() const noexcept { return message_; }
#else
    explicit serialization_error_info(serialization_error_code code) noexcept : code_(code) {}
#endif
    [[nodiscard]] error_type               category() const noexcept { return error_type::serialization_error; }
    [[nodiscard]] serialization_error_code error_code() const noexcept { return code_; }

private:
    serialization_error_code code_;
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    std::string message_;
#endif
};

// NOLINTEND(readability-convert-member-functions-to-static)
/** Expected result for ordinary operations; references are borrowed. */
template <typename T = void>
using result = std::expected<std::conditional_t<std::is_reference_v<T>, std::reference_wrapper<std::remove_reference_t<T>>, T>, generic_error_info>;
/** Expected result for parsing operations. */
template <typename T = void>
using parse_result =
    std::expected<std::conditional_t<std::is_reference_v<T>, std::reference_wrapper<std::remove_reference_t<T>>, T>, parse_error_info>;
/** Expected result for serialization operations. */
template <typename T = void>
using serialization_result =
    std::expected<std::conditional_t<std::is_reference_v<T>, std::reference_wrapper<std::remove_reference_t<T>>, T>, serialization_error_info>;

namespace detail {
using sculk::jsonc::parse_result;
using sculk::jsonc::result;
using sculk::jsonc::serialization_result;
template <typename T>
    requires(!std::is_void_v<T>)
[[nodiscard]] constexpr result<T> make_result(T&& t) noexcept(std::is_reference_v<T> || std::is_nothrow_constructible_v<result<T>, T&&>) {
    if constexpr (std::is_reference_v<T>) {
        static_assert(!std::is_rvalue_reference_v<T&&>, "make_result does not accept rvalue references");
        return result<T>{std::ref(t)};
    } else {
        return result<T>{std::forward<T>(t)};
    }
}
template <typename T = void>
    requires std::is_void_v<T>
[[nodiscard]] constexpr result<void> make_result() noexcept {
    return result<void>{};
}
} // namespace detail
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) return std::unexpected(generic_error_info(error_type::TYPE, EXCEPTION))
#define JSONC_DETAIL_PARSE_ERROR(CODE, ERROR)                                                                                                        \
    return std::unexpected(parse_error_info(parse_error_code::CODE, std::format("jsonc parse error: {}", ERROR)))
#define JSONC_DETAIL_SERIALIZATION_ERROR(CODE, ERROR) return std::unexpected(serialization_error_info(CODE, ERROR))
#else
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) return std::unexpected(generic_error_info(error_type::TYPE))
#define JSONC_DETAIL_PARSE_ERROR(CODE, ERROR)         return std::unexpected(parse_error_info(parse_error_code::CODE))
#define JSONC_DETAIL_SERIALIZATION_ERROR(CODE, ERROR) return std::unexpected(serialization_error_info(CODE))
#endif
#define JSONC_DETAIL_MAKE_RESULT(...)   detail::make_result(__VA_ARGS__)
#define JSONC_DETAIL_MAKE_VOID_RESULT() detail::make_result()
#define JSONC_RESULT(...)               detail::result<__VA_ARGS__>
#define JSONC_PARSE_RESULT(...)         detail::parse_result<__VA_ARGS__>
#define JSONC_SERIALIZATION_RESULT(...) detail::serialization_result<__VA_ARGS__>
#else
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) std::abort()
#define JSONC_DETAIL_PARSE_ERROR(CODE, ERROR)         return std::nullopt
#define JSONC_DETAIL_SERIALIZATION_ERROR(CODE, ERROR) std::abort()
#define JSONC_DETAIL_MAKE_RESULT(RESULT)              RESULT
#define JSONC_DETAIL_MAKE_VOID_RESULT()
#define JSONC_RESULT(...)               __VA_ARGS__
#define JSONC_PARSE_RESULT(...)         std::optional<__VA_ARGS__>
#define JSONC_SERIALIZATION_RESULT(...) __VA_ARGS__
#endif

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE

#define JSONC_DETAIL_OUT_OF_RANGE(ERROR) JSONC_DETAIL_THROW_EXCEPTION(out_of_range, ERROR)
#define JSONC_DETAIL_TYPE_ERROR(ERROR)   JSONC_DETAIL_THROW_EXCEPTION(type_error, ERROR)
#define JSONC_DETAIL_KEY_ERROR(ERROR)    JSONC_DETAIL_THROW_EXCEPTION(key_error, ERROR)

#if defined(JSONC_USE_EXPECTED)
#define JSONC_DETAIL_TRY_PARSE(EXPRESSION)                                                                                                           \
    do {                                                                                                                                             \
        auto jsonc_parse_result = (EXPRESSION);                                                                                                      \
        if (!jsonc_parse_result) { return std::unexpected(std::move(jsonc_parse_result).error()); }                                                  \
    } while (false)
#elif defined(JSONC_NO_EXCEPTION)
#define JSONC_DETAIL_TRY_PARSE(EXPRESSION)                                                                                                           \
    do {                                                                                                                                             \
        if (!(EXPRESSION)) { return std::nullopt; }                                                                                                  \
    } while (false)
#else
#define JSONC_DETAIL_TRY_PARSE(EXPRESSION) (void)(EXPRESSION)
#endif

#define JSONC_DETAIL_PARSE_ERROR_AT(CODE, CONTEXT, CURSOR, ERROR) JSONC_DETAIL_PARSE_ERROR(CODE, (CONTEXT).describe(CURSOR, ERROR))
