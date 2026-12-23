// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "type.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <type_traits>

namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail {

template <bool TryDump, typename Allocator>
using allocator_dump_result_t =
    std::conditional_t<TryDump, std::optional<allocator_string_t<Allocator>>, JSONC_SERIALIZATION_RESULT(allocator_string_t<Allocator>)>;

struct utf8_validation {
    std::size_t offset;
    const char* reason;
};

[[nodiscard]] inline utf8_validation validate_utf8(std::string_view text) noexcept {
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto start = pos;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks pos against text.size().
        const auto first = static_cast<std::uint8_t>(text[pos++]);
        if (first < 0x80) { continue; }

        std::size_t   count;
        std::uint32_t codepoint;
        std::uint32_t minimum;
        if (first >= 0xC2 && first <= 0xDF) {
            count     = 1;
            codepoint = first & 0x1Fu;
            minimum   = 0x80;
        } else if (first >= 0xE0 && first <= 0xEF) {
            count     = 2;
            codepoint = first & 0x0Fu;
            minimum   = 0x800;
        } else if (first >= 0xF0 && first <= 0xF4) {
            count     = 3;
            codepoint = first & 0x07u;
            minimum   = 0x10000;
        } else {
            return {start, "invalid leading byte"};
        }
        if (count > text.size() - pos) { return {start, "truncated sequence"}; }
        for (std::size_t i = 0; i < count; ++i) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): count was checked against the remaining length.
            const auto next = static_cast<std::uint8_t>(text[pos++]);
            if ((next & 0xC0u) != 0x80u) { return {pos - 1, "invalid continuation byte"}; }
            codepoint = (codepoint << 6u) | (next & 0x3Fu);
        }
        if (codepoint < minimum) { return {start, "overlong sequence"}; }
        if (codepoint > 0x10FFFF) { return {start, "code point exceeds U+10FFFF"}; }
        if (codepoint >= 0xD800 && codepoint <= 0xDFFF) { return {start, "surrogate code point"}; }
    }
    return {text.size(), nullptr};
}

[[nodiscard]] inline bool valid_utf8(std::string_view text) noexcept { return validate_utf8(text).reason == nullptr; }

template <typename Allocator>
class serialization_writer {
    using string_type = allocator_string_t<Allocator>;

    string_type&     output_;
    string_type      indent_space_;
    int              indent_;
    bool             line_feed_;
    bool             ensure_ascii_;
    bool             ignore_comments_;
    bool             multi_line_comments_format_;
    bool             sanitize_block_comments_;
    std::size_t      invalid_byte_        = 0;
    bool             invalid_key_         = false;
    bool             non_finite_float_    = false;
    const char*      invalid_utf8_reason_ = nullptr;
    string_type      invalid_excerpt_;
    string_type      error_path_;
    std::string_view comment_location_;
    enum class comment_error { none, terminator, end_marker, utf8 };
    comment_error invalid_comment_      = comment_error::none;
    std::size_t   invalid_comment_line_ = 0;
    std::size_t   invalid_comment_byte_ = 0;

    void set_excerpt(std::string_view text, std::size_t offset) {
#if !defined(JSONC_NO_EXCEPTION) || (defined(JSONC_USE_EXPECTED) && !defined(JSONC_EXPECTED_NO_DETAIL_INFO))
        const auto start   = offset > 16 ? offset - 16 : 0;
        const auto excerpt = diagnostic_quote(text.substr(start, 32), Allocator(output_.get_allocator()));
        invalid_excerpt_.assign(excerpt.data(), excerpt.size());
#else
        (void)this;
        (void)text;
        (void)offset;
#endif
    }

    bool at_index(std::size_t index) {
#if !defined(JSONC_NO_EXCEPTION) || (defined(JSONC_USE_EXPECTED) && !defined(JSONC_EXPECTED_NO_DETAIL_INFO))
        string_type prefix{output_.get_allocator()};
        std::format_to(std::back_inserter(prefix), "[{}]", index);
        error_path_.insert(0, prefix);
#else
        (void)this;
        (void)index;
#endif
        return false;
    }

    bool at_key(std::string_view key) {
#if !defined(JSONC_NO_EXCEPTION) || (defined(JSONC_USE_EXPECTED) && !defined(JSONC_EXPECTED_NO_DETAIL_INFO))
        const auto  quoted = diagnostic_quote(key, Allocator(output_.get_allocator()));
        string_type prefix{output_.get_allocator()};
        std::format_to(std::back_inserter(prefix), "[{}]", std::string_view(quoted));
        error_path_.insert(0, prefix);
#else
        (void)this;
        (void)key;
#endif
        return false;
    }

