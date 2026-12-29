// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "exception.hpp"
#include "type.hpp"
#include <algorithm>
#include <atomic>
#include <charconv>
#include <limits>
#include <optional>
#if defined(__APPLE__)
#include <cerrno>
#include <cstdlib>
#include <locale.h>
#include <xlocale.h>
#endif
#if defined(__MINGW32__) && defined(__GLIBCXX__) && __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
#include <cerrno>
#include <cfenv>
#include <clocale>
#include <cstdlib>
#include <locale.h>
#endif

#ifndef JSONC_MAX_PARSE_DEPTH
#define JSONC_MAX_PARSE_DEPTH 128
#endif

namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE {

static_assert(JSONC_MAX_PARSE_DEPTH > 0, "JSONC_MAX_PARSE_DEPTH must be a positive integer");

namespace detail {
inline std::atomic<std::size_t> max_parse_depth{JSONC_MAX_PARSE_DEPTH};
}

/** Return the current maximum number of nested containers accepted by the parser. */
[[nodiscard]] inline std::size_t get_max_parse_depth() noexcept { return detail::max_parse_depth.load(std::memory_order_relaxed); }

/**
 * Set the maximum number of nested arrays and objects accepted by new parses.
 * @param depth Positive maximum number of nested containers.
 * @return True on success, or false if @p depth is zero and the limit is unchanged.
 * @note Each parse snapshots the limit at its start. Excessive limits can exhaust the stack.
 */
[[nodiscard]] inline bool set_max_parse_depth(std::size_t depth) noexcept {
    if (depth == 0) { return false; }
    detail::max_parse_depth.store(depth, std::memory_order_relaxed);
    return true;
}

namespace detail {

struct parse_context {
    std::string_view input;
    std::size_t      depth_limit;

    template <typename Allocator>
    [[nodiscard]] allocator_string_t<Allocator> describe(std::string_view remaining, std::string_view reason, const Allocator& allocator) const {
        const auto  offset = input.size() - remaining.size();
        std::size_t line   = 1;
        std::size_t column = 1;
        for (std::size_t i = 0; i < offset; ++i) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): offset lies within input and i is below offset.
            if (input[i] == '\r' || input[i] == '\n') {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): both indices are below offset.
                if (input[i] == '\r' && i + 1 < offset && input[i + 1] == '\n') { ++i; }
                ++line;
                column = 1;
            } else {
                ++column;
            }
        }
        const auto start     = offset > 16 ? offset - 16 : 0;
        auto       before    = diagnostic_quote(input.substr(start, offset - start), allocator);
        auto       offending = remaining.empty() ? allocator_string_t<Allocator>{"EOF", rebind_allocator_t<Allocator, char>(allocator)}
                                                 : diagnostic_quote(remaining.substr(0, 1), allocator);
        auto       after     = diagnostic_quote(remaining.empty() ? std::string_view{} : remaining.substr(1, 31 - (offset - start)), allocator);
        before.pop_back();
        if (!remaining.empty()) {
            offending.erase(offending.size() - 1);
            offending.erase(0, 1);
        }
        before.append(">>");
        before.append(offending);
        before.append("<<");
        before.append(std::string_view(after).substr(1));
        allocator_string_t<Allocator> result{rebind_allocator_t<Allocator, char>(allocator)};
        std::format_to(
            std::back_inserter(result),
            "at line {}, column {} (byte offset {}): {}; near {}",
            line,
            column,
            offset,
            reason,
            std::string_view(before)
        );
        return result;
    }

    [[nodiscard]] std::string describe(std::string_view remaining, std::string_view reason) const {
        const auto result = describe(remaining, reason, std::allocator<std::byte>{});
        return {result.data(), result.size()};
    }

    template <typename Allocator>
    [[nodiscard]] allocator_string_t<Allocator>
    literal_error(std::string_view remaining, std::string_view expected, const Allocator& allocator) const {
        std::size_t matched = 0;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): matched is checked against both lengths.
        while (matched < remaining.size() && matched < expected.size() && remaining[matched] == expected[matched]) { ++matched; }
        const auto                    position = remaining.substr(matched);
        const auto                    token    = diagnostic_token(position, allocator);
        allocator_string_t<Allocator> reason{rebind_allocator_t<Allocator, char>(allocator)};
        std::format_to(std::back_inserter(reason), "invalid literal; expected '{}'; found {}", expected, std::string_view(token));
        return describe(position, reason, allocator);
    }

    [[nodiscard]] std::string literal_error(std::string_view remaining, std::string_view expected) const {
        const auto result = literal_error(remaining, expected, std::allocator<std::byte>{});
        return {result.data(), result.size()};
    }
};

template <bool Check, typename T, typename Allocator = std::allocator<std::byte>>
using parser_result = std::conditional_t<Check, std::optional<T>, JSONC_PARSE_RESULT(T)>;

template <typename Allocator>
using parser_string_t = allocator_string_t<Allocator>;

template <typename Allocator>
using parser_comments_t = std::vector<parser_string_t<Allocator>, nested_allocator_t<Allocator, parser_string_t<Allocator>>>;

template <typename Allocator>
parser_comments_t<Allocator> make_parser_comments(const Allocator& allocator) {
    return parser_comments_t<Allocator>{nested_allocator_t<Allocator, parser_string_t<Allocator>>(allocator)};
}

