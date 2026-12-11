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
#include <limits>

namespace sculk::jsonc::inline abi_v2_0_0::detail {

template <bool TryDump>
using dump_result_t = std::conditional_t<TryDump, std::optional<std::string>, JSONC_RESULT(std::string)>;

[[nodiscard]] inline std::size_t invalid_utf8_offset(std::string_view text) noexcept {
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto start = pos;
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
            return start;
        }
        if (count > text.size() - pos) { return start; }
        for (std::size_t i = 0; i < count; ++i) {
            const auto next = static_cast<std::uint8_t>(text[pos++]);
            if ((next & 0xC0u) != 0x80u) { return pos - 1; }
            codepoint = (codepoint << 6u) | (next & 0x3Fu);
        }
        if (codepoint < minimum || codepoint > 0x10FFFF || (codepoint >= 0xD800 && codepoint <= 0xDFFF)) { return start; }
    }
    return text.size();
}

[[nodiscard]] inline bool valid_utf8(std::string_view text) noexcept { return invalid_utf8_offset(text) == text.size(); }

class serialization_writer {
    std::string& output_;
    std::string  indent_space_;
    int          indent_;
    bool         line_feed_;
    bool         ensure_ascii_;
    bool         ignore_comments_;
    bool         multi_line_comments_format_;
    std::size_t  invalid_byte_ = 0;
    bool         invalid_key_  = false;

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

    void append_comments(
        const std::vector<std::string>& comments,
        std::string_view                indent,
        bool                            nolinefeed,
        bool                            multi_line,
        std::size_t                     prefix,
        bool                            omit_final_newline = false
    ) {
        const auto first = std::find_if(comments.begin(), comments.end(), [](const auto& comment) { return !comment.empty(); });
        const auto last  = std::find_if(comments.rbegin(), comments.rend(), [](const auto& comment) { return !comment.empty(); }).base();
        if (first == comments.end()) { return; }
        if (last - first == 1) {
            append(nolinefeed ? "/* " : "// ", prefix);
            append(*first, prefix);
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
                append(*it, prefix);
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
    }

    bool write_string(const std::string& text, bool is_key = false) {
        if (ensure_ascii_) {
            const auto offset = invalid_utf8_offset(text);
            if (offset != text.size()) {
                invalid_byte_ = offset;
                invalid_key_  = is_key;
                return false;
            }
        }
        output_.push_back('"');
        std::size_t pos = 0;
        while (pos < text.size()) {
            const auto start = pos;
            while (pos < text.size()) {
                const auto c = static_cast<std::uint8_t>(text[pos]);
                if (c < 0x20 || c == '"' || c == '\\' || (ensure_ascii_ && c >= 0x80)) { break; }
                ++pos;
            }
            output_.append(text.data() + start, pos - start);
            if (pos == text.size()) { break; }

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

    template <bool B, bool A, bool N>
    bool write_value(const basic_jsonc<B, A, N>& value, std::size_t prefix) {
        return std::visit([&](const auto& stored) { return write_typed<B, A, N>(stored, prefix); }, value.storage_);
    }

    template <bool B, bool A, bool N>
    bool write_array(const typename basic_jsonc<B, A, N>::array_type& array, std::size_t prefix) {
        if (indent_ > 0 && indent_space_.empty()) { indent_space_.resize(static_cast<std::size_t>(indent_), ' '); }
        append_char('[', prefix);
        if (line_feed_ && !array.empty()) { append_char('\n', prefix); }
        auto remaining = array.size();
        for (const auto& element : array) {
            --remaining;
            if (line_feed_) { append(indent_space_, prefix); }
            if constexpr (A) {
                if (!ignore_comments_ && element.has_before_comments()) {
                    append_comments(element.before_comments(), indent_space_, !line_feed_, multi_line_comments_format_, prefix);
                    append(indent_space_, prefix);
                }
            }
            if (!write_value(element, prefix + indent_space_.size())) { return false; }
            if (remaining > 0) { append_char(',', prefix); }
            if constexpr (A) {
                if (!ignore_comments_ && element.has_after_comments()) {
                    if (line_feed_) { append_char(' ', prefix); }
                    append_comments(element.after_comments(), indent_space_, !line_feed_, multi_line_comments_format_, prefix, line_feed_);
                }
            }
            if (line_feed_) { append_char('\n', prefix); }
        }
        append_char(']', prefix);
        return true;
    }

    template <bool B, bool A, bool N>
    bool write_object(const typename basic_jsonc<B, A, N>::object_type& object, std::size_t prefix) {
        if (indent_ > 0 && indent_space_.empty()) { indent_space_.resize(static_cast<std::size_t>(indent_), ' '); }
        append_char('{', prefix);
        if (line_feed_ && !object.empty()) { append_char('\n', prefix); }
        auto remaining = object.size();
        for (auto&& [key, value] : object) {
            --remaining;
            if (line_feed_) { append(indent_space_, prefix); }
            const typename basic_jsonc<B, A, N>::object_type::key_comments* comments = nullptr;
            if constexpr (A) {
                if (!ignore_comments_) {
                    const auto it = object.key_comments_.find(key);
                    if (it != object.key_comments_.end()) { comments = &it->second; }
                }
                if (comments && !comments->before_comments_.empty()) {
                    append_comments(comments->before_comments_, indent_space_, !line_feed_, multi_line_comments_format_, prefix);
                    if (line_feed_) { append(indent_space_, prefix); }
                }
            }
            if (!write_string(key, true)) { return false; }
            if constexpr (A) {
                if (comments && !comments->after_comments_.empty()) {
                    if (line_feed_) { append_char(' ', prefix); }
                    append_comments(comments->after_comments_, indent_space_, true, multi_line_comments_format_, prefix);
                    if (line_feed_ && comments->after_comments_.size() > 1) { append(indent_space_, prefix); }
                }
            }
            append_char(':', prefix);
            if (line_feed_) { append_char(' ', prefix); }
            const auto value_prefix = prefix + indent_space_.size();
            if constexpr (A) {
                if (!ignore_comments_ && value.has_before_comments()) {
                    append_comments(value.before_comments(), indent_space_, true, multi_line_comments_format_, value_prefix);
                    if (line_feed_) { append_char(' ', value_prefix); }
                }
            }
            if (!write_value(value, value_prefix)) { return false; }
            if (remaining > 0) { append_char(',', prefix); }
            if constexpr (A) {
                if (!ignore_comments_ && value.has_after_comments()) {
                    if (line_feed_) { append_char(' ', prefix); }
                    append_comments(value.after_comments(), indent_space_, !line_feed_, multi_line_comments_format_, prefix, line_feed_);
                }
            }
            if (line_feed_) { append_char('\n', prefix); }
        }
        append_char('}', prefix);
        return true;
    }

public:
    [[nodiscard]] std::string error_message() const {
        return std::format(
            "invalid UTF-8 in {} at byte offset {} (ensure_ascii is enabled)",
            invalid_key_ ? "object key" : "string value",
            invalid_byte_
        );
    }

    serialization_writer(std::string& output, bool ensure_ascii, int indent, bool ignore_comments, bool multi_line_comments_format)
    : output_(output),
      indent_(indent),
      line_feed_(indent >= 0),
      ensure_ascii_(ensure_ascii),
      ignore_comments_(ignore_comments),
      multi_line_comments_format_(multi_line_comments_format) {}

    template <bool B, bool A, bool N, typename T>
    bool write_typed(const T& value, std::size_t prefix = 0) {
        if constexpr (std::same_as<T, std::monostate>) {
            output_.append("null");
            return true;
        } else if constexpr (std::same_as<T, std::string>) {
            return write_string(value);
        } else if constexpr (std::same_as<T, typename basic_jsonc<B, A, N>::array_type>) {
            return write_array<B, A, N>(value, prefix);
        } else if constexpr (std::same_as<T, typename basic_jsonc<B, A, N>::object_type>) {
            return write_object<B, A, N>(value, prefix);
        } else if constexpr (std::is_integral_v<T> && !std::same_as<T, bool>) {
            char buffer[std::numeric_limits<T>::digits10 + 3];
            const auto [end, error] = std::to_chars(std::begin(buffer), std::end(buffer), value);
            if (error != std::errc{}) { std::abort(); }
            output_.append(buffer, end);
            return true;
        } else if constexpr (std::is_arithmetic_v<T>) {
            output_.append(std::format("{}", value));
            return true;
        } else {
            output_.append(value.text());
            return true;
        }
    }

    static std::string format_comments(const std::vector<std::string>& comments, std::string_view indent, bool nolinefeed, bool multi_line) {
        std::string          result;
        serialization_writer writer(result, false, -1, false, multi_line);
        writer.append_comments(comments, indent, nolinefeed, multi_line, 0);
        return result;
    }
};

inline std::string format_comments(const std::vector<std::string>& comments, std::string_view indent, bool nolinefeed, bool multi_line) {
    return serialization_writer::format_comments(comments, indent, nolinefeed, multi_line);
}

template <bool B, bool A, bool N, bool TryDump = false, typename T>
inline dump_result_t<TryDump> dump_typed(const T& value, bool ensure_ascii, int indent, bool ignore_comments, bool multi_line_comments_format) {
    std::string          result;
    serialization_writer writer(result, ensure_ascii, indent, ignore_comments, multi_line_comments_format);
    if (!writer.template write_typed<B, A, N>(value)) {
        if constexpr (TryDump) {
            return std::nullopt;
        } else {
            JSONC_DETAIL_SERIALIZATION_ERROR(writer.error_message());
        }
    }
    return result;
}

} // namespace sculk::jsonc::inline abi_v2_0_0::detail