    // Prefix represents indentation previously inserted after each newline by ancestor containers.
    void append(std::string_view text, std::size_t prefix) {
        if (prefix == 0) {
            output_.append(text);
            return;
        }
        while (!text.empty()) {
            const auto newline = text.find('\n');
            if (newline == std::string_view::npos) {
                output_.append(text);
                return;
            }
            output_.append(text.data(), newline + 1);
            output_.append(prefix, ' ');
            text.remove_prefix(newline + 1);
        }
    }

    void append_char(char c, std::size_t prefix) {
        output_.push_back(c);
        if (c == '\n') { output_.append(prefix, ' '); }
    }

    void append_hex(std::uint32_t codepoint) {
        constexpr char hex[] = "0123456789abcdef";
        output_.append("\\u");
        for (unsigned shift : {12u, 8u, 4u, 0u}) { output_.push_back(hex[(codepoint >> shift) & 0xFu]); }
    }

    void append_comment_line(std::string_view line, std::size_t prefix, bool block) {
        if (!block || !sanitize_block_comments_) {
            append(line, prefix);
            return;
        }
        const auto start = output_.size();
        // Removing one terminator can expose another, as in "**//".
        for (char c : line) {
            if (c == '/' && output_.size() > start && output_.back() == '*') {
                output_.pop_back();
            } else {
                output_.push_back(c);
            }
        }
    }

