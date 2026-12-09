// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "type.hpp"

namespace sculk::jsonc::inline abi_v2_0_0::detail {

template <bool TryDump>
using dump_result_t = std::conditional_t<TryDump, std::optional<std::string>, JSONC_RESULT(std::string)>;

[[nodiscard]] inline bool valid_utf8(std::string_view text) noexcept {
    std::size_t pos = 0;
    while (pos < text.size()) {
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
            return false;
        }
        if (count > text.size() - pos) { return false; }
        for (std::size_t i = 0; i < count; ++i) {
            const auto next = static_cast<std::uint8_t>(text[pos++]);
            if ((next & 0xC0u) != 0x80u) { return false; }
            codepoint = (codepoint << 6u) | (next & 0x3Fu);
        }
        if (codepoint < minimum || codepoint > 0x10FFFF || (codepoint >= 0xD800 && codepoint <= 0xDFFF)) { return false; }
    }
    return true;
}

/**
 * Format comment lines for insertion into serialized output.
 * @param comments Comment text without delimiters.
 * @param indent_space Prefix used on subsequent block or line-comment lines.
 * @param nolinefeed Use block form suitable for an inline position.
 * @param multi_line_comments_format Use a block for multiple standalone lines.
 * @return Formatted text, or an empty string when there are no comments.
 */
inline std::string
format_comments(const std::vector<std::string>& comments, std::string_view indent_space, bool nolinefeed, bool multi_line_comments_format) {
    std::string result{};
    if (!comments.empty()) {
        if (comments.size() == 1) {
            if (nolinefeed) {
                result.append("/* ");
                result.append(comments.front());
                result.append(" */");
            } else {
                result.append("// ");
                result.append(comments.front());
                result.push_back('\n');
            }
        } else {
            if (nolinefeed) {
                result.append("/*\n");
                for (const auto& comment : comments) {
                    result.append(indent_space);
                    result.append("* ");
                    result.append(comment);
                    result.push_back('\n');
                }
                result.append(indent_space);
                result.append("*/");
            } else {
                if (multi_line_comments_format) {
                    result.append("/*\n");
                    for (const auto& comment : comments) {
                        result.append(indent_space);
                        result.append("* ");
                        result.append(comment);
                        result.push_back('\n');
                    }
                    result.append(indent_space);
                    result.append("*/");
                    result.push_back('\n');
                } else {
                    bool is_first = true;
                    for (const auto& comment : comments) {
                        if (!is_first) { result.append(indent_space); }
                        result.append("// ");
                        result.append(comment);
                        result.push_back('\n');
                        is_first = false;
                    }
                }
            }
        }
    }
    return result;
}

/// Insert @p indent_space after every newline in @p str and return @p str by reference.
inline std::string& fix_indent(std::string& str, std::string_view indent_space) {
    if (!indent_space.empty()) {
        for (std::string::size_type pos(0); pos != std::string::npos; pos += indent_space.length()) {
            if ((pos = str.find('\n', pos)) != std::string::npos) {
                str.replace(pos + 1, 0, indent_space);
            } else {
                break;
            }
        }
    }
    return str;
}

/// Serialize null as "null"; the formatting arguments are unused.
template <bool B, bool A, bool TryDump = false>
inline dump_result_t<TryDump> dump_typed(const std::monostate&, bool, int, bool, bool) {
    return {"null"};
}

/**
 * Serialize @p str as a quoted, escaped string.
 * @param ensure_ascii Decode UTF-8 and emit non-ASCII code points as Unicode escapes.
 * @return The quoted representation.
 * @note Invalid UTF-8 is rejected when ASCII escaping is enabled.
 */