template <bool Check, typename T>
constexpr decltype(auto) parser_value(T&& value) {
#ifdef JSONC_NO_EXCEPTION
    // NOLINTNEXTLINE(bugprone-unchecked-optional-access): callers propagate errors before accessing the result.
    return *std::forward<T>(value);
#else
    if constexpr (Check) {
        // NOLINTNEXTLINE(bugprone-unchecked-optional-access): callers propagate errors before accessing the result.
        return *std::forward<T>(value);
    } else {
        return std::forward<T>(value);
    }
#endif
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
#define JSONC_PARSER_ERROR(CODE, ERROR) return std::nullopt
#else
#define JSONC_PARSER_ERROR(CODE, ERROR)                                                                                                              \
    do {                                                                                                                                             \
        if constexpr (Check) {                                                                                                                       \
            return std::nullopt;                                                                                                                     \
        } else {                                                                                                                                     \
            JSONC_DETAIL_PARSE_ERROR(CODE, ERROR, allocator);                                                                                        \
        }                                                                                                                                            \
    } while (false)
#endif
#define JSONC_PARSER_ERROR_AT(CODE, CONTEXT, CURSOR, ERROR) JSONC_PARSER_ERROR(CODE, (CONTEXT).describe(CURSOR, ERROR, allocator))
#ifdef JSONC_USE_EXPECTED
#define JSONC_PARSER_PROPAGATE(RESULT)                                                                                                               \
    do {                                                                                                                                             \
        if constexpr (Check) {                                                                                                                       \
            if (!(RESULT)) { return std::nullopt; }                                                                                                  \
        } else if (!(RESULT)) {                                                                                                                      \
            return std::unexpected(std::move(RESULT).error());                                                                                       \
        }                                                                                                                                            \
    } while (false)
#elif defined(JSONC_NO_EXCEPTION)
#define JSONC_PARSER_PROPAGATE(RESULT)                                                                                                               \
    do {                                                                                                                                             \
        if (!(RESULT)) { return std::nullopt; }                                                                                                      \
    } while (false)
#else
#define JSONC_PARSER_PROPAGATE(RESULT)                                                                                                               \
    do {                                                                                                                                             \
        if constexpr (Check) {                                                                                                                       \
            if (!(RESULT)) { return std::nullopt; }                                                                                                  \
        } else {                                                                                                                                     \
            (void)(RESULT);                                                                                                                          \
        }                                                                                                                                            \
    } while (false)
#endif
#define JSONC_PARSER_TRY(EXPRESSION)                                                                                                                 \
    do {                                                                                                                                             \
        auto jsonc_parser_result = (EXPRESSION);                                                                                                     \
        JSONC_PARSER_PROPAGATE(jsonc_parser_result);                                                                                                 \
    } while (false)

class object_parser_access {
public:
    template <typename Object, typename Key, typename Value>
    static auto insert_or_assign(Object& object, Key&& key, Value&& value) {
        auto [it, inserted] = object.storage_.try_emplace_owned(std::forward<Key>(key), std::forward<Value>(value));
        // NOLINTNEXTLINE(bugprone-use-after-move): duplicate keys do not consume the mapped argument.
        if (!inserted) { it->second = std::forward<Value>(value); }
        return it;
    }
};

/**
 * Dispatch one value from @p str after its leading comments have been extracted.
 * @tparam B Preserve object insertion order.
 * @tparam A Enable comment storage.
 * @tparam Allocator Allocator used by the target JSON value and its nested containers.
 * @param str Input cursor, advanced as characters are consumed.
 * @param comments_before Leading comments to attach when comments are enabled.
 * @param allow_trailing_comma Permit a trailing comma in arrays and objects.
 * @param ignore_comments Discard comments during parsing.
 * @param float_keep_precision Preserve float text if conversion changes its decimal value.
 * @param allocator Allocator propagated to the parsed root and every nested value.
 * @return Parsed value or a parse error in the configured error mode.
 * @note This parses one value and does not require the remaining input to be empty.
 */
template <bool B, bool A, bool Check = false, typename Allocator = std::allocator<std::byte>>
parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_basic_jsonc_impl(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           allow_trailing_comma,
    bool                           ignore_comments,
    bool                           float_keep_precision,
    std::size_t                    depth,
    const parse_context&           context,
    const Allocator&               allocator
);

/**
 * Extract leading comments and parse one value from @p str.
 * @tparam B Preserve object insertion order.
 * @tparam A Enable comment storage.
 * @tparam Allocator Allocator used by the target JSON value and its nested containers.
 * @param str Input cursor, advanced as characters are consumed.
 * @param allow_trailing_comma Permit a trailing comma in arrays and objects.
 * @param ignore_comments Discard comments; required for comments when A is false.
 * @param float_keep_precision Preserve float text if conversion changes its decimal value.
 * @param allocator Allocator propagated to the parsed root and every nested value.
 * @return Parsed value or a parse error; trailing input can remain in @p str.
 */
template <bool B, bool A, bool Check = false, typename Allocator = std::allocator<std::byte>>
parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_basic_jsonc(
    std::string_view&    str,
    bool                 allow_trailing_comma,
    bool                 ignore_comments,
    bool                 float_keep_precision,
    std::size_t          depth,
    const parse_context& context,
    const Allocator&     allocator
);

template <bool B, bool A, bool Check = false>
parser_result<Check, basic_jsonc<B, A>, std::allocator<std::byte>> parse_basic_jsonc(
    std::string_view&    str,
    bool                 allow_trailing_comma,
    bool                 ignore_comments,
    bool                 float_keep_precision,
    std::size_t          depth,
    const parse_context& context
);

template <typename Comments>
inline void trim_comment_edges(Comments& comments) {
    while (!comments.empty() && comments.back().empty()) { comments.pop_back(); }
    const auto first = std::find_if(comments.begin(), comments.end(), [](const auto& line) { return !line.empty(); });
    comments.erase(comments.begin(), first);
}

/**
 * Extract a comment after its initial slash has already been consumed.
 * @param s Input cursor starting with '*' or '/', advanced past the comment.
 * @return A view of the comment body borrowing the original input; one space before a block terminator is treated as formatting.
 * @note Unterminated block comments and invalid input report a parse error.
 */
template <bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, std::string_view, Allocator>
extract_comment(std::string_view& s, const parse_context& context, const Allocator& allocator) {
    if (s.empty()) { JSONC_PARSER_ERROR_AT(invalid_comment, context, s, "expected '*' or '/' after '/' to start a comment; found end of input"); }
    std::size_t      i = 0;
    std::string_view result;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): s was checked nonempty.
    switch (s[i++]) {
    case '*': {
        while (i < s.size()) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop bounds i.
            switch (s[i++]) {
            case static_cast<char>(std::char_traits<char>::eof()):
            case '\0':
                JSONC_PARSER_ERROR_AT(unexpected_end_marker, context, s.substr(i - 1), "unexpected end marker in block comment; expected '*/'");
            case '*': {
                if (i == s.size()) { JSONC_PARSER_ERROR_AT(unterminated_comment, context, s.substr(i), "unterminated block comment; expected '*/'"); }
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the end of s was checked above.
                if (s[i] == '/') {
                    result = s.substr(1, i - 2);
                    if (result.ends_with(' ')) { result.remove_suffix(1); }
                    s.remove_prefix(std::min(i + 1, s.size()));
                    return result;
                }
                continue;
            }
            default:
                continue;
            }
        }
        JSONC_PARSER_ERROR_AT(unterminated_comment, context, s.substr(i), "unterminated block comment; expected '*/'");
    }
    case '/': {
        while (i < s.size()) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop bounds i.
            switch (s[i++]) {
            case static_cast<char>(std::char_traits<char>::eof()):
            case '\0':
                JSONC_PARSER_ERROR_AT(unexpected_end_marker, context, s.substr(i - 1), "unexpected end marker in line comment");
            case '\r':
            case '\n': {
                result = s.substr(1, i - 2);
                s.remove_prefix(std::min(i, s.size()));
                return result;
            }
            default:
                continue;
            }
        }
        if (i == s.size()) {
            result = s.substr(1);
            s.remove_prefix(s.size());
            return result;
        }
        break;
    }
    default: {
        while (i < s.size()) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop bounds i.
            switch (s[i++]) {
            case static_cast<char>(std::char_traits<char>::eof()):
            case '\0':
                JSONC_PARSER_ERROR_AT(unexpected_end_marker, context, s.substr(i - 1), "unexpected end marker after '/'");
            default:
                break;
            }
        }
        break;
    }
    }
    JSONC_PARSER_ERROR_AT(
        invalid_comment,
        context,
        s,
        diagnostic_format(allocator, "expected '*' or '/' after '/' to start a comment; found {}", std::string_view(diagnostic_token(s, allocator)))
    );
}