    template <typename Comments>
    bool append_comments(
        const Comments&  comments,
        std::string_view indent,
        bool             nolinefeed,
        bool             multi_line,
        std::size_t      prefix,
        bool             omit_final_newline = false,
        std::string_view location           = "comment"
    ) {
        std::vector<std::string_view, rebind_allocator_t<Allocator, std::string_view>> lines{
            rebind_allocator_t<Allocator, std::string_view>(Allocator(output_.get_allocator()))
        };
        for (const auto& comment : comments) {
            std::string_view remaining = comment;
            for (;;) {
                const auto pos = remaining.find_first_of("\r\n");
                lines.push_back(remaining.substr(0, pos));
                if (pos == std::string_view::npos) { break; }
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): find returned pos in bounds; pos + 1 is checked.
                const auto width = remaining[pos] == '\r' && pos + 1 < remaining.size() && remaining[pos + 1] == '\n' ? 2u : 1u;
                remaining.remove_prefix(pos + width);
            }
        }
        const auto first = std::find_if(lines.begin(), lines.end(), [](auto line) { return !line.empty(); });
        const auto last  = std::find_if(lines.rbegin(), lines.rend(), [](auto line) { return !line.empty(); }).base();
        if (first == lines.end()) { return true; }
        const bool block = nolinefeed || (last - first > 1 && multi_line);
        for (auto it = first; it != last; ++it) {
            const auto terminator   = block && !sanitize_block_comments_ ? it->find("*/") : std::string_view::npos;
            const auto end_marker   = it->find_first_of(std::string_view("\0\xff", 2));
            const auto utf8         = validate_utf8(*it);
            const auto invalid_utf8 = utf8.reason ? utf8.offset : std::string_view::npos;
            const auto offset       = (std::min)({terminator, end_marker, invalid_utf8});
            if (offset != std::string_view::npos) {
                invalid_comment_      = offset == end_marker ? comment_error::end_marker
                                      : offset == terminator ? comment_error::terminator
                                                             : comment_error::utf8;
                invalid_comment_line_ = static_cast<std::size_t>(it - first) + 1;
                invalid_comment_byte_ = offset;
                invalid_utf8_reason_  = utf8.reason;
                comment_location_     = location;
                set_excerpt(*it, offset);
                return false;
            }
        }
        if (last - first == 1) {
            append(nolinefeed ? "/* " : "// ", prefix);
            append_comment_line(*first, prefix, block);
            if (nolinefeed) {
                append(" */", prefix);
            } else if (!omit_final_newline) {
                append_char('\n', prefix);
            }
        } else if (nolinefeed || multi_line) {
            append("/*\n", prefix);
            for (auto it = first; it != last; ++it) {
                append(indent, prefix);
                append("* ", prefix);
                append_comment_line(*it, prefix, true);
                append_char('\n', prefix);
            }
            append(indent, prefix);
            append("*/", prefix);
            if (!nolinefeed && !omit_final_newline) { append_char('\n', prefix); }
        } else {
            for (auto it = first; it != last; ++it) {
                if (it != first) { append(indent, prefix); }
                append("// ", prefix);
                append(*it, prefix);
                if (it + 1 != last || !omit_final_newline) { append_char('\n', prefix); }
            }
        }
        return true;
    }

    template <typename String>
    bool write_string(const String& string, bool is_key = false) {
        const std::string_view text{string.data(), string.size()};
        const auto             utf8 = validate_utf8(text);
        if (utf8.reason) {
            invalid_byte_        = utf8.offset;
            invalid_key_         = is_key;
            invalid_utf8_reason_ = utf8.reason;
            set_excerpt(text, utf8.offset);
            return false;
        }
        output_.push_back('"');
        std::size_t pos = 0;
        while (pos < text.size()) {
            const auto start = pos;
            while (pos < text.size()) {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop checks pos against text.size().
                const auto c = static_cast<std::uint8_t>(text[pos]);
                if (c < 0x20 || c == '"' || c == '\\' || (ensure_ascii_ && c >= 0x80)) { break; }
                ++pos;
            }
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): start is within the string and pos bounds the slice.
            output_.append(text.data() + start, pos - start);
            if (pos == text.size()) { break; }

            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): pos == text.size() was handled above.
            const auto c = static_cast<std::uint8_t>(text[pos++]);
            switch (c) {
            case '"':
                output_.append("\\\"");
                break;
            case '\\':
                output_.append("\\\\");
                break;
            case '\b':
                output_.append("\\b");
                break;
            case '\f':
                output_.append("\\f");
                break;
            case '\n':
                output_.append("\\n");
                break;
            case '\r':
                output_.append("\\r");
                break;
            case '\t':
                output_.append("\\t");
                break;
            default:
                if (c < 0x20) {
                    append_hex(c);
                } else {
                    const std::size_t length    = c >= 0xF0 ? 4u : c >= 0xE0 ? 3u : 2u;
                    std::uint32_t     codepoint = c & (0xFFu >> (length + 1));
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): validate_utf8 verified the complete sequence.
                    for (std::size_t i = 1; i < length; ++i) { codepoint = (codepoint << 6u) | (static_cast<std::uint8_t>(text[pos++]) & 0x3Fu); }
                    if (codepoint <= 0xFFFF) {
                        append_hex(codepoint);
                    } else {
                        codepoint -= 0x10000;
                        append_hex(0xD800 + (codepoint >> 10u));
                        append_hex(0xDC00 + (codepoint & 0x3FFu));
                    }
                }
            }
        }
        output_.push_back('"');
        return true;
    }

    template <typename Json>
    bool write_value(const Json& value, std::size_t prefix) {
        return visit_valid_storage([&](const auto& stored) { return write_typed<Json>(stored, prefix); }, value.storage_);
    }

    template <typename Json>
    bool write_array(const typename Json::array_type& array, std::size_t prefix) {
        if (indent_ > 0 && indent_space_.empty()) { indent_space_.resize(static_cast<std::size_t>(indent_), ' '); }
        append_char('[', prefix);
        if (line_feed_ && !array.empty()) { append_char('\n', prefix); }
        auto        remaining = array.size();
        std::size_t index     = 0;
        for (const auto& element : array) {
            --remaining;
            if (line_feed_) { append(indent_space_, prefix); }
            if constexpr (requires(const Json& value) { value.has_before_comments(); }) {
                if (!ignore_comments_ && element.has_before_comments()) {
                    if (!append_comments(
                            element.before_comments(),
                            indent_space_,
                            !line_feed_,
                            multi_line_comments_format_,
                            prefix,
                            false,
                            "before element comment"
                        )) {
                        return at_index(index);
                    }
                    append(indent_space_, prefix);
                }
            }
            if (!write_value<Json>(element, prefix + indent_space_.size())) { return at_index(index); }
            if (remaining > 0) { append_char(',', prefix); }
            if constexpr (requires(const Json& value) { value.has_before_comments(); }) {
                if (!ignore_comments_ && element.has_after_comments()) {
                    if (line_feed_) { append_char(' ', prefix); }
                    if (!append_comments(
                            element.after_comments(),
                            indent_space_,
                            !line_feed_,
                            multi_line_comments_format_,
                            prefix,
                            line_feed_,
                            "after element comment"
                        )) {
                        return at_index(index);
                    }
                }
            }
            if (line_feed_) { append_char('\n', prefix); }
            ++index;
        }
        append_char(']', prefix);
        return true;
    }

    template <typename Json>
    bool write_object(const typename Json::object_type& object, std::size_t prefix) {
        if (indent_ > 0 && indent_space_.empty()) { indent_space_.resize(static_cast<std::size_t>(indent_), ' '); }
        append_char('{', prefix);
        if (line_feed_ && !object.empty()) { append_char('\n', prefix); }
        auto remaining = object.size();
        for (auto&& [key, value] : object) {
            --remaining;
            if (line_feed_) { append(indent_space_, prefix); }
            const typename Json::object_type::key_comments* comments = nullptr;
            if constexpr (requires(const Json& value) { value.has_before_comments(); }) {
                if (!ignore_comments_) {
                    const auto it = object.key_comments_.find(key);
                    if (it != object.key_comments_.end()) { comments = &it->second; }
                }
                if (comments && !comments->before_comments_.empty()) {
                    if (!append_comments(
                            comments->before_comments_,
                            indent_space_,
                            !line_feed_,
                            multi_line_comments_format_,
                            prefix,
                            false,
                            "before key comment"
                        )) {
                        return at_key(key);
                    }
                    if (line_feed_) { append(indent_space_, prefix); }
                }
            }
            if (!write_string(key, true)) { return at_key(key); }
            if constexpr (requires(const Json& value) { value.has_before_comments(); }) {
                if (comments && !comments->after_comments_.empty()) {
                    if (line_feed_) { append_char(' ', prefix); }
                    if (!append_comments(
                            comments->after_comments_,
                            indent_space_,
                            true,
                            multi_line_comments_format_,
                            prefix,
                            false,
                            "after key comment"
                        )) {
                        return at_key(key);
                    }
                    if (line_feed_ && comments->after_comments_.size() > 1) { append(indent_space_, prefix); }
                }
            }
            append_char(':', prefix);
            if (line_feed_) { append_char(' ', prefix); }
            const auto value_prefix = prefix + indent_space_.size();
            if constexpr (requires(const Json& value) { value.has_before_comments(); }) {
                if (!ignore_comments_ && value.has_before_comments()) {
                    if (!append_comments(
                            value.before_comments(),
                            indent_space_,
                            true,
                            multi_line_comments_format_,
                            value_prefix,
                            false,
                            "before value comment"
                        )) {
                        return at_key(key);
                    }
                    if (line_feed_) { append_char(' ', value_prefix); }
                }
            }
            if (!write_value<Json>(value, value_prefix)) { return at_key(key); }
            if (remaining > 0) { append_char(',', prefix); }
            if constexpr (requires(const Json& value) { value.has_before_comments(); }) {
                if (!ignore_comments_ && value.has_after_comments()) {
                    if (line_feed_) { append_char(' ', prefix); }
                    if (!append_comments(
                            value.after_comments(),
                            indent_space_,
                            !line_feed_,
                            multi_line_comments_format_,
                            prefix,
                            line_feed_,
                            "after value comment"
                        )) {
                        return at_key(key);
                    }
                }
            }
            if (line_feed_) { append_char('\n', prefix); }
        }
        append_char('}', prefix);
        return true;
    }

