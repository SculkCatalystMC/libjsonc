// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#if !defined(JSONC_NO_EXCEPTION) && !defined(__cpp_exceptions) && !defined(__EXCEPTIONS) && !defined(_CPPUNWIND)                                     \
    && (defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER))
#define JSONC_NO_EXCEPTION
#endif

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
#include <optional>
#endif

#ifdef JSONC_USE_EXPECTED
#ifndef JSONC_NO_EXCEPTION
#define JSONC_NO_EXCEPTION
#endif
#include <expected>
#include <functional>
#endif

#ifndef JSONC_NO_EXCEPTION
#include <stdexcept>
#endif

namespace sculk::jsonc::inline abi_v2_0_0::detail {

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

} // namespace sculk::jsonc::inline abi_v2_0_0::detail


#ifndef JSONC_NO_EXCEPTION
namespace sculk::jsonc::inline abi_v2_0_0 {

/**
 * Exception reported for an out-of-range index when exceptions are enabled.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class out_of_range : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/**
 * Exception reported when an operation is incompatible with a value's type.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class type_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/**
 * Exception reported when an object key or its comment record is unavailable.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class key_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/**
 * Exception reported for malformed input when exceptions are enabled.
 * The inherited std::runtime_error constructors accept the diagnostic message.
 */
class parse_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/** Exception reported for invalid UTF-8 or comments that cannot be serialized safely. */
class serialization_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) throw TYPE(EXCEPTION)

#define JSONC_RESULT(...)             __VA_ARGS__
#define JSONC_DETAIL_MAKE_RESULT(...) __VA_ARGS__
#define JSONC_DETAIL_MAKE_VOID_RESULT()

} // namespace sculk::jsonc::inline abi_v2_0_0
#else
#ifdef JSONC_USE_EXPECTED
namespace sculk::jsonc::inline abi_v2_0_0 {

/** Error categories returned by expected-mode operations. */
enum class error_code : std::uint8_t {
    out_of_range        = 0, ///< An index is outside the valid range.
    type_error          = 1, ///< The value has an incompatible type.
    key_error           = 2, ///< A required key or key-comment record is absent.
    parse_error         = 3, ///< Input could not be parsed.
    serialization_error = 4, ///< Invalid UTF-8 or a comment that cannot be serialized safely.
};

#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
/**
 * Error information returned by expected-mode operations.
 * The message is owned by this object and remains valid for its lifetime.
 */
class ErrorInfo {
public:
    /**
     * Construct an error with an owned copy of its diagnostic.
     * @param error_code Category of the failed operation.
     * @param error_info Diagnostic text to copy.
     */
    explicit ErrorInfo(error_code code, std::string_view message) : error_code_(code), error_info_(message) {}

    /** Return the category of the failed operation. */
    [[nodiscard]] error_code code() const noexcept { return error_code_; }

    /** Return the owned diagnostic; the reference remains valid while this object is alive and unmodified. */
    [[nodiscard]] const std::string& message() const noexcept { return error_info_; }

private:
    error_code  error_code_;
    std::string error_info_;
};
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) return std::unexpected(ErrorInfo(error_code::TYPE, EXCEPTION))
#else
using ErrorInfo = error_code;
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) return std::unexpected(error_code::TYPE)
#endif

namespace detail {

/**
 * Result type used when JSONC_USE_EXPECTED is enabled.
 * @tparam T Success value type; references are represented by reference_wrapper
 *           and do not extend the lifetime of the referenced object.
 */
template <typename T = void>
using Result = std::expected<std::conditional_t<std::is_reference_v<T>, std::reference_wrapper<std::remove_reference_t<T>>, T>, ErrorInfo>;

/**
 * Construct a successful result from a value or lvalue reference.
 * @tparam T Deduced value or reference type.
 * @param t Value to forward; references remain borrowed.
 * @return Successful result containing the value or reference wrapper.
 */
template <typename T>
    requires(!std::is_void_v<T>)
[[nodiscard]] constexpr Result<T> make_result(T&& t) noexcept(std::is_reference_v<T> || std::is_nothrow_constructible_v<Result<T>, T&&>) {
    if constexpr (std::is_reference_v<T>) {
        static_assert(!std::is_rvalue_reference_v<T&&>, "make_result does not accept rvalue references");
        return Result<T>{std::ref(t)};
    } else {
        return Result<T>{std::forward<T>(t)};
    }
}
/**
 * Construct a successful result for an operation returning no value.
 * @tparam T Must be void.
 * @return Successful void result.
 */
template <typename T = void>
    requires std::is_void_v<T>
[[nodiscard]] constexpr Result<void> make_result() noexcept {
    return Result<void>{};
}

#define JSONC_DETAIL_MAKE_RESULT(...)   make_result(__VA_ARGS__)
#define JSONC_DETAIL_MAKE_VOID_RESULT() make_result()
#define JSONC_RESULT(...)               detail::Result<__VA_ARGS__>

} // namespace detail
} // namespace sculk::jsonc::inline abi_v2_0_0

#else
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) std::abort()

#define JSONC_DETAIL_MAKE_RESULT(RESULT) RESULT
#define JSONC_DETAIL_MAKE_VOID_RESULT()
#define JSONC_RESULT(...) __VA_ARGS__
#endif
#endif

#define JSONC_DETAIL_OUT_OF_RANGE(ERROR) JSONC_DETAIL_THROW_EXCEPTION(out_of_range, ERROR)
#define JSONC_DETAIL_TYPE_ERROR(ERROR)   JSONC_DETAIL_THROW_EXCEPTION(type_error, ERROR)
#define JSONC_DETAIL_KEY_ERROR(ERROR)    JSONC_DETAIL_THROW_EXCEPTION(key_error, ERROR)
#if !defined(JSONC_NO_EXCEPTION) || defined(JSONC_USE_EXPECTED)
#define JSONC_DETAIL_PARSE_ERROR(ERROR) JSONC_DETAIL_THROW_EXCEPTION(parse_error, std::format("jsonc parse error: {}", ERROR))
#define JSONC_PARSE_RESULT(...)         JSONC_RESULT(__VA_ARGS__)
#else
#define JSONC_DETAIL_PARSE_ERROR(ERROR) return std::nullopt
#define JSONC_PARSE_RESULT(...)         std::optional<__VA_ARGS__>
#endif

#define JSONC_DETAIL_SERIALIZATION_ERROR(ERROR) JSONC_DETAIL_THROW_EXCEPTION(serialization_error, ERROR)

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

#define JSONC_DETAIL_PARSE_ERROR_AT(CONTEXT, CURSOR, ERROR) JSONC_DETAIL_PARSE_ERROR((CONTEXT).describe(CURSOR, ERROR))