/// Advance @p s past leading characters recognized by std::isspace.
inline void skip_spaces(std::string_view& s) noexcept {
    std::size_t i = 0;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks i against s.size().
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) { ++i; }
    s.remove_prefix(i);
}

/// Advance @p s past leading spaces, tabs, vertical tabs and form feeds, but not line breaks.
inline void skip_spaces_nolinefeed(std::string_view& s) noexcept {
    std::size_t i                  = 0;
    static auto isspace_nolinefeed = [](char c) { return c == ' ' || c == '\t' || c == '\v' || c == '\f'; };
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks i against s.size().
    while (i < s.size() && isspace_nolinefeed(s[i])) { ++i; }
    s.remove_prefix(i);
}

/// Append comment lines, trimming leading whitespace and block-style markers.
template <typename Comments>
inline void parse_comments(std::string_view comment, Comments& result) {
    for (;;) {
        const auto pos  = comment.find('\n');
        auto       line = comment.substr(0, pos);
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.front()))) { line.remove_prefix(1); }
        if (pos != std::string_view::npos && line.starts_with('*')) {
            line.remove_prefix(1);
            if (!line.empty() && std::isspace(static_cast<unsigned char>(line.front()))) { line.remove_prefix(1); }
        }
        if (line.find_first_not_of(" \t\r\v\f") == std::string_view::npos) {
            result.emplace_back();
        } else {
            result.emplace_back(line.data(), line.size());
        }
        if (pos == std::string_view::npos) { break; }
        comment.remove_prefix(pos + 1);
    }
}

/**
 * Consume leading whitespace and comments from @p s.
 * @tparam A Enable storing parsed comment lines.
 * @param comments Destination to which retained lines are appended.
 * @param ignore_comments Discard comments; if A is false, comments require this flag.
 * @return True on success, or a parse error in the configured error mode.
 * @note In exception mode malformed comments can throw.
 */
template <bool A, bool Check, typename Comments, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, bool, Allocator>
extract_comments(std::string_view& s, Comments& comments, bool ignore_comments, const parse_context& context, const Allocator& allocator) {
    skip_spaces(s);
    while (s.starts_with('/')) {
        [[maybe_unused]] const auto start = s;
        s.remove_prefix(1);
        auto comment = extract_comment<Check>(s, context, allocator);
        JSONC_PARSER_PROPAGATE(comment);
        const auto text = parser_value<Check>(comment);
        if constexpr (A) {
            if (!ignore_comments) { parse_comments(text, comments); }
        } else {
            if (!ignore_comments) {
                JSONC_PARSER_ERROR_AT(
                    comments_not_allowed,
                    context,
                    start,
                    "comments are not allowed; enable ignore_comments or use a JSONC value type"
                );
            }
        }
        skip_spaces(s);
    }
    if constexpr (A) { trim_comment_edges(comments); }
    return true;
}

/**
 * Consume horizontal whitespace and at most one comment after a comma.
 * @tparam A Enable storing parsed comment lines.
 * @param s Input cursor, advanced past consumed text.
 * @param comments Destination to which retained lines are appended.
 * @param ignore_comments Discard comments; if A is false, comments require this flag.
 * @return True on success, or a parse error in the configured error mode.
 * @note In exception mode malformed comments can throw.
 */
template <bool A, bool Check, typename Comments, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, bool, Allocator>
extarct_comma_back_comments(std::string_view& s, Comments& comments, bool ignore_comments, const parse_context& context, const Allocator& allocator) {
    skip_spaces_nolinefeed(s);
    if (s.starts_with('/')) {
        [[maybe_unused]] const auto start = s;
        s.remove_prefix(1);
        auto comment = extract_comment<Check>(s, context, allocator);
        JSONC_PARSER_PROPAGATE(comment);
        const auto text = parser_value<Check>(comment);
        if constexpr (A) {
            if (!ignore_comments) { parse_comments(text, comments); }
        } else {
            if (!ignore_comments) {
                JSONC_PARSER_ERROR_AT(
                    comments_not_allowed,
                    context,
                    start,
                    "comments are not allowed; enable ignore_comments or use a JSONC value type"
                );
            }
        }
    }
    if constexpr (A) { trim_comment_edges(comments); }
    return true;
}

/// Consume and return the first character of @p s, or return NUL without advancing if empty.
inline constexpr char get_current_char(std::string_view& s) {
    if (s.empty()) { return '\0'; }
    char c = s.front();
    s.remove_prefix(1);
    return c;
}