public:
    [[nodiscard]] serialization_error_code error_code() const noexcept {
        if (non_finite_float_) { return serialization_error_code::non_finite_number; }
        if (invalid_comment_ == comment_error::terminator) { return serialization_error_code::invalid_comment_marker; }
        if (invalid_comment_ == comment_error::end_marker) { return serialization_error_code::invalid_comment_character; }
        return serialization_error_code::invalid_utf8;
    }

    [[nodiscard]] string_type error_message() const {
        string_type result{output_.get_allocator()};
        if (invalid_comment_ != comment_error::none) {
            string_type reason{output_.get_allocator()};
            if (invalid_comment_ == comment_error::terminator) {
                reason = "'*/' terminates a block comment";
            } else if (invalid_comment_ == comment_error::end_marker) {
                reason = "NUL or 0xFF is not allowed";
            } else {
                std::format_to(std::back_inserter(reason), "invalid UTF-8: {}", invalid_utf8_reason_);
            }
            std::format_to(
                std::back_inserter(result),
                "invalid comment in {} at line {}, byte offset {}: {}; at ${}; near {}",
                comment_location_,
                invalid_comment_line_,
                invalid_comment_byte_,
                std::string_view(reason),
                std::string_view(error_path_),
                std::string_view(invalid_excerpt_)
            );
            return result;
        }
        if (non_finite_float_) {
            std::format_to(std::back_inserter(result), "non-finite floating-point value at ${}", std::string_view(error_path_));
            return result;
        }
        std::format_to(
            std::back_inserter(result),
            "invalid UTF-8 in {} at byte offset {}: {}; at ${}; near {}",
            invalid_key_ ? "object key" : "string value",
            invalid_byte_,
            invalid_utf8_reason_,
            std::string_view(error_path_),
            std::string_view(invalid_excerpt_)
        );
        return result;
    }

    serialization_writer(
        string_type&     output,
        bool             ensure_ascii,
        int              indent,
        bool             ignore_comments,
        bool             multi_line_comments_format,
        bool             sanitize_block_comments,
        const Allocator& alloc
    )
    : output_(output),
      indent_space_(rebind_allocator_t<Allocator, char>(alloc)),
      indent_(indent),
      line_feed_(indent >= 0),
      ensure_ascii_(ensure_ascii),
      ignore_comments_(ignore_comments),
      multi_line_comments_format_(multi_line_comments_format),
      sanitize_block_comments_(sanitize_block_comments),
      invalid_excerpt_(rebind_allocator_t<Allocator, char>(alloc)),
      error_path_(rebind_allocator_t<Allocator, char>(alloc)) {}

    template <typename Json, typename T>
    bool write_typed(const T& value, std::size_t prefix = 0) {
        if constexpr (std::same_as<T, std::monostate>) {
            output_.append("null");
            return true;
        } else if constexpr (std::same_as<T, typename Json::string_type>) {
            return write_string(value);
        } else if constexpr (std::same_as<T, typename Json::array_type>) {
            return write_array<Json>(value, prefix);
        } else if constexpr (std::same_as<T, typename Json::object_type>) {
            return write_object<Json>(value, prefix);
        } else if constexpr (std::is_integral_v<T> && !std::same_as<T, bool>) {
            char buffer[std::numeric_limits<T>::digits10 + 3];
            const auto [end, error] = std::to_chars(std::begin(buffer), std::end(buffer), value);
            if (error != std::errc{}) { std::abort(); }
            output_.append(buffer, end);
            return true;
        } else if constexpr (std::is_arithmetic_v<T>) {
            if constexpr (std::is_floating_point_v<T>) {
                if (!std::isfinite(value)) {
                    non_finite_float_ = true;
                    return false;
                }
            }
            std::format_to(std::back_inserter(output_), "{}", value);
            return true;
        } else {
            output_.append(value.text());
            return true;
        }
    }

    template <bool TryDump, typename Comments>
    static allocator_dump_result_t<TryDump, Allocator> format_comments(
        const Comments&  comments,
        std::string_view indent,
        bool             nolinefeed,
        bool             multi_line,
        bool             sanitize_block_comments,
        std::string_view location,
        const Allocator& alloc
    ) {
        string_type          result{rebind_allocator_t<Allocator, char>(alloc)};
        serialization_writer writer(result, false, -1, false, multi_line, sanitize_block_comments, alloc);
        if (!writer.append_comments(comments, indent, nolinefeed, multi_line, 0, false, location)) {
            if constexpr (TryDump) {
                return std::nullopt;
            } else {
                JSONC_DETAIL_SERIALIZATION_ERROR(writer.error_code(), writer.error_message(), alloc);
            }
        }
        return result;
    }
};