template <bool B, bool A, bool TryDump = false>
inline dump_result_t<TryDump> dump_typed(const std::string& str, bool ensure_ascii, int, bool, bool) {
    if (str.empty()) { return {"\"\""}; }

    if (ensure_ascii && !valid_utf8(str)) {
        if constexpr (TryDump) {
            return std::nullopt;
        } else {
            JSONC_DETAIL_SERIALIZATION_ERROR("invalid UTF-8 during serialization");
        }
    }

    std::string result{};
    result.reserve(static_cast<std::size_t>(static_cast<long double>(str.size()) * 1.2));

    if (ensure_ascii) {
        auto it = str.begin();
        while (it != str.end()) {
            const std::uint8_t c         = static_cast<std::uint8_t>(*it++);
            std::uint32_t      codepoint = c;
            std::size_t        char_len  = 1;

            if (c >= 0xC0) {
                char_len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : 2;

                codepoint = c & (0xFFu >> (char_len + 1));
                for (std::size_t i = 1; i < char_len; ++i) { codepoint = (codepoint << 6) | (static_cast<std::uint8_t>(*it++) & 0x3F); }
            }

            switch (codepoint) {
            case '"':
                result += "\\\"";
                break;
            case '\\':
                result += "\\\\";
                break;
            case '\b':
                result += "\\b";
                break;
            case '\f':
                result += "\\f";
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
                if (codepoint <= 0x1F) {
                    result += std::format("\\u{:04x}", codepoint);
                } else if (codepoint <= 0x7F) {
                    result += static_cast<char>(codepoint);
                } else {
                    if (codepoint <= 0xFFFF) {
                        result += std::format("\\u{:04x}", codepoint);
                    } else {
                        codepoint -= 0x10000;
                        result    += std::format("\\u{:04x}\\u{:04x}", 0xD800 + (codepoint >> 10), 0xDC00 + (codepoint & 0x3FF));
                    }
                }
            }
        }
    } else {
        for (char c : str) {
            switch (c) {
            case '"':
                result += "\\\"";
                break;
            case '\\':
                result += "\\\\";
                break;
            case '\b':
                result += "\\b";
                break;
            case '\f':
                result += "\\f";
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
                if (static_cast<std::uint8_t>(c) <= 0x1F) {
                    result.append(std::format("\\u{:04x}", c));
                } else {
                    result.push_back(c);
                }
            }
        }
    }

    return "\"" + result + "\"";
}

/**
 * Serialize array @p val with its element comments.
 * @param ensure_ascii Request ASCII escaping for strings.
 * @param indent Spaces per level; negative produces compact output.
 * @param ignore_comments Omit comments when true.
 * @param multi_line_comments_format Choose block formatting for multiple standalone comment lines.
 * @return The serialized array.
 */
template <bool B, bool A, bool TryDump = false>
inline dump_result_t<TryDump>
dump_typed(const typename basic_jsonc<B, A>::array_type& val, bool ensure_ascii, int indent, bool ignore_comments, bool multi_line_comments_format) {
    std::string result{"["};

    std::size_t i = val.size();
    std::string indent_space{};
    if (indent > 0) { indent_space.resize(static_cast<std::size_t>(indent), ' '); }

    bool line_feed = (indent >= 0);

    if (line_feed && val.size() > 0) { result += '\n'; }

    for (auto& element : val) {
        i--;
        if (line_feed) { result += indent_space; }

        if constexpr (A) {
            if (!ignore_comments && element.has_before_comments()) {
                result += format_comments(element.before_comments(), indent_space, !line_feed, multi_line_comments_format);
                result += indent_space;
            }
        }
        if constexpr (TryDump) {
            auto value = element.try_dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, false);
            if (!value) { return std::nullopt; }
            result += fix_indent(*value, indent_space);
        } else {
            auto value = element.dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, false);
#ifdef JSONC_USE_EXPECTED
            if (!value) { return std::unexpected(std::move(value.error())); }
            result += fix_indent(*value, indent_space);
#else
            result += fix_indent(value, indent_space);
#endif
        }

        if (i > 0) { result.push_back(','); }

        if constexpr (A) {
            if (!ignore_comments && element.has_after_comments()) {
                if (line_feed) { result.push_back(' '); }
                result += format_comments(element.after_comments(), indent_space, !line_feed, multi_line_comments_format);
                if (line_feed) { result.pop_back(); }
            }
        }

        if (line_feed) { result.push_back('\n'); }
    }
    result.push_back(']');

    return result;
}

/**
 * Serialize object @p val with key and value comments.
 * @param ensure_ascii Request ASCII escaping for strings.
 * @param indent Spaces per level; negative produces compact output.
 * @param ignore_comments Omit comments when true.
 * @param multi_line_comments_format Choose block formatting for multiple standalone comment lines.
 * @return The serialized object.
 */
template <bool B, bool A, bool TryDump = false>
inline dump_result_t<TryDump>
dump_typed(const typename basic_jsonc<B, A>::object_type& val, bool ensure_ascii, int indent, bool ignore_comments, bool multi_line_comments_format) {
    std::string result{"{"};

    std::size_t i = val.size();
    std::string indent_space{};
    if (indent > 0) { indent_space.resize(static_cast<std::size_t>(indent), ' '); }

    bool line_feed = (indent >= 0);

    if (line_feed && val.size() > 0) { result += '\n'; }

    for (auto& [k, v] : val) {
        auto& value_json = v;
        i--;
        if (line_feed) { result += indent_space; }

        if constexpr (A) {
            if (!ignore_comments && val.has_key_before_comments(k)) {
#ifdef JSONC_USE_EXPECTED
                result += format_comments(val.key_before_comments(k)->get(), indent_space, !line_feed, multi_line_comments_format);
#else
                result += format_comments(val.key_before_comments(k), indent_space, !line_feed, multi_line_comments_format);
#endif
                if (line_feed) { result += indent_space; }
            }
        }

        auto key = dump_typed<B, A, TryDump>(k, ensure_ascii, indent, ignore_comments, multi_line_comments_format);
        if constexpr (TryDump) {
            if (!key) { return std::nullopt; }
            result += *key;
        } else {
#ifdef JSONC_USE_EXPECTED
            if (!key) { return std::unexpected(std::move(key.error())); }
            result += *key;
#else
            result += key;
#endif
        }

        if constexpr (A) {
            if (!ignore_comments && val.has_key_after_comments(k)) {
#ifdef JSONC_USE_EXPECTED
                const auto& after_comments = val.key_after_comments(k)->get();
#else
                const auto& after_comments = val.key_after_comments(k);
#endif
                if (line_feed) { result.push_back(' '); }
                result += format_comments(after_comments, indent_space, true, multi_line_comments_format);
                if (line_feed && after_comments.size() > 1) { result += indent_space; }
            }
        }
        result.push_back(':');

        if (indent >= 0) { result += ' '; }

        std::string value{};
        if constexpr (A) {
            if (!ignore_comments && value_json.has_before_comments()) {
                value += format_comments(value_json.before_comments(), indent_space, true, multi_line_comments_format);
                if (line_feed) { value.push_back(' '); }
            }
        }
        if constexpr (TryDump) {
            auto serialized_value = value_json.try_dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, false);
            if (!serialized_value) { return std::nullopt; }
            value += *serialized_value;
        } else {
            auto serialized_value = value_json.dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, false);
#ifdef JSONC_USE_EXPECTED
            if (!serialized_value) { return std::unexpected(std::move(serialized_value.error())); }
            value += *serialized_value;
#else
            value += serialized_value;
#endif
        }
        result += fix_indent(value, indent_space);

        if (i > 0) { result.push_back(','); }

        if constexpr (A) {
            if (!ignore_comments && value_json.has_after_comments()) {
                if (line_feed) { result.push_back(' '); }
                result += format_comments(value_json.after_comments(), indent_space, !line_feed, multi_line_comments_format);
                if (line_feed) { result.pop_back(); }
            }
        }

        if (line_feed) { result.push_back('\n'); }
    }

    result.push_back('}');

    return result;
}

/// Serialize arithmetic @p val using std::format; other formatting arguments are unused.
template <bool B, bool A, bool TryDump = false, typename T>
    requires std::is_arithmetic_v<T>
inline dump_result_t<TryDump> dump_typed(T val, bool, int, bool, bool) {
    return std::format("{}", val);
}

/// Return the stored text of big integer @p val unchanged; other formatting arguments are unused.
template <bool B, bool A, bool TryDump = false>
inline dump_result_t<TryDump> dump_typed(const basic_big_integer& val, bool, int, bool, bool) {
    return std::string(val.text());
}

/// Return the stored text of high-precision float @p val unchanged; other formatting arguments are unused.
template <bool B, bool A, bool TryDump = false>
inline dump_result_t<TryDump> dump_typed(const basic_high_precision_float& val, bool, int, bool, bool) {
    return std::string(val.text());
}

} // namespace sculk::jsonc::inline abi_v2_0_0::detail