#if defined(__APPLE__)
template <std::floating_point T, typename Allocator = std::allocator<std::byte>>
inline bool parse_float_c_locale(std::string_view num_str, T& out, bool allow_underflow = false, const Allocator& alloc = Allocator{}) {
    struct numeric_locale {
        locale_t value = newlocale(LC_NUMERIC_MASK, "C", nullptr);
        numeric_locale() {
            if (value == nullptr) { std::abort(); }
        }
        ~numeric_locale() { freelocale(value); }
    };
    static const numeric_locale   locale;
    allocator_string_t<Allocator> buf{num_str, rebind_allocator_t<Allocator, char>(alloc)};
    char*                         end = nullptr;
    errno                             = 0;
    const T parsed                    = [&] {
        if constexpr (std::same_as<T, float>) {
            return strtof_l(buf.c_str(), &end, locale.value);
        } else if constexpr (std::same_as<T, double>) {
            return strtod_l(buf.c_str(), &end, locale.value);
        } else {
            return strtold_l(buf.c_str(), &end, locale.value);
        }
    }();
    if (end == buf.c_str() || end != buf.c_str() + buf.size() || (errno == ERANGE && !allow_underflow) || !std::isfinite(parsed)) { return false; }
    out = parsed;
    return true;
}
#endif

template <typename T>
concept has_float_from_chars = requires(const char* first, const char* last, T& value) { std::from_chars(first, last, value); };

#if defined(__MINGW32__) && defined(__GLIBCXX__) && __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
template <typename Allocator>
inline bool parse_mingw_long_double(std::string_view text, long double& out, const Allocator& allocator) {
    double unused{};
    // Validate from_chars syntax without limiting the value to the range of double.
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), unused);
    if (end != text.data() + text.size() || error == std::errc::invalid_argument) { return false; }

    allocator_string_t<Allocator> buffer{text, rebind_allocator_t<Allocator, char>(allocator)};
    // MinGW has no locale-specific extended-precision strtold; isolate the CRT locale per thread.
    struct thread_locale {
        int previous = _configthreadlocale(_ENABLE_PER_THREAD_LOCALE);
        thread_locale() {
            if (previous == -1) { std::abort(); }
        }
        ~thread_locale() {
            if (_configthreadlocale(previous) == -1) { std::abort(); }
        }
    } locale_guard;
    const char* const current_locale = std::setlocale(LC_NUMERIC, nullptr);
    if (current_locale == nullptr) { std::abort(); }
    allocator_string_t<Allocator> saved_locale{current_locale, rebind_allocator_t<Allocator, char>(allocator)};

    struct conversion_environment {
        int previous_rounding;
        explicit conversion_environment(const char* saved) : previous_rounding(std::fegetround()), saved_locale(saved) {
            if (previous_rounding == -1 || std::setlocale(LC_NUMERIC, "C") == nullptr || std::fesetround(FE_TONEAREST) != 0) { std::abort(); }
        }
        ~conversion_environment() {
            if (std::fesetround(previous_rounding) != 0 || std::setlocale(LC_NUMERIC, saved_locale) == nullptr) { std::abort(); }
        }
        const char* saved_locale;
    } environment{saved_locale.c_str()};

    char* parsed_end         = nullptr;
    errno                    = 0;
    const long double parsed = std::strtold(buffer.c_str(), &parsed_end);
    if (parsed_end != buffer.c_str() + buffer.size() || !std::isfinite(parsed) || (errno == ERANGE && parsed == 0)) { return false; }
    out = parsed;
    return true;
}
#endif

/**
 * Parse all of @p num_str as a finite floating-point value.
 * @param out Destination for the parsed value.
 * @return True if conversion consumed the input and produced a finite value.
 */
template <std::floating_point T, typename Allocator = std::allocator<std::byte>>
inline bool parse_float_compat(std::string_view num_str, T& out, const Allocator& alloc = Allocator{}) {
    (void)alloc;
    if (num_str.empty()) { return false; }
#if defined(__MINGW32__) && defined(__GLIBCXX__) && __LDBL_MANT_DIG__ > __DBL_MANT_DIG__
    if constexpr (std::same_as<T, long double>) { return parse_mingw_long_double(num_str, out, alloc); }
#endif
    if constexpr (has_float_from_chars<T>) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
        auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), out);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
        return ec == std::errc() && ptr == num_str.data() + num_str.size() && std::isfinite(out);
    } else {
#if defined(__APPLE__)
        return parse_float_c_locale(num_str, out, false, alloc);
#else
        static_assert(has_float_from_chars<T>, "Floating-point std::from_chars is required on this platform");
#endif
    }
}

struct normalized_decimal {
    std::string_view digits;
    std::int64_t     exponent; // Base-10 exponent of the first significant digit.
    bool             negative;
};

inline std::optional<normalized_decimal> normalize_decimal(std::string_view text) {
    const bool negative = text.starts_with('-');
    if (negative) { text.remove_prefix(1); }
    const auto exponent_pos = text.find_first_of("eE");
    const auto mantissa     = text.substr(0, exponent_pos);
    const auto first        = mantissa.find_first_not_of("0.");
    if (first == std::string_view::npos) { return normalized_decimal{{}, 0, false}; }

    std::int64_t exponent = 0;
    if (exponent_pos != std::string_view::npos) {
        auto exponent_text = text.substr(exponent_pos + 1);
        if (exponent_text.starts_with('+')) { exponent_text.remove_prefix(1); }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
        const auto [end, error] = std::from_chars(exponent_text.data(), exponent_text.data() + exponent_text.size(), exponent);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
        if (error != std::errc{} || end != exponent_text.data() + exponent_text.size()) { return std::nullopt; }
    }

    auto decimal_pos = mantissa.find('.');
    if (decimal_pos == std::string_view::npos) { decimal_pos = mantissa.size(); }
    const auto magnitude = first < decimal_pos ? decimal_pos - first - 1 : first - decimal_pos;
    if (magnitude > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) { return std::nullopt; }
    const auto shift = first < decimal_pos ? static_cast<std::int64_t>(magnitude) : -static_cast<std::int64_t>(magnitude);
    if ((shift > 0 && exponent > std::numeric_limits<std::int64_t>::max() - shift)
        || (shift < 0 && exponent < std::numeric_limits<std::int64_t>::min() - shift)) {
        return std::nullopt;
    }
    const auto last = mantissa.find_last_not_of("0.");
    return normalized_decimal{mantissa.substr(first, last - first + 1), exponent + shift, negative};
}

inline bool same_decimal_value(std::string_view lhs, std::string_view rhs) {
    if (lhs == rhs) { return true; }
    const auto left  = normalize_decimal(lhs);
    const auto right = normalize_decimal(rhs);
    // An unrepresentable adjusted exponent conservatively keeps the input as text.
    if (!left || !right || left->negative != right->negative || left->exponent != right->exponent) { return false; }

    auto left_digits  = left->digits;
    auto right_digits = right->digits;
    while (!left_digits.empty() && !right_digits.empty()) {
        if (left_digits.front() == '.') { left_digits.remove_prefix(1); }
        if (right_digits.front() == '.') { right_digits.remove_prefix(1); }
        if (left_digits.empty() || right_digits.empty() || left_digits.front() != right_digits.front()) { return false; }
        left_digits.remove_prefix(1);
        right_digits.remove_prefix(1);
    }
    return left_digits.empty() && right_digits.empty();
}

template <typename Allocator = std::allocator<std::byte>>
inline bool float_roundtrips(std::string_view text, long double value, const Allocator& alloc = Allocator{}) {
    allocator_string_t<Allocator> formatted{rebind_allocator_t<Allocator, char>(alloc)};
    std::format_to(std::back_inserter(formatted), "{}", value);
    return same_decimal_value(text, formatted);
}

/// Parse the null prefix from @p str, attach supplied comments when enabled, and consume following comments.
/// @return The value or a parse error.
template <bool B, bool A, bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_null(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           ignore_comments,
    bool,
    const parse_context& context,
    const Allocator&     allocator
) {
    if (str.starts_with("null")) {
        str.remove_prefix(4);
        auto result         = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, nullptr);
        auto comments_after = make_parser_comments(allocator);
        JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
        if constexpr (A) {
            result.before_comments() = std::move(comments_before);
            result.after_comments()  = std::move(comments_after);
        }
        return result;
    }
    JSONC_PARSER_ERROR(invalid_literal, context.literal_error(str, "null", allocator));
}

/// Parse the boolean prefix selected by Value from @p str and consume following comments.
/// @param comments_before Leading comments to attach when enabled.
/// @param ignore_comments Discard comments during parsing.
/// @return The value or a parse error.
template <bool Value, bool B, bool A, bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_boolean(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           ignore_comments,
    bool,
    const parse_context& context,
    const Allocator&     allocator
) {
    if constexpr (Value == true) {
        if (str.starts_with("true")) {
            str.remove_prefix(4);
            auto result         = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, true);
            auto comments_after = make_parser_comments(allocator);
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
    } else {
        if (str.starts_with("false")) {
            str.remove_prefix(5);
            auto result         = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, false);
            auto comments_after = make_parser_comments(allocator);
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
    }
    JSONC_PARSER_ERROR(invalid_literal, context.literal_error(str, Value ? "true" : "false", allocator));
}

/**
 * Extract a numeric prefix and advance @p s past it.
 * @param is_int Set false when a decimal point or exponent is encountered.
 * @param is_negative Set true when a minus sign is encountered.
 * @param is_scientific Set true when an exponent marker is encountered.
 * @return A view into the original input; incomplete fractional or exponent suffixes remain in @p s.
 * @note Flags are modified selectively and should be initialized by the caller.
 */
constexpr std::string_view extract_jsonc_number(std::string_view& s, bool& is_int, bool& is_negative, bool& is_scientific) noexcept {
    auto n = s.size();
    auto i = 0uz;

    auto is_digit = [](char c) { return c >= '0' && c <= '9'; };

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against s.size().
    if (i < n && s[i] == '-') {
        ++i;
        is_negative = true;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against s.size().
    if (i >= n || !is_digit(s[i])) { return {}; }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the preceding guard ensures i is in bounds.
    if (s[i] == '0') {
        ++i;
    } else {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks i against s.size().
        while (i < n && is_digit(s[i])) { ++i; }
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against s.size().
    if (i < n && s[i] == '.') {
        is_int = false;
        auto j = i++;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks i against s.size().
        while (i < n && is_digit(s[i])) { ++i; }
        if (i == j + 1) {
            auto num = s.substr(0, j);
            s.remove_prefix(j);
            return num;
        }
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against s.size().
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        is_int        = false;
        is_scientific = true;
        auto j        = i++;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against s.size().
        if (i < n && (s[i] == '+' || s[i] == '-')) { ++i; }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against s.size().
        if (i >= n || !is_digit(s[i])) {
            auto num = s.substr(0, j);
            s.remove_prefix(j);
            return num;
        }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks i against s.size().
        while (i < n && is_digit(s[i])) { ++i; }
    }

    auto num = s.substr(0, i);
    s.remove_prefix(i);
    return num;
}

/**
 * Parse a numeric prefix from @p str and consume following comments.
 * @param comments_before Leading comments to attach when enabled.
 * @param ignore_comments Discard comments during parsing.
 * @param float_keep_precision Preserve float text when conversion changes its decimal value.
 * @return A numeric value, using textual storage when conversion fails, or a parse error.
 */
template <bool B, bool A, bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_number(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           ignore_comments,
    bool                           float_keep_precision,
    const parse_context&           context,
    const Allocator&               allocator
) {
    bool                        is_int{true};
    bool                        is_negative{false};
    bool                        is_scientific{false};
    [[maybe_unused]] const auto start   = str;
    auto                        num_str = extract_jsonc_number(str, is_int, is_negative, is_scientific);
    if (num_str.empty()) {
        JSONC_PARSER_ERROR_AT(invalid_number, context, str.starts_with('-') ? str.substr(1) : str, "invalid number; expected a digit");
    }

    auto result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator);

    if (is_int) {
        if (is_negative) {
            std::int64_t res{};
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = allocated_big_integer<Allocator>::from_text(num_str, allocator);
                if (!big_integer) { JSONC_PARSER_ERROR_AT(invalid_number, context, start, "invalid big integer"); }
                result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, std::move(*big_integer));
            } else {
                result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, res);
            }
        } else {
            std::uint64_t res{};
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = allocated_big_integer<Allocator>::from_text(num_str, allocator);
                if (!big_integer) { JSONC_PARSER_ERROR_AT(invalid_number, context, start, "invalid big integer"); }
                result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, std::move(*big_integer));
            } else {
                result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, res);
            }
        }
    } else {
        long double res{};
        if (!parse_float_compat(num_str, res, allocator) || (float_keep_precision && !float_roundtrips(num_str, res, allocator))) {
            auto high_precision_float = allocated_high_precision_float<Allocator>::from_text(num_str, allocator);
            if (!high_precision_float) { JSONC_PARSER_ERROR_AT(invalid_number, context, start, "invalid high-precision float"); }
            result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, std::move(*high_precision_float));
        } else {
            result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, res);
        }
    }

    auto comments_after = make_parser_comments(allocator);
    JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
    if constexpr (A) {
        result.before_comments() = std::move(comments_before);
        result.after_comments()  = std::move(comments_after);
    }
    return result;
}

/// Consume four hexadecimal digits from @p s and return their value, or report a parse error.
template <bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, int, Allocator> get_codepoint(std::string_view& s, const parse_context& context, const Allocator& allocator) {
    int codepoint = 0;
    for (const auto factor : {12u, 8u, 4u, 0u}) {
        [[maybe_unused]] const auto position = s;
        auto                        current  = get_current_char(s);
        if (current >= '0' && current <= '9') {
            codepoint += static_cast<int>((static_cast<std::uint32_t>(current) - 0x30u) << factor);
        } else if (current >= 'A' && current <= 'F') {
            codepoint += static_cast<int>((static_cast<std::uint32_t>(current) - 0x37u) << factor);
        } else if (current >= 'a' && current <= 'f') {
            codepoint += static_cast<int>((static_cast<std::uint32_t>(current) - 0x57u) << factor);
        } else {
            JSONC_PARSER_ERROR_AT(
                invalid_unicode_escape,
                context,
                position,
                diagnostic_format(
                    allocator,
                    "expected four hexadecimal digits after '\\u'; found {}",
                    std::string_view(diagnostic_token(position, allocator))
                )
            );
        }
    }
    return codepoint;
}

/**
 * Parse a quoted string from @p str, decode escapes and consume following comments.
 * @param comments_before Leading comments to attach when enabled.
 * @param ignore_comments Discard comments during parsing.
 * @return The string value or a parse error for invalid escapes, Unicode or unterminated input.
 * @pre @p str starts with an opening double quote.
 */
template <bool B, bool A, bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_string(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           ignore_comments,
    bool,
    const parse_context& context,
    const Allocator&     allocator
) {
    str.remove_prefix(1);
    auto result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, value_type::string);
#ifdef JSONC_USE_EXPECTED
    auto& res = result.template as<typename basic_jsonc<B, A, Allocator>::string_type>()->get();
#else
    auto& res = result.template as<typename basic_jsonc<B, A, Allocator>::string_type>();
#endif
    auto comments_after = make_parser_comments(allocator);
    while (!str.empty()) {
        const auto plain_end = str.find_first_of("\"\\");
        const auto count     = plain_end == std::string_view::npos ? str.size() : plain_end;
        res.append(str.data(), count);
        str.remove_prefix(count);
        if (str.empty()) { break; }
        auto current = get_current_char(str);
        switch (current) {
        case '\"': {
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
        case '\\': {
            [[maybe_unused]] const auto escape_position = str;
            if (str.empty()) { JSONC_PARSER_ERROR_AT(invalid_escape, context, str, "unterminated string escape; expected a character after '\\'"); }
            switch (get_current_char(str)) {
            case '\r':
            case '\n': {
                JSONC_PARSER_ERROR_AT(invalid_escape, context, escape_position, "unexpected line break after escape character in string");
            }
            case '\"': {
                res.push_back('\"');
                break;
            }
            case '\'': {
                res.push_back('\'');
                break;
            }
            case '\\': {
                res.push_back('\\');
                break;
            }
            case '/': {
                res.push_back('/');
                break;
            }
            case 'b': {
                res.push_back('\b');
                break;
            }
            case 'f': {
                res.push_back('\f');
                break;
            }
            case 'n': {
                res.push_back('\n');
                break;
            }
            case 'r': {
                res.push_back('\r');
                break;
            }
            case 't': {
                res.push_back('\t');
                break;
            }
            case 'v': {
                res.push_back('\v');
                break;
            }
            case 'u': {
                auto first = get_codepoint<Check>(str, context, allocator);
                JSONC_PARSER_PROPAGATE(first);
                int codepoint1 = parser_value<Check>(first);
                int codepoint  = codepoint1;
                if (0xD800 <= codepoint1 && codepoint1 <= 0xDBFF) {
                    [[maybe_unused]] const auto surrogate_position = str;
                    if (get_current_char(str) == '\\' && get_current_char(str) == 'u') {
                        auto second = get_codepoint<Check>(str, context, allocator);
                        JSONC_PARSER_PROPAGATE(second);
                        int codepoint2 = parser_value<Check>(second);
                        if ((0xDC00 <= codepoint2 && codepoint2 <= 0xDFFF)) {
                            codepoint = static_cast<int>(
                                (static_cast<std::uint32_t>(codepoint1) << 10u) + static_cast<std::uint32_t>(codepoint2) - 0x35FDC00u
                            );
                        } else {
                            JSONC_PARSER_ERROR_AT(
                                invalid_surrogate,
                                context,
                                surrogate_position,
                                "expected a low surrogate ('\\uDC00' through '\\uDFFF') after a high surrogate"
                            );
                        }
                    } else {
                        JSONC_PARSER_ERROR_AT(
                            invalid_surrogate,
                            context,
                            surrogate_position,
                            "expected a low-surrogate '\\u' escape after a high surrogate"
                        );
                    }
                } else {
                    if (0xDC00 <= codepoint1 && codepoint1 <= 0xDFFF) {
                        JSONC_PARSER_ERROR_AT(
                            invalid_surrogate,
                            context,
                            escape_position,
                            "unexpected low surrogate without a preceding high surrogate"
                        );
                    }
                }
                if (codepoint < 0x80) {
                    res.push_back(static_cast<char>(codepoint));
                } else if (codepoint <= 0x7FF) {
                    res.push_back(static_cast<char>(0xC0u | (static_cast<std::uint32_t>(codepoint) >> 6u)));
                    res.push_back(static_cast<char>(0x80u | (static_cast<std::uint32_t>(codepoint) & 0x3Fu)));
                } else if (codepoint <= 0xFFFF) {
                    res.push_back(static_cast<char>(0xE0u | (static_cast<std::uint32_t>(codepoint) >> 12u)));
                    res.push_back(static_cast<char>(0x80u | ((static_cast<std::uint32_t>(codepoint) >> 6u) & 0x3Fu)));
                    res.push_back(static_cast<char>(0x80u | (static_cast<std::uint32_t>(codepoint) & 0x3Fu)));
                } else {
                    res.push_back(static_cast<char>(0xF0u | (static_cast<std::uint32_t>(codepoint) >> 18u)));
                    res.push_back(static_cast<char>(0x80u | ((static_cast<std::uint32_t>(codepoint) >> 12u) & 0x3Fu)));
                    res.push_back(static_cast<char>(0x80u | ((static_cast<std::uint32_t>(codepoint) >> 6u) & 0x3Fu)));
                    res.push_back(static_cast<char>(0x80u | (static_cast<std::uint32_t>(codepoint) & 0x3Fu)));
                }
                break;
            }
            default:
                JSONC_PARSER_ERROR_AT(
                    invalid_escape,
                    context,
                    escape_position,
                    diagnostic_format(allocator, "invalid string escape; found {}", std::string_view(diagnostic_token(escape_position, allocator)))
                );
            }
            break;
        }
        default: {
            res.push_back(current);
            break;
        }
        }
    }
    JSONC_PARSER_ERROR_AT(unterminated_string, context, str, "unterminated string; expected closing '\"'");
}