template <bool TryDump = false, typename Comments, typename Allocator>
inline allocator_dump_result_t<TryDump, Allocator> format_comments(
    const Comments&  comments,
    std::string_view indent,
    bool             nolinefeed,
    bool             multi_line,
    bool             sanitize_block_comments,
    std::string_view location,
    const Allocator& alloc
) {
    return serialization_writer<Allocator>::template format_comments<
        TryDump>(comments, indent, nolinefeed, multi_line, sanitize_block_comments, location, alloc);
}

template <bool B, bool A, bool TryDump = false, typename Allocator = std::allocator<std::byte>, typename T>
inline allocator_dump_result_t<TryDump, Allocator> dump_typed(
    const T&         value,
    bool             ensure_ascii,
    int              indent,
    bool             ignore_comments,
    bool             multi_line_comments_format,
    bool             sanitize_block_comments,
    const Allocator& alloc
) {
    using json_type = basic_jsonc<B, A, Allocator>;
    allocator_string_t<Allocator>   result{rebind_allocator_t<Allocator, char>(alloc)};
    serialization_writer<Allocator> writer(result, ensure_ascii, indent, ignore_comments, multi_line_comments_format, sanitize_block_comments, alloc);
    if (!writer.template write_typed<json_type>(value)) {
        if constexpr (TryDump) {
            return std::nullopt;
        } else {
            JSONC_DETAIL_SERIALIZATION_ERROR(writer.error_code(), writer.error_message(), alloc);
        }
    }
    return result;
}

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail
