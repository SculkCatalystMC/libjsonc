// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <cstdint>
#include <format>
#include <type_traits>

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


#ifndef JSONC_NO_EXCEPTION
namespace sculk::jsonc::inline abi_v2_0_0::detail {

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

/** Exception reported when serializing invalid UTF-8 with ASCII escaping. */
class serialization_error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) throw TYPE(EXCEPTION)

#define JSONC_RESULT(...)             __VA_ARGS__
#define JSONC_DETAIL_MAKE_RESULT(...) __VA_ARGS__
#define JSONC_DETAIL_MAKE_VOID_RESULT()

} // namespace sculk::jsonc::inline abi_v2_0_0::detail
#else
#ifdef JSONC_USE_EXPECTED
namespace sculk::jsonc::inline abi_v2_0_0::detail {

/** Error categories returned by expected-mode operations. */
enum class error_code : std::uint8_t {
    out_of_range        = 0, ///< An index is outside the valid range.
    type_error          = 1, ///< The value has an incompatible type.
    key_error           = 2, ///< A required key or key-comment record is absent.
    parse_error         = 3, ///< Input could not be parsed.
    serialization_error = 4, ///< A string or object key is not valid UTF-8.
};

#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
/**
 * Error information returned by expected-mode operations.
 * The message is owned by this object and remains valid for its lifetime.
 */
struct ErrorInfo {
    error_code  mErrorCode; ///< Category of the failed operation.
    std::string mErrorInfo; ///< Owned descriptive diagnostic.

    /**
     * Construct an error with an owned copy of its diagnostic.
     * @param error_code Category of the failed operation.
     * @param error_info Diagnostic text to copy.
     */
    explicit ErrorInfo(error_code error_code, std::string_view error_info) : mErrorCode(error_code), mErrorInfo(error_info) {}
};
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) return std::unexpected(ErrorInfo(error_code::TYPE, EXCEPTION))
#else
using ErrorInfo = error_code;
#define JSONC_DETAIL_THROW_EXCEPTION(TYPE, EXCEPTION) return std::unexpected(error_code::TYPE)
#endif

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

} // namespace sculk::jsonc::inline abi_v2_0_0::detail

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