/**
 * Parse an array from @p str, including element and surrounding comments.
 * @param comments_before Leading comments to attach when enabled.
 * @param allow_trailing_comma Permit a trailing comma.
 * @param ignore_comments Discard comments during parsing.
 * @param float_keep_precision Control preservation of float text in nested values.
 * @return The array value or a parse error.
 * @pre @p str starts with '['.
 */
template <bool B, bool A, bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_list(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           allow_trailing_comma,
    bool                           ignore_comments,
    bool                           float_keep_precision,
    std::size_t                    depth,
    const parse_context&           context,
    const Allocator&               allocator
) {
    str.remove_prefix(1);
    auto result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, value_type::array);
#ifdef JSONC_USE_EXPECTED
    auto& res = result.template as<typename basic_jsonc<B, A, Allocator>::array_type>()->get();
#else
    auto& res = result.template as<typename basic_jsonc<B, A, Allocator>::array_type>();
#endif
    bool requre_value = false;
    while (!str.empty()) {
        auto element_comment_before = make_parser_comments(allocator);
        JSONC_PARSER_TRY((extract_comments<A, Check>(str, element_comment_before, ignore_comments, context, allocator)));
        if (str.empty()) { JSONC_PARSER_ERROR_AT(unterminated_array, context, str, "unterminated array; expected a value or ']'"); }

        if (str.starts_with(']')) {
            if (requre_value) { JSONC_PARSER_ERROR_AT(trailing_comma, context, str, "trailing comma is not allowed before ']'"); }
            str.remove_prefix(1);
            auto comments_after = make_parser_comments(allocator);
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }

        auto value = parse_basic_jsonc_impl<B, A, Check>(
            str,
            std::move(element_comment_before),
            allow_trailing_comma,
            ignore_comments,
            float_keep_precision,
            depth,
            context,
            allocator
        );

        JSONC_PARSER_PROPAGATE(value);

        if (str.empty()) { JSONC_PARSER_ERROR_AT(unterminated_array, context, str, "unterminated array; expected ',' or ']' after array element"); }

        switch (str.front()) {
        case ']': {
            res.push_back(std::move(parser_value<Check>(value)));
            str.remove_prefix(1);
            auto comments_after = make_parser_comments(allocator);
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
        case ',': {
            str.remove_prefix(1);
            if constexpr (A) {
                JSONC_PARSER_TRY(
                    (extarct_comma_back_comments<A, Check>(str, parser_value<Check>(value).after_comments(), ignore_comments, context, allocator))
                );
            }
            if (!allow_trailing_comma) { requre_value = true; }
            break;
        }
        default:
            JSONC_PARSER_ERROR_AT(
                expected_array_separator,
                context,
                str,
                diagnostic_format(allocator, "expected ',' or ']' after array element; found {}", std::string_view(diagnostic_token(str, allocator)))
            );
        }
        res.push_back(std::move(parser_value<Check>(value)));
    }
    JSONC_PARSER_ERROR_AT(unterminated_array, context, str, "unterminated array; expected a value or ']'");
}

/**
 * Parse an object from @p str, including key, value and surrounding comments.
 * @param comments_before Leading comments to attach when enabled.
 * @param allow_trailing_comma Permit a trailing comma.
 * @param ignore_comments Discard comments during parsing.
 * @param float_keep_precision Control preservation of float text in nested values.
 * @return The object value or a parse error. Later duplicate keys replace earlier values.
 * @pre @p str starts with '{'.
 */
template <bool B, bool A, bool Check, typename Allocator = std::allocator<std::byte>>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_object(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           allow_trailing_comma,
    bool                           ignore_comments,
    bool                           float_keep_precision,
    std::size_t                    depth,
    const parse_context&           context,
    const Allocator&               allocator
) {
    str.remove_prefix(1);
    auto result = std::make_obj_using_allocator<basic_jsonc<B, A, Allocator>>(allocator, value_type::object);
#ifdef JSONC_USE_EXPECTED
    auto& res = result.template as<typename basic_jsonc<B, A, Allocator>::object_type>()->get();
#else
    auto& res = result.template as<typename basic_jsonc<B, A, Allocator>::object_type>();
#endif
    bool requre_value = false;
    while (!str.empty()) {

        auto pair_comment_before = make_parser_comments(allocator);
        JSONC_PARSER_TRY((extract_comments<A, Check>(str, pair_comment_before, ignore_comments, context, allocator)));
        if (str.empty()) { JSONC_PARSER_ERROR_AT(unterminated_object, context, str, "unterminated object; expected a quoted key or '}'"); }

        if (str.starts_with('}')) {
            if (requre_value) { JSONC_PARSER_ERROR_AT(trailing_comma, context, str, "trailing comma is not allowed before '}'"); }
            str.remove_prefix(1);
            auto comments_after = make_parser_comments(allocator);
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }


        if (str.front() != '\"') {
            JSONC_PARSER_ERROR_AT(
                expected_object_key,
                context,
                str,
                diagnostic_format(allocator, "expected a double-quoted object key; found {}", std::string_view(diagnostic_token(str, allocator)))
            );
        }
        auto key = parse_string<B, A, Check>(str, std::move(pair_comment_before), ignore_comments, float_keep_precision, context, allocator);

        JSONC_PARSER_PROPAGATE(key);

        [[maybe_unused]] const auto separator_position = str;
        if (get_current_char(str) != ':') {
            JSONC_PARSER_ERROR_AT(
                expected_colon,
                context,
                separator_position,
                diagnostic_format(
                    allocator,
                    "expected ':' after object key; found {}",
                    std::string_view(diagnostic_token(separator_position, allocator))
                )
            );
        }
        auto value = parse_basic_jsonc<B, A, Check>(str, allow_trailing_comma, ignore_comments, float_keep_precision, depth, context, allocator);

        JSONC_PARSER_PROPAGATE(value);

        if (str.empty()) { JSONC_PARSER_ERROR_AT(unterminated_object, context, str, "unterminated object; expected ',' or '}' after object member"); }

        auto& parsed_key   = parser_value<Check>(key);
        auto& parsed_value = parser_value<Check>(value);
#ifdef JSONC_USE_EXPECTED
        auto& key_str = parsed_key.template as<typename basic_jsonc<B, A, Allocator>::string_type>()->get();
#else
        auto& key_str = parsed_key.template as<typename basic_jsonc<B, A, Allocator>::string_type>();
#endif
        auto  stored       = object_parser_access::insert_or_assign(res, std::move(key_str), std::move(parsed_value));
        auto& stored_value = stored->second;

        if constexpr (A) {
            res.key_before_comments(stored->first) = std::move(parsed_key.before_comments());
            res.key_after_comments(stored->first)  = std::move(parsed_key.after_comments());
        }

        switch (str.front()) {
        case '}': {
            str.remove_prefix(1);
            auto comments_after = make_parser_comments(allocator);
            JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_after, ignore_comments, context, allocator)));
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
        case ',':
            str.remove_prefix(1);
            if constexpr (A) {
                JSONC_PARSER_TRY((extarct_comma_back_comments<A, Check>(str, stored_value.after_comments(), ignore_comments, context, allocator)));
            }
            if (!allow_trailing_comma) { requre_value = true; }
            break;
        default:
            JSONC_PARSER_ERROR_AT(
                expected_object_separator,
                context,
                str,
                diagnostic_format(allocator, "expected ',' or '}}' after object member; found {}", std::string_view(diagnostic_token(str, allocator)))
            );
        }
    }
    JSONC_PARSER_ERROR_AT(unterminated_object, context, str, "unterminated object; expected a quoted key or '}'");
}

