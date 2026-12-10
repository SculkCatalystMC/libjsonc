// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "exception.hpp"
#include "type.hpp"
#include <atomic>
#include <charconv>
#if defined(__APPLE__) && (!defined(__ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__) || __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ < 260000)
#include <cerrno>
#include <cstdlib>
#endif

#ifndef JSONC_MAX_PARSE_DEPTH
#define JSONC_MAX_PARSE_DEPTH 128
#endif

namespace sculk::jsonc::inline abi_v2_0_0 {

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

class object_parser_access {
public:
    template <typename Object, typename Value>
    static auto insert_or_assign(Object& object, std::string&& key, Value&& value) {
        auto [it, inserted] = object.storage_.try_emplace_owned(std::move(key), std::forward<Value>(value));
        // NOLINTNEXTLINE(bugprone-use-after-move): duplicate keys do not consume the mapped argument.
        if (!inserted) { it->second = std::forward<Value>(value); }
        return it;
    }
};

/**
 * Dispatch one value from @p str after its leading comments have been extracted.
 * @tparam B Preserve object insertion order.
 * @tparam A Enable comment storage.
 * @param str Input cursor, advanced as characters are consumed.
 * @param comments_before Leading comments to attach when comments are enabled.
 * @param allow_trailing_comma Permit a trailing comma in arrays and objects.
 * @param ignore_comments Discard comments during parsing.
 * @param float_keep_precision Preserve non-scientific float text if formatting changes it.
 * @return Parsed value or a parse error in the configured error mode.
 * @note This parses one value and does not require the remaining input to be empty.
 */
template <bool B, bool A>
JSONC_PARSE_RESULT(basic_jsonc<B, A>) parse_basic_jsonc_impl(
    std::string_view& str,
    std::vector<std::string>&& comments_before,
    bool allow_trailing_comma,
    bool ignore_comments,
    bool float_keep_precision,
    std::size_t depth,
    std::size_t depth_limit
);

/**
 * Extract leading comments and parse one value from @p str.
 * @tparam B Preserve object insertion order.
 * @tparam A Enable comment storage.
 * @param str Input cursor, advanced as characters are consumed.
 * @param allow_trailing_comma Permit a trailing comma in arrays and objects.
 * @param ignore_comments Discard comments; required for comments when A is false.
 * @param float_keep_precision Preserve non-scientific float text if formatting changes it.
 * @return Parsed value or a parse error; trailing input can remain in @p str.
 */
template <bool B, bool A>
JSONC_PARSE_RESULT(basic_jsonc<B, A>) parse_basic_jsonc(
    std::string_view& str,
    bool allow_trailing_comma,
    bool ignore_comments,
    bool float_keep_precision,
    std::size_t depth,
    std::size_t depth_limit
);

namespace {

/**
 * Extract a comment after its initial slash has already been consumed.
 * @param s Input cursor starting with '*' or '/', advanced past the comment.
 * @return A view of the comment body borrowing the original input.
 * @note Unterminated block comments and invalid input report a parse error.
 */
inline JSONC_PARSE_RESULT(std::string_view) extract_comment(std::string_view& s) {
    if (s.empty()) { JSONC_DETAIL_PARSE_ERROR("unexpected eof encountered"); }
    std::size_t      i = 0;
    std::string_view result;
    switch (s[i++]) {
    case '*': {
        while (i < s.size()) {
            switch (s[i++]) {
            case static_cast<char>(std::char_traits<char>::eof()):
            case '\0':
                JSONC_DETAIL_PARSE_ERROR("unexpected eof encountered");
            case '*': {
                if (i == s.size()) { JSONC_DETAIL_PARSE_ERROR("unexpected eof encountered"); }
                switch (s[i]) {
                case '/':
                    result = s.substr(1, i - 2);
                    s.remove_prefix(std::min(i + 1, s.size()));
                    return result;
                default:
                    continue;
                }
            }
            default:
                continue;
            }
        }
        break;
    }
    case '/': {
        while (i < s.size()) {
            switch (s[i++]) {
            case static_cast<char>(std::char_traits<char>::eof()):
            case '\0':
                JSONC_DETAIL_PARSE_ERROR("unexpected eof encountered");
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
            switch (s[i++]) {
            case static_cast<char>(std::char_traits<char>::eof()):
            case '\0':
                s.remove_prefix(std::min(i, s.size()));
                JSONC_DETAIL_PARSE_ERROR("unexpected eof encountered");
            default:
                break;
            }
        }
        break;
    }
    }
    JSONC_DETAIL_PARSE_ERROR("invalid comments");
}

/// Advance @p s past leading characters recognized by std::isspace.
inline void skip_spaces(std::string_view& s) noexcept {
    std::size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) { ++i; }
    s.remove_prefix(i);
}

/// Advance @p s past leading spaces, tabs, vertical tabs and form feeds, but not line breaks.
inline void skip_spaces_nolinefeed(std::string_view& s) noexcept {
    std::size_t i                  = 0;
    static auto isspace_nolinefeed = [](char c) { return c == ' ' || c == '\t' || c == '\v' || c == '\f'; };
    while (i < s.size() && isspace_nolinefeed(s[i])) { ++i; }
    s.remove_prefix(i);
}

/// Append nonempty comment lines, trimming leading whitespace and block-style markers as implemented.
inline void parse_comments(std::string_view comment, std::vector<std::string>& result) {
    std::size_t pos = 0;
    while ((pos = comment.find('\n')) != std::string::npos) {
        if (pos != 0) {
            auto line = comment.substr(0, pos);
            while (!line.empty() && std::isspace(line.front())) { line.remove_prefix(1); }
            if (!line.empty() && line.starts_with('*')) { line.remove_prefix(1); }
            if (!line.empty() && std::isspace(line.front())) { line.remove_prefix(1); }
            if (!line.empty()) { result.emplace_back(line); }
        }
        comment.remove_prefix(pos + 1);
    }
    while (!comment.empty() && std::isspace(comment.front())) { comment.remove_prefix(1); }
    if (!comment.empty()) { result.emplace_back(comment); }
}

/**
 * Consume leading whitespace and comments from @p s.
 * @tparam A Enable storing parsed comment lines.
 * @param comments Destination to which retained lines are appended.
 * @param ignore_comments Discard comments; if A is false, comments require this flag.
 * @return True on success, false for rejected comments or parse failure in non-throwing modes.
 * @note In exception mode malformed comments can throw.
 */
template <bool A>
inline bool extract_comments(std::string_view& s, std::vector<std::string>& comments, bool ignore_comments) {
    skip_spaces(s);
    while (s.starts_with('/')) {
        s.remove_prefix(1);
        auto comment = extract_comment(s);
#ifdef JSONC_NO_EXCEPTION
        if (!comment) { return false; }
        const auto text = *comment;
#else
        const auto text = comment;
#endif
        if constexpr (A) {
            if (!ignore_comments) { parse_comments(text, comments); }
        } else {
            if (!ignore_comments) { return false; }
        }
        skip_spaces(s);
    }
    return true;
}

/**
 * Consume horizontal whitespace and at most one comment after a comma.
 * @tparam A Enable storing parsed comment lines.
 * @param s Input cursor, advanced past consumed text.
 * @param comments Destination to which retained lines are appended.
 * @param ignore_comments Discard comments; if A is false, comments require this flag.
 * @return True on success, false for rejected comments or parse failure in non-throwing modes.
 * @note In exception mode malformed comments can throw.
 */
template <bool A>
inline bool extarct_comma_back_comments(std::string_view& s, std::vector<std::string>& comments, bool ignore_comments) {
    skip_spaces_nolinefeed(s);
    if (s.starts_with('/')) {
        s.remove_prefix(1);
        auto comment = extract_comment(s);
#ifdef JSONC_NO_EXCEPTION
        if (!comment) { return false; }
        const auto text = *comment;
#else
        const auto text = comment;
#endif
        if constexpr (A) {
            if (!ignore_comments) { parse_comments(text, comments); }
        } else {
            if (!ignore_comments) { return false; }
        }
    }
    return true;
}

/// Consume and return the first character of @p s, or return NUL without advancing if empty.
inline constexpr char get_current_char(std::string_view& s) {
    if (s.empty()) { return '\0'; }
    char c = s.front();
    s.remove_prefix(1);
    return c;
}

/**
 * Parse all of @p num_str as a finite long double.
 * @param out Destination for the parsed value.
 * @return True if conversion consumed the input and produced a finite value.
 */
inline bool parse_float_compat(std::string_view num_str, long double& out) {
#if !defined(__APPLE__) || (defined(__ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__) && __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ >= 260000)
    auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), out);
    return ec == std::errc() && ptr == num_str.data() + num_str.size() && std::isfinite(out);
#else
    std::string buf{num_str};
    char*       end    = nullptr;
    errno              = 0;
    long double parsed = std::strtold(buf.c_str(), &end);
    if (end == buf.c_str() || end != buf.c_str() + buf.size() || errno == ERANGE || !std::isfinite(parsed)) { return false; }
    out = parsed;
    return true;
#endif
}

/// Parse the null prefix from @p str, attach supplied comments when enabled, and consume following comments.
/// @return The value or a parse error.
template <bool B, bool A>
inline JSONC_PARSE_RESULT(
    basic_jsonc<B, A>
) parse_null(std::string_view& str, std::vector<std::string>&& comments_before, bool ignore_comments, bool) {
    if (str.starts_with("null")) {
        str.remove_prefix(4);
        basic_jsonc<B, A>        result{nullptr};
        std::vector<std::string> comments_after{};
        if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
        if constexpr (A) {
            result.before_comments() = std::move(comments_before);
            result.after_comments()  = std::move(comments_after);
        }
        return result;
    }
    JSONC_DETAIL_PARSE_ERROR("invalid value");
}

/// Parse the boolean prefix selected by Value from @p str and consume following comments.
/// @param comments_before Leading comments to attach when enabled.
/// @param ignore_comments Discard comments during parsing.
/// @return The value or a parse error.
template <bool Value, bool B, bool A>
inline JSONC_PARSE_RESULT(
    basic_jsonc<B, A>
) parse_boolean(std::string_view& str, std::vector<std::string>&& comments_before, bool ignore_comments, bool) {
    if constexpr (Value == true) {
        if (str.starts_with("true")) {
            str.remove_prefix(4);
            basic_jsonc<B, A>        result{true};
            std::vector<std::string> comments_after{};
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
    } else {
        if (str.starts_with("false")) {
            str.remove_prefix(5);
            basic_jsonc<B, A>        result{false};
            std::vector<std::string> comments_after{};
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
    }
    JSONC_DETAIL_PARSE_ERROR("invalid value");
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

    if (i < n && s[i] == '-') {
        ++i;
        is_negative = true;
    }

    if (i >= n || !is_digit(s[i])) { return {}; }

    if (s[i] == '0') {
        ++i;
    } else {
        while (i < n && is_digit(s[i])) { ++i; }
    }

    if (i < n && s[i] == '.') {
        is_int = false;
        auto j = i++;
        while (i < n && is_digit(s[i])) { ++i; }
        if (i == j + 1) {
            auto num = s.substr(0, j);
            s.remove_prefix(j);
            return num;
        }
    }

    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        is_int        = false;
        is_scientific = true;
        auto j        = i++;
        if (i < n && (s[i] == '+' || s[i] == '-')) { ++i; }
        if (i >= n || !is_digit(s[i])) {
            auto num = s.substr(0, j);
            s.remove_prefix(j);
            return num;
        }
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
 * @param float_keep_precision Keep non-scientific float text when conversion changes its formatting.
 * @return A numeric value, using textual storage when conversion fails, or a parse error.
 * @note Float text has trailing zeroes and a final decimal point removed before conversion.
 */
template <bool B, bool A>
inline JSONC_PARSE_RESULT(
    basic_jsonc<B, A>
) parse_number(std::string_view& str, std::vector<std::string>&& comments_before, bool ignore_comments, bool float_keep_precision) {
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(str, is_int, is_negative, is_scientific);
    if (num_str.empty()) { JSONC_DETAIL_PARSE_ERROR("invalid number"); }

    basic_jsonc<B, A> result{};

    if (is_int) {
        if (is_negative) {
            std::int64_t res{};
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = basic_big_integer::from_text(num_str);
                if (!big_integer) { JSONC_DETAIL_PARSE_ERROR("invalid big integer"); }
                result = std::move(*big_integer);
            } else {
                result = res;
            }
        } else {
            std::uint64_t res{};
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = basic_big_integer::from_text(num_str);
                if (!big_integer) { JSONC_DETAIL_PARSE_ERROR("invalid big integer"); }
                result = std::move(*big_integer);
            } else {
                result = res;
            }
        }
    } else {
        while (num_str.ends_with('0')) { num_str.remove_suffix(1); }
        if (num_str.ends_with('.')) { num_str.remove_suffix(1); }
        long double res{};
        if (!parse_float_compat(num_str, res)) {
            auto high_precision_float = basic_high_precision_float::from_text(num_str);
            if (!high_precision_float) { JSONC_DETAIL_PARSE_ERROR("invalid high-precision float"); }
            result = std::move(*high_precision_float);
        } else {
            if (float_keep_precision && !is_scientific && std::format("{}", res) != num_str) {
                auto high_precision_float = basic_high_precision_float::from_text(num_str);
                if (!high_precision_float) { JSONC_DETAIL_PARSE_ERROR("invalid high-precision float"); }
                result = std::move(*high_precision_float);
            } else {
                result = res;
            }
        }
    }

    std::vector<std::string> comments_after{};
    if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
    if constexpr (A) {
        result.before_comments() = std::move(comments_before);
        result.after_comments()  = std::move(comments_after);
    }
    return result;
}

/// Consume four hexadecimal digits from @p s and return their value, or report a parse error.
inline JSONC_PARSE_RESULT(int) get_codepoint(std::string_view& s) {
    int codepoint = 0;
    for (const auto factor : {12u, 8u, 4u, 0u}) {
        auto current = get_current_char(s);
        if (current >= '0' && current <= '9') {
            codepoint += static_cast<int>((static_cast<std::uint32_t>(current) - 0x30u) << factor);
        } else if (current >= 'A' && current <= 'F') {
            codepoint += static_cast<int>((static_cast<std::uint32_t>(current) - 0x37u) << factor);
        } else if (current >= 'a' && current <= 'f') {
            codepoint += static_cast<int>((static_cast<std::uint32_t>(current) - 0x57u) << factor);
        } else {
            JSONC_DETAIL_PARSE_ERROR("invalid code point");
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
template <bool B, bool A>
inline JSONC_PARSE_RESULT(
    basic_jsonc<B, A>
) parse_string(std::string_view& str, std::vector<std::string>&& comments_before, bool ignore_comments, bool) {
    str.remove_prefix(1);
    basic_jsonc<B, A> result{value_type::string};
#ifdef JSONC_USE_EXPECTED
    auto& res = result.template as<std::string>()->get();
#else
    auto& res = result.template as<std::string>();
#endif
    std::vector<std::string> comments_after{};
    while (!str.empty()) {
        const auto plain_end = str.find_first_of("\"\\");
        const auto count     = plain_end == std::string_view::npos ? str.size() : plain_end;
        res.append(str.data(), count);
        str.remove_prefix(count);
        if (str.empty()) { break; }
        auto current = get_current_char(str);
        switch (current) {
        case '\"': {
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
        case '\\': {
            switch (get_current_char(str)) {
            case '\r':
            case '\n': {
                JSONC_DETAIL_PARSE_ERROR("unexpected line break encountered in string");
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
#ifdef JSONC_NO_EXCEPTION
                int codepoint1{};
                if (auto getted = get_codepoint(str); getted) {
                    codepoint1 = *getted;
                } else {
                    JSONC_DETAIL_PARSE_ERROR("invalid code point");
                }
#else
                int codepoint1 = get_codepoint(str);
#endif
                int codepoint = codepoint1;
                if (0xD800 <= codepoint1 && codepoint1 <= 0xDBFF) {
                    if (get_current_char(str) == '\\' && get_current_char(str) == 'u') {
#ifdef JSONC_NO_EXCEPTION
                        int codepoint2{};
                        if (auto getted = get_codepoint(str); getted) {
                            codepoint2 = *getted;
                        } else {
                            JSONC_DETAIL_PARSE_ERROR("invalid code point");
                        }
#else
                        int codepoint2 = get_codepoint(str);
#endif
                        if ((0xDC00 <= codepoint2 && codepoint2 <= 0xDFFF)) {
                            codepoint = static_cast<int>(
                                (static_cast<std::uint32_t>(codepoint1) << 10u) + static_cast<std::uint32_t>(codepoint2) - 0x35FDC00u
                            );
                        } else {
                            JSONC_DETAIL_PARSE_ERROR("invalid code point");
                        }
                    } else {
                        JSONC_DETAIL_PARSE_ERROR("invalid code point");
                    }
                } else {
                    if (0xDC00 <= codepoint1 && codepoint1 <= 0xDFFF) { JSONC_DETAIL_PARSE_ERROR("invalid code point"); }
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
                JSONC_DETAIL_PARSE_ERROR("invalid code point");
            }
            break;
        }
        default: {
            res.push_back(current);
            break;
        }
        }
    }
    JSONC_DETAIL_PARSE_ERROR("invalid code point");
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
template <bool B, bool A>
inline JSONC_PARSE_RESULT(basic_jsonc<B, A>) parse_list(
    std::string_view&          str,
    std::vector<std::string>&& comments_before,
    bool                       allow_trailing_comma,
    bool                       ignore_comments,
    bool                       float_keep_precision,
    std::size_t                depth,
    std::size_t                depth_limit
) {
    str.remove_prefix(1);
    basic_jsonc<B, A> result{value_type::array};
#ifdef JSONC_USE_EXPECTED
    auto& res = result.template as<typename basic_jsonc<B, A>::array_type>()->get();
#else
    auto& res = result.template as<typename basic_jsonc<B, A>::array_type>();
#endif
    bool requre_value = false;
    while (!str.empty()) {
        std::vector<std::string> element_comment_before;
        if (!extract_comments<A>(str, element_comment_before, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }

        if (str.starts_with(']')) {
            if (requre_value) { JSONC_DETAIL_PARSE_ERROR("trailing comma"); }
            str.remove_prefix(1);
            std::vector<std::string> comments_after{};
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }

        auto value = parse_basic_jsonc_impl<B, A>(
            str,
            std::move(element_comment_before),
            allow_trailing_comma,
            ignore_comments,
            float_keep_precision,
            depth,
            depth_limit
        );

#ifdef JSONC_USE_EXPECTED
        if (!value) { return std::unexpected(std::move(value.error())); }
#elif defined(JSONC_NO_EXCEPTION)
        if (!value) { return std::nullopt; }
#endif

        if (str.empty()) { JSONC_DETAIL_PARSE_ERROR("invalid array"); }

        switch (str.front()) {
        case ']': {
#ifdef JSONC_NO_EXCEPTION
            res.push_back(std::move(*value));
#else
            res.push_back(std::move(value));
#endif
            str.remove_prefix(1);
            std::vector<std::string> comments_after{};
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
        case ',': {
            str.remove_prefix(1);
            if constexpr (A) {
#ifdef JSONC_NO_EXCEPTION
                if (!extarct_comma_back_comments<A>(str, value->after_comments(), ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
#else
                if (!extarct_comma_back_comments<A>(str, value.after_comments(), ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
#endif
            }
            if (!allow_trailing_comma) { requre_value = true; }
            break;
        }
        default:
            JSONC_DETAIL_PARSE_ERROR("invalid array");
        }
#ifdef JSONC_NO_EXCEPTION
        res.push_back(std::move(*value));
#else
        res.push_back(std::move(value));
#endif
    }
    JSONC_DETAIL_PARSE_ERROR("invalid array");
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
template <bool B, bool A>
inline JSONC_PARSE_RESULT(basic_jsonc<B, A>) parse_object(
    std::string_view&          str,
    std::vector<std::string>&& comments_before,
    bool                       allow_trailing_comma,
    bool                       ignore_comments,
    bool                       float_keep_precision,
    std::size_t                depth,
    std::size_t                depth_limit
) {
    str.remove_prefix(1);
    basic_jsonc<B, A> result{value_type::object};
#ifdef JSONC_USE_EXPECTED
    auto& res = result.template as<typename basic_jsonc<B, A>::object_type>()->get();
#else
    auto& res = result.template as<typename basic_jsonc<B, A>::object_type>();
#endif
    bool requre_value = false;
    while (!str.empty()) {

        std::vector<std::string> pair_comment_before;
        if (!extract_comments<A>(str, pair_comment_before, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
        if (str.empty()) { JSONC_DETAIL_PARSE_ERROR("invalid object"); }

        if (str.starts_with('}')) {
            if (requre_value) { JSONC_DETAIL_PARSE_ERROR("trailing comma"); }
            str.remove_prefix(1);
            std::vector<std::string> comments_after{};
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }


        if (str.front() != '\"') { JSONC_DETAIL_PARSE_ERROR("key must be a string"); }
        auto key = parse_string<B, A>(str, std::move(pair_comment_before), ignore_comments, float_keep_precision);

#ifdef JSONC_USE_EXPECTED
        if (!key) { return std::unexpected(std::move(key.error())); }
#elif defined(JSONC_NO_EXCEPTION)
        if (!key) { return std::nullopt; }
#endif

        if (get_current_char(str) != ':') { JSONC_DETAIL_PARSE_ERROR("illegal key and value separator"); }
        auto value = parse_basic_jsonc<B, A>(str, allow_trailing_comma, ignore_comments, float_keep_precision, depth, depth_limit);

#ifdef JSONC_USE_EXPECTED
        if (!value) { return std::unexpected(std::move(value.error())); }
#elif defined(JSONC_NO_EXCEPTION)
        if (!value) { return std::nullopt; }
#endif

        if (str.empty()) { JSONC_DETAIL_PARSE_ERROR("invalid object"); }

#ifdef JSONC_NO_EXCEPTION
        auto& parsed_key   = *key;
        auto& parsed_value = *value;
#else
        auto& parsed_key   = key;
        auto& parsed_value = value;
#endif
#ifdef JSONC_USE_EXPECTED
        auto& key_str = parsed_key.template as<std::string>()->get();
#else
        auto& key_str = parsed_key.template as<std::string>();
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
            std::vector<std::string> comments_after{};
            if (!extract_comments<A>(str, comments_after, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
            if constexpr (A) {
                result.before_comments() = std::move(comments_before);
                result.after_comments()  = std::move(comments_after);
            }
            return result;
        }
        case ',':
            str.remove_prefix(1);
            if constexpr (A) {
                if (!extarct_comma_back_comments<A>(str, stored_value.after_comments(), ignore_comments)) {
                    JSONC_DETAIL_PARSE_ERROR("invalid comments");
                }
            }
            if (!allow_trailing_comma) { requre_value = true; }
            break;
        default:
            JSONC_DETAIL_PARSE_ERROR("invalid object");
        }
    }
    JSONC_DETAIL_PARSE_ERROR("invalid object");
}

} // namespace

template <bool B, bool A>
inline JSONC_PARSE_RESULT(basic_jsonc<B, A>) parse_basic_jsonc_impl(
    std::string_view&          str,
    std::vector<std::string>&& comments_before,
    bool                       allow_trailing_comma,
    bool                       ignore_comments,
    bool                       float_keep_precision,
    std::size_t                depth,
    std::size_t                depth_limit
) {
    if (str.empty()) { JSONC_DETAIL_PARSE_ERROR("empty string"); }
    switch (str.front()) {
    case 't':
        return parse_boolean<true, B, A>(str, std::move(comments_before), ignore_comments, float_keep_precision);
    case 'f':
        return parse_boolean<false, B, A>(str, std::move(comments_before), ignore_comments, float_keep_precision);
    case 'n':
        return parse_null<B, A>(str, std::move(comments_before), ignore_comments, float_keep_precision);
    case ']': // NOLINT(bugprone-branch-clone): Error messages differ when detailed diagnostics are enabled.
    case '}':
        JSONC_DETAIL_PARSE_ERROR("unclosed bracket");
    case static_cast<char>(std::char_traits<char>::eof()):
        JSONC_DETAIL_PARSE_ERROR("unexpected eof encountered");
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
        return parse_number<B, A>(str, std::move(comments_before), ignore_comments, float_keep_precision);
    case '[':
        if (depth >= depth_limit) { JSONC_DETAIL_PARSE_ERROR("maximum nesting depth exceeded"); }
        return parse_list<B, A>(str, std::move(comments_before), allow_trailing_comma, ignore_comments, float_keep_precision, depth + 1, depth_limit);
    case '{':
        if (depth >= depth_limit) { JSONC_DETAIL_PARSE_ERROR("maximum nesting depth exceeded"); }
        return parse_object<B, A>(
            str,
            std::move(comments_before),
            allow_trailing_comma,
            ignore_comments,
            float_keep_precision,
            depth + 1,
            depth_limit
        );
    case '\"':
        return parse_string<B, A>(str, std::move(comments_before), ignore_comments, float_keep_precision);
    default:
        break;
    }
    JSONC_DETAIL_PARSE_ERROR("illegal escape");
}

template <bool B, bool A>
inline JSONC_PARSE_RESULT(basic_jsonc<B, A>) parse_basic_jsonc(
    std::string_view& str,
    bool              allow_trailing_comma,
    bool              ignore_comments,
    bool              float_keep_precision,
    std::size_t       depth,
    std::size_t       depth_limit
) {
    std::vector<std::string> comments_before{};
    if (!extract_comments<A>(str, comments_before, ignore_comments)) { JSONC_DETAIL_PARSE_ERROR("invalid comments"); }
    return parse_basic_jsonc_impl<B, A>(
        str,
        std::move(comments_before),
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        depth,
        depth_limit
    );
}

} // namespace detail
} // namespace sculk::jsonc::inline abi_v2_0_0