template <bool B, bool A, bool Check, typename Allocator>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_basic_jsonc_impl(
    std::string_view&              str,
    parser_comments_t<Allocator>&& comments_before,
    bool                           allow_trailing_comma,
    bool                           ignore_comments,
    bool                           float_keep_precision,
    std::size_t                    depth,
    const parse_context&           context,
    const Allocator&               allocator
) {
    if (str.empty()) { JSONC_PARSER_ERROR_AT(expected_value, context, str, "expected a JSON value; found end of input"); }
    switch (str.front()) {
    case 't':
        return parse_boolean<true, B, A, Check>(str, std::move(comments_before), ignore_comments, float_keep_precision, context, allocator);
    case 'f':
        return parse_boolean<false, B, A, Check>(str, std::move(comments_before), ignore_comments, float_keep_precision, context, allocator);
    case 'n':
        return parse_null<B, A, Check>(str, std::move(comments_before), ignore_comments, float_keep_precision, context, allocator);
    case ']': // NOLINT(bugprone-branch-clone): Error messages differ when detailed diagnostics are enabled.
    case '}':
        JSONC_PARSER_ERROR_AT(
            expected_value,
            context,
            str,
            diagnostic_format(allocator, "unexpected closing delimiter {}; expected a JSON value", std::string_view(diagnostic_token(str, allocator)))
        );
    case '\0':
    case static_cast<char>(std::char_traits<char>::eof()):
        JSONC_PARSER_ERROR_AT(unexpected_end_marker, context, str, "unexpected end marker; expected a JSON value");
    case '-':
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
        return parse_number<B, A, Check>(str, std::move(comments_before), ignore_comments, float_keep_precision, context, allocator);
    case '[':
        if (depth >= context.depth_limit) {
            JSONC_PARSER_ERROR_AT(
                max_depth_exceeded,
                context,
                str,
                diagnostic_format(allocator, "maximum nesting depth exceeded (limit: {})", context.depth_limit)
            );
        }
        return parse_list<B, A, Check>(
            str,
            std::move(comments_before),
            allow_trailing_comma,
            ignore_comments,
            float_keep_precision,
            depth + 1,
            context,
            allocator
        );
    case '{':
        if (depth >= context.depth_limit) {
            JSONC_PARSER_ERROR_AT(
                max_depth_exceeded,
                context,
                str,
                diagnostic_format(allocator, "maximum nesting depth exceeded (limit: {})", context.depth_limit)
            );
        }
        return parse_object<B, A, Check>(
            str,
            std::move(comments_before),
            allow_trailing_comma,
            ignore_comments,
            float_keep_precision,
            depth + 1,
            context,
            allocator
        );
    case '\"':
        return parse_string<B, A, Check>(str, std::move(comments_before), ignore_comments, float_keep_precision, context, allocator);
    default:
        break;
    }
    JSONC_PARSER_ERROR_AT(
        expected_value,
        context,
        str,
        diagnostic_format(allocator, "expected a JSON value; found {}", std::string_view(diagnostic_token(str, allocator)))
    );
}

template <bool B, bool A, bool Check, typename Allocator>
inline parser_result<Check, basic_jsonc<B, A, Allocator>, Allocator> parse_basic_jsonc(
    std::string_view&    str,
    bool                 allow_trailing_comma,
    bool                 ignore_comments,
    bool                 float_keep_precision,
    std::size_t          depth,
    const parse_context& context,
    const Allocator&     allocator
) {
    auto comments_before = make_parser_comments(allocator);
    JSONC_PARSER_TRY((extract_comments<A, Check>(str, comments_before, ignore_comments, context, allocator)));
    return parse_basic_jsonc_impl<B, A, Check>(
        str,
        std::move(comments_before),
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        depth,
        context,
        allocator
    );
}

template <bool B, bool A, bool Check>
inline parser_result<Check, basic_jsonc<B, A>, std::allocator<std::byte>> parse_basic_jsonc(
    std::string_view&    str,
    bool                 allow_trailing_comma,
    bool                 ignore_comments,
    bool                 float_keep_precision,
    std::size_t          depth,
    const parse_context& context
) {
    return parse_basic_jsonc<B, A, Check, std::allocator<std::byte>>(
        str,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        depth,
        context,
        std::allocator<std::byte>{}
    );
}

#undef JSONC_PARSER_TRY
#undef JSONC_PARSER_PROPAGATE
#undef JSONC_PARSER_ERROR_AT
#undef JSONC_PARSER_ERROR

} // namespace detail
} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE
