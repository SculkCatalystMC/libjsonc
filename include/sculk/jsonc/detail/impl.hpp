// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "deserializer.hpp"
#include "exception.hpp"
#include "serializer.hpp"
#include "type.hpp"
#include <algorithm>
#include <climits>
#include <iterator>
#include <limits>
#include <ranges>

namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail {

template <typename T, typename Json>
std::string diagnostic_type_name() {
    if constexpr (std::same_as<T, std::monostate>) {
        return "null";
    } else if constexpr (std::same_as<T, bool>) {
        return "boolean";
    } else if constexpr (std::is_integral_v<T>) {
        return std::format("{} {}-bit integer", std::is_signed_v<T> ? "signed" : "unsigned", sizeof(T) * CHAR_BIT);
    } else if constexpr (std::is_floating_point_v<T>) {
        return std::format("{}-bit floating point", sizeof(T) * CHAR_BIT);
    } else if constexpr (std::same_as<T, basic_big_integer>) {
        return "big integer";
    } else if constexpr (std::same_as<T, basic_high_precision_float>) {
        return "high-precision float";
    } else if constexpr (std::is_convertible_v<T, std::string>) {
        return "string";
    } else if constexpr (std::same_as<T, typename Json::object_type> || is_object_like<T>) {
        return "object";
    } else {
        return "array";
    }
}

template <typename T, typename Json>
std::string diagnostic_conversion_error(std::string_view operation, std::string_view actual) {
    return std::format("{}: expected {}; actual type is {}", operation, diagnostic_type_name<T, Json>(), actual);
}

inline std::vector<std::string> split_comments(std::string_view comment) {
    std::vector<std::string> result{};
    for (;;) {
        const auto pos = comment.find('\n');
        result.emplace_back(comment.substr(0, pos));
        if (pos == std::string_view::npos) { break; }
        comment.remove_prefix(pos + 1);
    }
    return result;
}

inline void append_comment_lines(std::vector<std::string>& comments, std::string_view text) {
    auto lines = split_comments(text);
    if (comments.empty()) {
        const auto first = std::find_if(lines.begin(), lines.end(), [](const auto& line) { return !line.empty(); });
        lines.erase(lines.begin(), first);
    }
    comments.insert(comments.end(), lines.begin(), lines.end());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::basic_object(
    std::initializer_list<std::pair<std::string, basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>>> val
) {
    for (const auto& [k, v] : val) { storage_.try_emplace(k, v); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::operator[](std::string_view index) {
    return storage_.try_emplace(index).first->second;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::operator[](std::string_view index) const {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    JSONC_DETAIL_KEY_ERROR(std::format("object key {} was not found", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::at(std::string_view index) {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    JSONC_DETAIL_KEY_ERROR(std::format("object key {} was not found", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::at(std::string_view index) const {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    JSONC_DETAIL_KEY_ERROR(std::format("object key {} was not found", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::at(
    std::string_view                                                     index,
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& default_value
) {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return res->second; }
    return storage_.try_emplace(index, default_value).first->second;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::contains(std::string_view index) const noexcept {
    return storage_.contains(index);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::contains(std::string_view index, value_type type) const noexcept {
    auto result = storage_.find(index);
    if (result != storage_.end()) { return result->second.type() == type; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::size() const noexcept {
    return storage_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::empty() const noexcept {
    return storage_.empty();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::erase(std::string_view index) {
    if constexpr (JsoncAllowComments) {
        auto comment_it = key_comments_.find(index);
        if (comment_it != key_comments_.end()) { key_comments_.erase(comment_it); }
    }
    struct erase_guard {
        basic_object& self;
        bool          active = true;
        ~erase_guard() {
            if (active) { self.clear(); }
        }
    } guard{*this};
    if constexpr (JsoncIsOrdered) {
        const bool erased = storage_.erase(index);
        guard.active      = false;
        return erased;
    } else {
        auto it = storage_.find(index);
        if (it == storage_.end()) {
            guard.active = false;
            return false;
        }
        storage_.erase(it);
        guard.active = false;
        return true;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::clear() noexcept {
    storage_.clear();
    if constexpr (JsoncAllowComments) { key_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_SERIALIZATION_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::optional<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::try_dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap, true>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}
#endif

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::validate_ascii() const noexcept {
    return std::all_of(begin(), end(), [](const auto& entry) { return valid_utf8(entry.first) && entry.second.validate_ascii(); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline const std::string& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_index(std::size_t index) const noexcept {
    return storage_.key_index(index);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::has_key_before_comments(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return !res->second.before_comments_.empty(); }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::has_key_after_comments(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return !res->second.after_comments_.empty(); }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::vector<std::string>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return res->second.before_comments_;
    } else {
        return key_comments_.try_emplace(std::string(index)).first->second.before_comments_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("no before-comment record exists for object key {}", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::vector<std::string>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return res->second.after_comments_;
    } else {
        return key_comments_.try_emplace(std::string(index)).first->second.after_comments_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("no after-comment record exists for object key {}", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::get_key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("no before-comment record exists for object key {}", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::get_key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("no after-comment record exists for object key {}", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::get_key_before_comment(
    std::string_view index,
    std::size_t      comment_index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
        if (comment_index < res->second.before_comments_.size()) { return res->second.before_comments_[comment_index]; }
        JSONC_DETAIL_OUT_OF_RANGE(
            std::format(
                "before-comment index {} is out of range for object key {} (count: {})",
                comment_index,
                diagnostic_quote(index),
                res->second.before_comments_.size()
            )
        );
    }
    JSONC_DETAIL_KEY_ERROR(std::format("no before-comment record exists for object key {}", diagnostic_quote(index)));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::get_key_after_comment(
    std::string_view index,
    std::size_t      comment_index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.after_comments_.size()) { return res->second.after_comments_[comment_index]; }
        JSONC_DETAIL_OUT_OF_RANGE(
            std::format(
                "after-comment index {} is out of range for object key {} (count: {})",
                comment_index,
                diagnostic_quote(index),
                res->second.after_comments_.size()
            )
        );
    }
    JSONC_DETAIL_KEY_ERROR(std::format("no after-comment record exists for object key {}", diagnostic_quote(index)));
}


template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::set_key_before_comments(
    std::string_view                index,
    const std::vector<std::string>& comments
)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            res->second.before_comments_ = comments;
            trim_comment_edges(res->second.before_comments_);
        } else {
            auto& target = key_comments_.try_emplace(std::string(index)).first->second.before_comments_;
            target       = comments;
            trim_comment_edges(target);
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::set_key_after_comments(
    std::string_view                index,
    const std::vector<std::string>& comments
)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            res->second.after_comments_ = comments;
            trim_comment_edges(res->second.after_comments_);
        } else {
            auto& target = key_comments_.try_emplace(std::string(index)).first->second.after_comments_;
            target       = comments;
            trim_comment_edges(target);
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::add_key_before_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            append_comment_lines(res->second.before_comments_, comment);
        } else {
            auto& comments = key_comments_.try_emplace(std::string(index)).first->second.before_comments_;
            append_comment_lines(comments, comment);
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::add_key_after_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            append_comment_lines(res->second.after_comments_, comment);
        } else {
            auto& comments = key_comments_.try_emplace(std::string(index)).first->second.after_comments_;
            append_comment_lines(comments, comment);
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::clear_key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { res->second.before_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::clear_key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { res->second.after_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::remove_key_before_comment(
    std::string_view index,
    std::size_t      comment_index
)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.before_comments_.size()) {
            res->second.after_comments_.erase(
                res->second.before_comments_.begin() + static_cast<decltype(res->second.before_comments_)::difference_type>(comment_index)
            );
            return true;
        }
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::remove_key_after_comment(
    std::string_view index,
    std::size_t      comment_index
)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.after_comments_.size()) {
            res->second.after_comments_.erase(
                res->second.after_comments_.begin() + static_cast<decltype(res->second.after_comments_)::difference_type>(comment_index)
            );
            return true;
        }
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::size_t
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_before_comments_size(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_.size(); }
    return 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::size_t
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::key_after_comments_size(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_.size(); }
    return 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::cbegin() const noexcept {
    return storage_.cbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::cend() const noexcept {
    return storage_.cend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::entry_begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::entry_end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::entry_begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::entry_end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::rbegin() noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::rend() noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::rbegin() const noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::rend() const noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::crbegin() const noexcept {
    return storage_.crbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::crend() const noexcept {
    return storage_.crend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::deep_merge(const basic_object& other, bool merge_list) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the source may alias the destination.
    const basic_object source(other);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    for (const auto& [key, val] : source) { operator[](key).deep_merge_impl(val, merge_list); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::deep_merge(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& other,
    bool                                                                 merge_list
) {
    if (auto* rhs = std::get_if<basic_object>(&other.storage_)) {
        deep_merge(*rhs, merge_list);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", other.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::merge_patch(const basic_object& patch) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the patch may alias the destination.
    const basic_object source(patch);
    for (const auto& [key, value] : source) {
        if (value.is_null()) {
            erase(key);
        } else {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
            operator[](key).merge_patch_impl(value);
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::merge_patch(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& patch
) {
    if (auto* rhs = std::get_if<basic_object>(&patch.storage_)) {
        merge_patch(*rhs);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", patch.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::merge_comments(const basic_object& other)
    requires(JsoncAllowComments)
{
    for (const auto& [key, val] : other) {
        if (contains(key)) {
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): contains confirms the object key.
            operator[](key).set_before_comments(val.get_before_comments());
            operator[](key).set_after_comments(val.get_after_comments());
            operator[](key).merge_comments(val);
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        }
#ifdef JSONC_USE_EXPECTED
        if (other.has_key_before_comments(key)) { set_key_before_comments(key, *other.get_key_before_comments(key)); }
        if (other.has_key_after_comments(key)) { set_key_after_comments(key, *other.get_key_after_comments(key)); }
#else
        if (other.has_key_before_comments(key)) { set_key_before_comments(key, other.get_key_before_comments(key)); }
        if (other.has_key_after_comments(key)) { set_key_after_comments(key, other.get_key_after_comments(key)); }
#endif
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::move_comments_to_before()
    requires(JsoncAllowComments)
{
    for (const auto& [key, val] : *this) {
        if (has_key_after_comments(key)) {
            auto& source = key_after_comments(key);
            key_before_comments(key).insert(key_before_comments(key).end(), source.begin(), source.end());
            clear_key_after_comments(key);
        }
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): each key comes from this object.
        auto& before = operator[](key).before_comments();
        key_before_comments(key).insert(key_before_comments(key).end(), before.begin(), before.end());
        operator[](key).clear_before_comments();
        auto& after = operator[](key).after_comments();
        key_before_comments(key).insert(key_before_comments(key).end(), after.begin(), after.end());
        operator[](key).clear_after_comments();
        operator[](key).move_comments_to_before();
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::operator==(const basic_object& other) const {
    if constexpr (JsoncIsOrdered) {
        if (storage_.size() != other.storage_.size()) { return false; }
        return std::ranges::all_of(storage_, [&other](const auto& entry) {
            const auto it = other.storage_.find(entry.first);
            return it != other.storage_.end() && entry.second == it->second;
        });
    } else {
        return storage_ == other.storage_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_object::operator==(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& other
) const {
    if (auto* rhs = std::get_if<basic_object>(&other.storage_)) { return *this == *rhs; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::basic_array(
    std::initializer_list<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>> val
)
: storage_(val) {}


template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::operator[](std::size_t index) noexcept {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): unchecked indexing is this operator's documented precondition.
    return storage_[index];
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::operator[](std::size_t index) const noexcept {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): unchecked indexing is this operator's documented precondition.
    return JSONC_DETAIL_MAKE_RESULT(storage_[index]);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::at(std::size_t index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
    if (index < storage_.size()) { return JSONC_DETAIL_MAKE_RESULT(storage_[index]); }
    JSONC_DETAIL_OUT_OF_RANGE(std::format("array index {} is out of range (size: {})", index, storage_.size()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::at(std::size_t index) const {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
    if (index < storage_.size()) { return JSONC_DETAIL_MAKE_RESULT(storage_[index]); }
    JSONC_DETAIL_OUT_OF_RANGE(std::format("array index {} is out of range (size: {})", index, storage_.size()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::size() const noexcept {
    return storage_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::empty() const noexcept {
    return storage_.empty();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::clear() noexcept {
    storage_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::erase(std::size_t where) {
    if (where < storage_.size()) {
        storage_.erase(storage_.begin() + static_cast<decltype(storage_)::difference_type>(where));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::erase(std::size_t first, std::size_t last) {
    if (first < last && last < storage_.size()) {
        storage_.erase(
            storage_.begin() + static_cast<decltype(storage_)::difference_type>(first),
            storage_.begin() + static_cast<decltype(storage_)::difference_type>(last)
        );
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::erase(const_iterator where) {
    return storage_.erase(where);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::erase(const_iterator first, const_iterator last) {
    return storage_.erase(first, last);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::push_back(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& val
) {
    storage_.push_back(val);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::push_back(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&& val
) {
    storage_.push_back(std::move(val));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename... Args>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::emplace_back(Args&&... args) {
    return storage_.emplace_back(std::forward<Args>(args)...);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::front() const noexcept {
    return storage_.front();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::front() noexcept {
    return storage_.front();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::back() const noexcept {
    return storage_.back();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::back() noexcept {
    return storage_.back();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_SERIALIZATION_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::optional<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::try_dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap, true>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}
#endif

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::validate_ascii() const noexcept {
    return std::all_of(begin(), end(), [](const auto& value) { return value.validate_ascii(); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::cbegin() const noexcept {
    return storage_.cbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::cend() const noexcept {
    return storage_.cend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::rbegin() noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::rend() noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::rbegin() const noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::rend() const noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::crbegin() const noexcept {
    return storage_.crbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::crend() const noexcept {
    return storage_.crend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::deep_merge(const basic_array& other) {
    if (other.empty()) { return; }
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): appending can invalidate an aliased source.
    const basic_array source(other);
    for (const auto& val : source.storage_) {
        bool exist = false;
        for (const auto& tag : storage_) {
            if (tag == val) {
                exist = true;
                break;
            }
        }
        if (!exist) { storage_.push_back(val); }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::deep_merge(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& other
) {
    if (auto* rhs = std::get_if<basic_array>(&other.storage_)) {
        deep_merge(*rhs);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", other.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::merge_comments(const basic_array& other)
    requires(JsoncAllowComments)
{
    if (other.empty()) { return; }
    for (const auto& val : other.storage_) {
        for (auto& tag : storage_) {
            if (tag == val) {
                tag.set_before_comments(val.get_before_comments());
                tag.set_after_comments(val.get_after_comments());
                break;
            }
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::move_comments_to_before()
    requires(JsoncAllowComments)
{
    for (auto& val : *this) {
        val.before_comments_.insert(val.before_comments_.end(), val.after_comments_.begin(), val.after_comments_.end());
        val.after_comments_.clear();
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::operator==(const basic_array& other) const {
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_array::operator==(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& other
) const {
    if (auto* rhs = std::get_if<basic_array>(&other.storage_)) { return storage_ == rhs->storage_; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <bool IsOrdered, bool AllowComments, bool NodeMap>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_jsonc(
    const basic_jsonc<IsOrdered, AllowComments, NodeMap>& other
) {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments && JsoncNodeMap == NodeMap) {
        storage_ = other.storage_;
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = other.before_comments_;
            after_comments_  = other.after_comments_;
        }
    } else {
        visit_valid_storage(
            [&](const auto& val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::object_type>) {
                    auto value = object_type();
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
                    for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(v); }
                    if constexpr (JsoncAllowComments && AllowComments) { transfer_key_comments(value, val); }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::array_type>) {
                    auto value = array_type();
                    for (const auto& ele : val.storage_) { value.push_back(basic_jsonc(ele)); }
                    storage_ = std::move(value);
                } else {
                    storage_ = val;
                }
            },
            other.storage_
        );
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = other.before_comments_;
            after_comments_  = other.after_comments_;
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <bool IsOrdered, bool AllowComments, bool NodeMap>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::basic_jsonc(basic_jsonc<IsOrdered, AllowComments, NodeMap>&& other) {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments && JsoncNodeMap == NodeMap) {
        storage_ = std::move(other.storage_);
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = std::move(other.before_comments_);
            after_comments_  = std::move(other.after_comments_);
        }
    } else {
        visit_valid_storage(
            [&](auto& val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::object_type>) {
                    auto value = object_type();
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
                    for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(v)); }
                    if constexpr (JsoncAllowComments && AllowComments) { transfer_key_comments(value, std::move(val)); }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::array_type>) {
                    auto value = array_type();
                    for (auto&& ele : val.storage_) { value.push_back(basic_jsonc(std::move(ele))); }
                    storage_ = std::move(value);
                } else {
                    storage_ = std::move(val);
                }
            },
            other.storage_
        );
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = std::move(other.before_comments_);
            after_comments_  = std::move(other.after_comments_);
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <bool IsOrdered, bool AllowComments, bool NodeMap>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator=(const basic_jsonc<IsOrdered, AllowComments, NodeMap>& other) {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments && JsoncNodeMap == NodeMap) {
        storage_ = other.storage_;
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = other.before_comments_;
            after_comments_  = other.after_comments_;
        }
    } else {
        visit_valid_storage(
            [&](const auto& val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::object_type>) {
                    auto value = object_type();
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
                    for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(v); }
                    if constexpr (JsoncAllowComments && AllowComments) { transfer_key_comments(value, val); }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::array_type>) {
                    auto value = array_type();
                    for (const auto& ele : val.storage_) { value.push_back(basic_jsonc(ele)); }
                    storage_ = std::move(value);
                } else {
                    storage_ = val;
                }
            },
            other.storage_
        );
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = other.before_comments_;
            after_comments_  = other.after_comments_;
        }
    }
    return *this;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <bool IsOrdered, bool AllowComments, bool NodeMap>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator=(basic_jsonc<IsOrdered, AllowComments, NodeMap>&& other) {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments && JsoncNodeMap == NodeMap) {
        storage_ = std::move(other.storage_);
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = std::move(other.before_comments_);
            after_comments_  = std::move(other.after_comments_);
        }
    } else {
        visit_valid_storage(
            [&](auto& val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::object_type>) {
                    auto value = object_type();
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
                    for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(v)); }
                    if constexpr (JsoncAllowComments && AllowComments) { transfer_key_comments(value, std::move(val)); }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments, NodeMap>::array_type>) {
                    auto value = array_type();
                    for (auto&& ele : val.storage_) { value.push_back(basic_jsonc(std::move(ele))); }
                    storage_ = std::move(value);
                } else {
                    storage_ = std::move(val);
                }
            },
            other.storage_
        );
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = std::move(other.before_comments_);
            after_comments_  = std::move(other.after_comments_);
        }
    }
    return *this;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr value_type basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::type() const noexcept {
    return static_cast<value_type>(storage_.index());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr std::string_view basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::type_name() const noexcept {
    switch (type()) {
    case value_type::null:
        return "null";
    case value_type::boolean:
        return "boolean";
    case value_type::number_integer_signed:
        return "signed integer";
    case value_type::number_integer_unsigned:
        return "unsigned integer";
    case value_type::string:
        return "string";
    case value_type::number_floating_point:
        return "floating point";
    case value_type::object:
        return "object";
    case value_type::array:
        return "array";
    case value_type::number_big_integer:
        return "big integer";
    case value_type::number_high_precision_float:
        return "high-precision float";
    }
    std::unreachable();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::hold(value_type value_type) const noexcept {
    return type() == value_type;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_null() const noexcept {
    return hold(value_type::null);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_boolean() const noexcept {
    return hold(value_type::boolean);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_signed() const noexcept {
    return hold(value_type::number_integer_signed);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_unsigned() const noexcept {
    return hold(value_type::number_integer_unsigned);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_normal_integer() const noexcept {
    return is_number_signed() || is_number_unsigned();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_big_inteager() const noexcept {
    return hold(value_type::number_big_integer);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_integer() const noexcept {
    return is_number_normal_integer() || is_number_big_inteager();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_normal_float() const noexcept {
    return hold(value_type::number_floating_point);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_high_precision_float() const noexcept {
    return hold(value_type::number_high_precision_float);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number_float() const noexcept {
    return is_number_normal_float() || is_number_high_precision_float();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_normal_number() const noexcept {
    return is_number_normal_float() || is_number_normal_integer();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_high_precision_number() const noexcept {
    return is_number_high_precision_float() || is_number_big_inteager();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_number() const noexcept {
    return is_normal_number() || is_high_precision_number();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_string() const noexcept {
    return hold(value_type::string);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_object() const noexcept {
    return hold(value_type::object);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_array() const noexcept {
    return hold(value_type::array);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_primitive() const noexcept {
    return is_null() || is_string() || is_number();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::is_structured() const noexcept {
    return is_array() || is_object();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::size() const {
    return visit_valid_storage(
        [](const auto& val) -> std::size_t {
            using T = std::decay_t<decltype(val)>;
            if constexpr (std::is_same_v<T, basic_object> || std::is_same_v<T, basic_array>) {
                return val.size();
            } else if constexpr (std::is_same_v<T, std::monostate>) {
                return 0;
            } else {
                return 1;
            }
        },
        storage_,
        "cannot get JSON value size: a failed mutation left the value without an active alternative"
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::contains(std::string_view index) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->contains(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::contains(std::string_view index, value_type type) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->contains(index, type); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::empty() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(bool) {
            using T = std::decay_t<decltype(val)>;
            if constexpr (std::is_same_v<T, basic_object> || std::is_same_v<T, basic_array>) {
                return val.empty();
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object or array, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::erase(std::string_view index) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->erase(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::erase(std::size_t where) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->erase(where); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::erase(std::size_t first, std::size_t last) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->erase(first, last); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

// Decimal order and significand comparisons retain every input digit. In particular,
// rounding a textual boundary through long double before checking it is not safe.
struct numeric_decimal {
    std::string  digits;
    std::int64_t order    = 0;
    bool         negative = false;

    explicit numeric_decimal(std::string_view text) {
        negative = text.starts_with('-');
        if (negative) { text.remove_prefix(1); }
        const auto   exponent_pos = text.find_first_of("eE");
        const auto   mantissa     = text.substr(0, exponent_pos);
        std::int64_t point        = 0;
        bool         fractional   = false;
        for (const char ch : mantissa) {
            if (ch == '.') {
                fractional = true;
            } else {
                digits.push_back(ch);
                if (!fractional) { ++point; }
            }
        }
        std::int64_t exponent = 0;
        if (exponent_pos != std::string_view::npos) {
            auto       suffix = text.substr(exponent_pos + 1);
            const bool minus  = suffix.starts_with('-');
            if (minus || suffix.starts_with('+')) { suffix.remove_prefix(1); }
            const auto cap =
                static_cast<std::int64_t>(std::min<std::size_t>(text.size(), static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max() / 4)))
                + std::numeric_limits<long double>::max_exponent + 1024;
            for (const char ch : suffix) {
                const auto digit = ch - '0';
                exponent         = exponent > (cap - digit) / 10 ? cap : exponent * 10 + digit;
            }
            if (minus) { exponent = -exponent; }
        }
        const auto first = digits.find_first_not_of('0');
        if (first == std::string::npos) {
            digits.clear();
            return;
        }
        order = exponent + point - static_cast<std::int64_t>(first);
        digits.erase(0, first);
        digits.erase(digits.find_last_not_of('0') + 1);
    }
};

inline int compare_numeric_magnitude(const numeric_decimal& lhs, const numeric_decimal& rhs) {
    if (lhs.digits.empty() || rhs.digits.empty()) { return lhs.digits.empty() ? (rhs.digits.empty() ? 0 : -1) : 1; }
    if (lhs.order != rhs.order) { return lhs.order < rhs.order ? -1 : 1; }
    const auto count = std::max(lhs.digits.size(), rhs.digits.size());
    for (std::size_t i = 0; i < count; ++i) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against the digit count.
        const char left = i < lhs.digits.size() ? lhs.digits[i] : '0';
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is checked against the digit count.
        const char right = i < rhs.digits.size() ? rhs.digits[i] : '0';
        if (left != right) { return left < right ? -1 : 1; }
    }
    return 0;
}

template <typename T>
std::string numeric_integer_text(T value) {
    char       buffer[std::numeric_limits<T>::digits10 + 4]{};
    const auto result = std::to_chars(std::begin(buffer), std::end(buffer), value);
    return std::string(buffer, result.ptr);
}

template <typename T>
const numeric_decimal& numeric_float_max() {
    static const numeric_decimal bound = [] {
        // max = (radix^digits - 1) * radix^(max_exponent - digits).
        std::string digits   = "1";
        const auto  multiply = [&] {
            unsigned carry = 0;
            for (auto& digit : std::views::reverse(digits)) {
                const unsigned value = static_cast<unsigned>(digit - '0') * std::numeric_limits<T>::radix + carry;
                digit                = static_cast<char>('0' + value % 10);
                carry                = value / 10;
            }
            while (carry) {
                digits.insert(digits.begin(), static_cast<char>('0' + carry % 10));
                carry /= 10;
            }
        };
        for (int i = 0; i < std::numeric_limits<T>::digits; ++i) { multiply(); }
        for (auto& digit : std::views::reverse(digits)) {
            if (digit != '0') {
                --digit;
                break;
            }
            digit = '9';
        }
        for (int i = std::numeric_limits<T>::digits; i < std::numeric_limits<T>::max_exponent; ++i) { multiply(); }
        return numeric_decimal(digits);
    }();
    return bound;
}

template <typename T>
JSONC_RESULT(T) checked_numeric_text(std::string_view text) {
    const numeric_decimal number(text);
    if constexpr (std::same_as<T, bool>) {
        return !number.digits.empty();
    } else if constexpr (std::is_integral_v<T>) {
        const numeric_decimal bound(
            numeric_integer_text(number.negative && std::is_signed_v<T> ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max())
        );
        if ((!std::is_signed_v<T> && number.negative && !number.digits.empty()) || compare_numeric_magnitude(number, bound) > 0) {
            JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination integer range");
        }
        using Unsigned     = std::make_unsigned_t<T>;
        Unsigned magnitude = 0;
        if (!number.digits.empty()) {
            for (std::int64_t i = 0; i < number.order; ++i) {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the digit index is checked before access.
                const auto digit = static_cast<std::size_t>(i) < number.digits.size() ? number.digits[static_cast<std::size_t>(i)] - '0' : 0;
                magnitude        = static_cast<Unsigned>(magnitude * 10 + static_cast<Unsigned>(digit));
            }
        }
        if constexpr (std::is_signed_v<T>) {
            if (number.negative && magnitude != 0) { return static_cast<T>(-static_cast<T>(magnitude - 1) - 1); }
        }
        return static_cast<T>(magnitude);
    } else {
        if (compare_numeric_magnitude(number, numeric_float_max<T>()) > 0) {
            JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination floating-point range");
        }
        T value{};
        if constexpr (has_float_from_chars<T>) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (result.ec == std::errc{} && result.ptr == text.data() + text.size()) { return value; }
            if (result.ec == std::errc::result_out_of_range) { return number.negative ? -T{0} : T{0}; }
        } else {
#if defined(__APPLE__)
            if (parse_float_c_locale(text, value, true)) { return value; }
#else
            static_assert(has_float_from_chars<T>, "Floating-point std::from_chars is required on this platform");
#endif
        }
        JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: floating-point text cannot be converted");
    }
}

template <typename T, typename Source>
constexpr JSONC_RESULT(T) checked_numeric_value(Source value) {
    if constexpr (std::same_as<T, Source>) {
        return value;
    } else if constexpr (std::same_as<Source, bool>) {
        return static_cast<T>(value);
    } else if constexpr (std::is_integral_v<Source>) {
        if constexpr (std::same_as<T, bool>) {
            return value != 0;
        } else if constexpr (std::is_integral_v<T>) {
            if constexpr (std::is_signed_v<Source> && !std::is_signed_v<T>) {
                if (value < 0) { JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: negative value cannot convert to unsigned"); }
            }
            if constexpr (std::numeric_limits<T>::digits < std::numeric_limits<Source>::digits) {
                if (value > static_cast<Source>(std::numeric_limits<T>::max())) {
                    JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination integer range");
                }
                if constexpr (std::is_signed_v<T> && std::is_signed_v<Source>) {
                    if (value < static_cast<Source>(std::numeric_limits<T>::lowest())) {
                        JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination integer range");
                    }
                }
            }
            return static_cast<T>(value);
        } else {
            // Every standard floating type covers the range of the stored 64-bit integers.
            return static_cast<T>(value);
        }
    } else {
        if (!std::isfinite(value)) { JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: non-finite value cannot be converted"); }
        if constexpr (std::same_as<T, bool>) {
            return value != 0;
        } else if constexpr (std::is_integral_v<T>) {
            const auto low  = static_cast<Source>(std::numeric_limits<T>::lowest());
            const auto high = static_cast<Source>(std::numeric_limits<T>::max());
            bool       too_high;
            if constexpr (std::numeric_limits<T>::digits > std::numeric_limits<Source>::digits) {
                // The rounded upper bound is one past max; never cast that value.
                too_high = value >= high;
            } else {
                too_high = value > high;
            }
            if (value < low || too_high) { JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination integer range"); }
            return static_cast<T>(value);
        } else {
            if constexpr (
                std::numeric_limits<T>::max_exponent < std::numeric_limits<Source>::max_exponent
                || (std::numeric_limits<T>::max_exponent == std::numeric_limits<Source>::max_exponent
                    && std::numeric_limits<T>::digits < std::numeric_limits<Source>::digits)
            ) {
                if (value > static_cast<Source>(std::numeric_limits<T>::max()) || value < -static_cast<Source>(std::numeric_limits<T>::max())) {
                    JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination floating-point range");
                }
            }
            return static_cast<T>(value);
        }
    }
}

template <typename T, typename Json, typename Storage>
constexpr JSONC_RESULT(T) checked_numeric_storage(const Storage& storage) {
    return visit_valid_storage(
        [](const auto& val) -> JSONC_RESULT(T) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::is_arithmetic_v<Type>) {
                return checked_numeric_value<T>(val);
            } else if constexpr (std::same_as<Type, basic_big_integer> || std::same_as<Type, basic_high_precision_float>) {
                return checked_numeric_text<T>(val.text());
            } else {
                JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, Json>("get<T>() conversion", diagnostic_type_name<Type, Json>())));
            }
        },
        storage
    );
}

#ifndef JSONC_USE_EXPECTED
template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename T>
    requires std::is_arithmetic_v<T>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator T() const {
    return checked_numeric_storage<T, basic_jsonc>(storage_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename T>
    requires(!is_basic_jsonc_specialization<T> && std::is_convertible_v<T, std::string>)
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator T() const {
    if (auto* storage = std::get_if<std::string>(&storage_)) { return *storage; }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("string conversion", type_name())));
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <is_array_like T>
    requires(!is_basic_jsonc_specialization<T>)
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator T() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return T(storage->begin(), storage->end()); }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("array conversion", type_name())));
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <is_object_like T>
    requires(!is_basic_jsonc_specialization<T>)
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator T() const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return T(storage->begin(), storage->end()); }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("object conversion", type_name())));
#endif
}
#endif // JSONC_USE_EXPECTED

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <bool IsOrdered, bool AllowComments, bool NodeMap>
[[nodiscard]] inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::
operator basic_jsonc<IsOrdered, AllowComments, NodeMap>() const {
    return basic_jsonc<IsOrdered, AllowComments, NodeMap>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_SERIALIZATION_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool global_comments,
    bool sanitize_block_comments
) const {
    if constexpr (JsoncAllowComments) {
        auto result = visit_valid_storage(
            [&](const auto& val) {
                return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>(
                    val,
                    ensure_ascii,
                    indent,
                    ignore_comments,
                    multi_line_comments_format,
                    sanitize_block_comments
                );
            },
            storage_
        );
#ifdef JSONC_USE_EXPECTED
        if (!result) { return result; }
        auto& text = *result;
#else
        auto& text = result;
#endif
        if (!ignore_comments && global_comments) {
            auto before = format_comments(before_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global before comment");
            auto after  = format_comments(after_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global after comment");
#ifdef JSONC_USE_EXPECTED
            if (!before) { return before; }
            if (!after) { return after; }
            const auto& before_text = *before;
            const auto& after_text  = *after;
#else
            const auto& before_text = before;
            const auto& after_text  = after;
#endif
            if (!before_text.empty()) { text = before_text + text; }
            if (!after_text.empty()) {
                if (indent >= 0) { text.push_back(' '); }
                text.append(after_text);
            }
        }
        return result;
    } else {
        return visit_valid_storage(
            [&](const auto& val) {
                return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>(
                    val,
                    ensure_ascii,
                    indent,
                    ignore_comments,
                    multi_line_comments_format,
                    sanitize_block_comments
                );
            },
            storage_
        );
    }
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::optional<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::try_dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool global_comments,
    bool sanitize_block_comments
) const {
    auto result = visit_valid_storage(
        [&](const auto& val) {
            return dump_typed<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap, true>(
                val,
                ensure_ascii,
                indent,
                ignore_comments,
                multi_line_comments_format,
                sanitize_block_comments
            );
        },
        storage_
    );
    if (!result) { return std::nullopt; }

    if constexpr (JsoncAllowComments) {
        if (!ignore_comments && global_comments) {
            auto before =
                format_comments<true>(before_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global before comment");
            auto after =
                format_comments<true>(after_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global after comment");
            if (!before || !after) { return std::nullopt; }
            if (!before->empty()) { *result = *before + *result; }
            if (!after->empty()) {
                if (indent >= 0) { result->push_back(' '); }
                result->append(*after);
            }
        }
    }

    return result;
}
#endif

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::validate_ascii() const noexcept {
    if (storage_.valueless_by_exception()) { return false; }
    return std::visit(
        [](const auto& value) {
            using T = std::remove_cvref_t<decltype(value)>;
            if constexpr (std::is_same_v<T, std::string>) {
                return valid_utf8(value);
            } else if constexpr (std::is_same_v<T, basic_object> || std::is_same_v<T, basic_array>) {
                return value.validate_ascii();
            } else {
                return true;
            }
        },
        storage_
    );
}

template <typename T>
constexpr bool always_false_v = false;

template <typename T, bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
constexpr bool is_jsonc_type_convertible_v = [] {
    return []<std::size_t... I>(std::index_sequence<I...>) {
        return (
            std::same_as<std::variant_alternative_t<I, typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::type_variant>, T>
            || ...
        );
    }(std::make_index_sequence<std::variant_size_v<typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::type_variant>>{});
}();

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename T>
inline JSONC_RESULT(T&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::as() {
    if constexpr (is_jsonc_type_convertible_v<T, JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>) {
        return visit_valid_storage(
            [](auto& val) -> JSONC_RESULT(T&) {
                using Type = std::decay_t<decltype(val)>;
                if constexpr (std::same_as<Type, T>) {
                    return val;
                } else {
                    JSONC_DETAIL_TYPE_ERROR(
                        (diagnostic_conversion_error<T, basic_jsonc>("as<T>() exact access", diagnostic_type_name<Type, basic_jsonc>()))
                    );
                }
            },
            storage_
        );
    } else {
        static_assert(always_false_v<T>, "Type is not any jsonc internal Type, use get<T> instead of as<T>");
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename T>
inline JSONC_RESULT(const T&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::as() const {
    if constexpr (is_jsonc_type_convertible_v<T, JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>) {
        return visit_valid_storage(
            [](const auto& val) -> JSONC_RESULT(const T&) {
                using Type = std::decay_t<decltype(val)>;
                if constexpr (std::same_as<Type, T>) {
                    return val;
                } else {
                    JSONC_DETAIL_TYPE_ERROR(
                        (diagnostic_conversion_error<T, basic_jsonc>("as<T>() exact access", diagnostic_type_name<Type, basic_jsonc>()))
                    );
                }
            },
            storage_
        );
    } else {
        static_assert(always_false_v<T>, "Type is not any jsonc internal Type, use get<T> instead of as<T>");
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename T>
    requires std::is_arithmetic_v<T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get() const {
    return checked_numeric_storage<T, basic_jsonc>(storage_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <typename T>
    requires std::is_convertible_v<T, std::string>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get() const {
    if (auto* storage = std::get_if<std::string>(&storage_)) { return *storage; }
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("get<T>() conversion", type_name())));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <is_array_like T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
#ifdef JSONC_USE_EXPECTED
        if constexpr (requires { typename T::value_type; }) {
            using Element         = typename T::value_type;
            using ElementIterator = std::move_iterator<typename std::vector<Element>::iterator>;
            if constexpr (
                std::is_constructible_v<T, ElementIterator, ElementIterator>
                && (is_basic_jsonc_specialization<Element> || requires(const basic_jsonc& value) { value.template get<Element>(); })
            ) {
                std::vector<Element> elements;
                for (const auto& value : *storage) {
                    if constexpr (is_basic_jsonc_specialization<Element>) {
                        elements.push_back(value);
                    } else {
                        auto converted = value.template get<Element>();
                        if (!converted) { return std::unexpected(std::move(converted.error())); }
                        elements.push_back(std::move(*converted));
                    }
                }
                return T(std::make_move_iterator(elements.begin()), std::make_move_iterator(elements.end()));
            } else {
                return T(storage->begin(), storage->end());
            }
        } else
#endif
        {
            return T(storage->begin(), storage->end());
        }
    }
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("get<T>() conversion", type_name())));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
template <is_object_like T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get() const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
#ifdef JSONC_USE_EXPECTED
        using Key           = typename T::key_type;
        using Mapped        = typename T::mapped_type;
        using EntryIterator = std::move_iterator<typename std::vector<std::pair<Key, Mapped>>::iterator>;
        if constexpr (
            std::is_constructible_v<T, EntryIterator, EntryIterator>
            && (is_basic_jsonc_specialization<Mapped> || requires(const basic_jsonc& value) { value.template get<Mapped>(); })
        ) {
            std::vector<std::pair<Key, Mapped>> elements;
            for (const auto& [key, value] : *storage) {
                if constexpr (is_basic_jsonc_specialization<Mapped>) {
                    elements.emplace_back(key, value);
                } else {
                    auto converted = value.template get<Mapped>();
                    if (!converted) { return std::unexpected(std::move(converted.error())); }
                    elements.emplace_back(key, std::move(*converted));
                }
            }
            return T(std::make_move_iterator(elements.begin()), std::make_move_iterator(elements.end()));
        } else
#endif
        {
            return T(storage->begin(), storage->end());
        }
    }
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("get<T>() conversion", type_name())));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string_view) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_big_int_view() const {
    if (auto* storage = std::get_if<basic_big_integer>(&storage_)) { return storage->text(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be a big integer, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_any_int_string() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(std::string) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<basic_big_integer, Type>) {
                return std::string(val.text());
            } else if constexpr (std::same_as<std::int64_t, Type> || std::same_as<std::uint64_t, Type>) {
                return std::to_string(val);
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be any integer type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string_view) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_high_precision_float_view() const {
    if (auto* storage = std::get_if<basic_high_precision_float>(&storage_)) { return storage->text(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be a high-precision float, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_any_float_string() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(std::string) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<basic_high_precision_float, Type>) {
                return std::string(val.text());
            } else if constexpr (std::same_as<long double, Type>) {
                return std::format("{}", val);
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be any floating-point type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_any_number_string() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(std::string) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<basic_high_precision_float, Type> || std::same_as<basic_big_integer, Type>) {
                return std::string(val.text());
            } else if constexpr (std::same_as<long double, Type> || std::same_as<std::int64_t, Type> || std::same_as<std::uint64_t, Type>) {
                return std::format("{}", val);
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be any number type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator[](std::string_view index) {
    if (hold(value_type::null)) { storage_.template emplace<6>(); }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator[](std::string_view index) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        auto res = storage->storage_.find(index);
        if (res != storage->storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
        JSONC_DETAIL_OUT_OF_RANGE(std::format("object key {} was not found", diagnostic_quote(index)));
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator[](std::size_t index) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator[](std::size_t index) const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::at(
    std::string_view index
) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::at(
    std::string_view                                                     index,
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& default_value
) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index, default_value); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::at(std::string_view index) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::at(
    std::size_t index
) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::at(std::size_t index) const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::push_back(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& val
) {
    if (hold(value_type::null)) { storage_.template emplace<7>(); }
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        storage->push_back(std::move(val));
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::push_back(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&& val
) {
    if (hold(value_type::null)) { storage_.template emplace<7>(); }
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        storage->push_back(std::move(val));
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::front() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->front(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::front() {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->front(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::back() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->back(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::back() {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->back(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::clear() {
    return visit_valid_storage(
        [&](auto& val) -> JSONC_RESULT(void) {
            using T = std::decay_t<decltype(val)>;
            if constexpr (std::is_same_v<T, basic_object> || std::is_same_v<T, basic_array>) {
                val.clear();
                return JSONC_DETAIL_MAKE_VOID_RESULT();
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array or object, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::begin() {
    return iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::end() {
    return iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::begin() const {
    return const_iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::end() const {
    return const_iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::cbegin() const {
    return const_iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::cend() const {
    return const_iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::rbegin() {
    return reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::rend() {
    return reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::rbegin() const {
    return const_reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::rend() const {
    return const_reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::crbegin() const {
    return const_reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::crend() const {
    return const_reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::deep_merge(const basic_jsonc& other, bool merge_list) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the source may alias the destination.
    const basic_jsonc source(other);
    deep_merge_impl(source, merge_list);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::deep_merge_impl(const basic_jsonc& other, bool merge_list) {
    if (auto* target = std::get_if<basic_object>(&storage_); target && other.is_object()) {
        const auto& source = std::get<basic_object>(other.storage_);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
        for (const auto& [key, value] : source) { (*target)[key].deep_merge_impl(value, merge_list); }
    } else if (auto* array = std::get_if<basic_array>(&storage_); array && other.is_array() && merge_list) {
        array->deep_merge(std::get<basic_array>(other.storage_));
    } else {
        operator=(other);
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::merge_patch(const basic_jsonc& patch) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the patch may alias the destination.
    const basic_jsonc source(patch);
    merge_patch_impl(source);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::merge_patch_impl(const basic_jsonc& patch) {
    const auto* source = std::get_if<basic_object>(&patch.storage_);
    if (!source) {
        operator=(patch);
        return;
    }
    if (!is_object()) { storage_ = basic_object{}; }
    auto& target = std::get<basic_object>(storage_);
    for (const auto& [key, value] : *source) {
        if (value.is_null()) {
            target.erase(key);
        } else {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
            target[key].merge_patch_impl(value);
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::merge_comments(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& other
)
    requires(JsoncAllowComments)
{
    if (is_object() && other.is_object()) {
#ifdef JSONC_USE_EXPECTED
        as<basic_object>()->get().merge_comments(other.as<basic_object>()->get());
#else
        as<basic_object>().merge_comments(other.as<basic_object>());
#endif
    } else if (is_array() && other.is_array()) {
#ifdef JSONC_USE_EXPECTED
        as<basic_array>()->get().merge_comments(other.as<basic_array>()->get());
#else
        as<basic_array>().merge_comments(other.as<basic_array>());
#endif
    }
    set_before_comments(other.get_before_comments());
    set_after_comments(other.get_after_comments());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::move_comments_to_before()
    requires(JsoncAllowComments)
{
    if (is_object()) {
#ifdef JSONC_USE_EXPECTED
        as<basic_object>()->get().move_comments_to_before();
#else
        as<basic_object>().move_comments_to_before();
#endif
    } else if (is_array()) {
#ifdef JSONC_USE_EXPECTED
        as<basic_array>()->get().move_comments_to_before();
#else
        as<basic_array>().move_comments_to_before();
#endif
    }
    before_comments_.insert(before_comments_.end(), after_comments_.begin(), after_comments_.end());
    after_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::operator==(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>& other
) const {
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::has_before_comments() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_.size() != 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::has_after_comments() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_.size() != 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::before_comments() noexcept
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline const std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::before_comments() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::after_comments() noexcept
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline const std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::after_comments() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::vector<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_before_comments() const
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::vector<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_after_comments() const
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::set_before_comments(const std::vector<std::string>& comments)
    requires(JsoncAllowComments)
{
    before_comments_ = comments;
    trim_comment_edges(before_comments_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::set_after_comments(const std::vector<std::string>& comments)
    requires(JsoncAllowComments)
{
    after_comments_ = comments;
    trim_comment_edges(after_comments_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::add_before_comment(std::string_view comment)
    requires(JsoncAllowComments)
{
    append_comment_lines(before_comments_, comment);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::add_after_comment(std::string_view comment)
    requires(JsoncAllowComments)
{
    append_comment_lines(after_comments_, comment);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::clear_before_comments()
    requires(JsoncAllowComments)
{
    before_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::clear_after_comments()
    requires(JsoncAllowComments)
{
    after_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::remove_before_comment(std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (comment_index < before_comments_.size()) {
        before_comments_.erase(before_comments_.begin() + static_cast<decltype(before_comments_)::difference_type>(comment_index));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::remove_after_comment(std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (comment_index < after_comments_.size()) {
        after_comments_.erase(after_comments_.begin() + static_cast<decltype(after_comments_)::difference_type>(comment_index));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::before_comments_size() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::after_comments_size() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::has_key_before_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->has_key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::has_key_after_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->has_key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::key_before_comments(
    std::string_view index
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::key_after_comments(
    std::string_view index
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    std::string
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_key_before_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_before_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    std::string
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::get_key_after_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_after_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::set_key_before_comments(
    std::string_view                index,
    const std::vector<std::string>& comments
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->set_key_before_comments(index, comments); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::set_key_after_comments(
    std::string_view                index,
    const std::vector<std::string>& comments
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->set_key_after_comments(index, comments); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::add_key_before_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->add_key_before_comment(index, comment); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::add_key_after_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->add_key_after_comment(index, comment); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::clear_key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        storage->clear_key_before_comments(index);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::clear_key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        storage->clear_key_after_comments(index);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::remove_key_before_comment(std::string_view index, std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->remove_key_before_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::remove_key_after_comment(std::string_view index, std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->remove_key_after_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::size_t) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::key_before_comments_size(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments_size(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_RESULT(std::size_t) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::key_after_comments_size(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments_size(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

inline std::optional<basic_big_integer> basic_big_integer::from_text(std::string_view text) {
    if (text.empty()) { return std::nullopt; }
    bool       is_integer{true};
    bool       is_negative{false};
    bool       is_scientific{false};
    const auto number = extract_jsonc_number(text, is_integer, is_negative, is_scientific);
    if (number.empty() || !text.empty() || !is_integer) { return std::nullopt; }
    return basic_big_integer(number, validated_text_t{});
}

inline std::optional<basic_high_precision_float> basic_high_precision_float::from_text(std::string_view text) {
    if (text.empty()) { return std::nullopt; }
    bool       is_integer{true};
    bool       is_negative{false};
    bool       is_scientific{false};
    const auto number = extract_jsonc_number(text, is_integer, is_negative, is_scientific);
    if (number.empty() || !text.empty() || is_integer) { return std::nullopt; }
    return basic_high_precision_float(number, validated_text_t{});
}

inline bool is_int(std::string_view view) {
    if (view.starts_with('-') || view.starts_with('+')) { view.remove_prefix(1); }
    return std::ranges::all_of(view, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::from_any_int(std::string_view view) {
    if (view.empty()) { return std::nullopt; }
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (is_int && view.empty()) {
        if (is_negative) {
            std::int64_t res{};
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = basic_big_integer::from_text(num_str);
                if (!big_integer) { return std::nullopt; }
                return basic_jsonc(*big_integer);
            }
            return res;
        } else {
            std::uint64_t res{};
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = basic_big_integer::from_text(num_str);
                if (!big_integer) { return std::nullopt; }
                return basic_jsonc(*big_integer);
            }
            return res;
        }
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::from_any_float(std::string_view view, bool float_keep_precision) {
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (!is_int && view.empty()) {
        long double res{};
        if (!parse_float_compat(num_str, res) || (float_keep_precision && !float_roundtrips(num_str, res))) {
            auto high_precision_float = basic_high_precision_float::from_text(num_str);
            if (!high_precision_float) { return std::nullopt; }
            return basic_jsonc(*high_precision_float);
        }
        return res;
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::from_any_number(std::string_view view, bool float_keep_precision) {
    if (view.empty()) { return std::nullopt; }
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (view.empty()) {
        if (is_int) {
            if (is_negative) {
                std::int64_t res{};
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
                auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
                if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                    auto big_integer = basic_big_integer::from_text(num_str);
                    if (!big_integer) { return std::nullopt; }
                    return basic_jsonc(*big_integer);
                }
                return res;
            } else {
                std::uint64_t res{};
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
                auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
                if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                    auto big_integer = basic_big_integer::from_text(num_str);
                    if (!big_integer) { return std::nullopt; }
                    return basic_jsonc(*big_integer);
                }
                return res;
            }
        } else {
            long double res{};
            if (!parse_float_compat(num_str, res) || (float_keep_precision && !float_roundtrips(num_str, res))) {
                auto high_precision_float = basic_high_precision_float::from_text(num_str);
                if (!high_precision_float) { return std::nullopt; }
                return basic_jsonc(*high_precision_float);
            }
            return res;
        }
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_PARSE_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::
    parse(std::string_view content, bool allow_trailing_comma, bool ignore_comments, bool float_keep_precision) {
    const detail::parse_context context{content, get_max_parse_depth()};
    return detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>(
        content,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        0,
        context
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline JSONC_PARSE_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::
    parse_full(std::string_view content, bool allow_trailing_comma, bool ignore_comments, bool float_keep_precision) {
    const detail::parse_context context{content, get_max_parse_depth()};
    auto                        result = detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>(
        content,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        0,
        context
    );
#if defined(JSONC_USE_EXPECTED) || defined(JSONC_NO_EXCEPTION)
    if (!result) { return result; }
#endif
    if (!content.empty()) {
        JSONC_DETAIL_PARSE_ERROR_AT(
            trailing_input,
            context,
            content,
            std::format("unexpected trailing input; expected end of input, found {}", diagnostic_token(content))
        );
    }
    return result;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, bool JsoncNodeMap>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap>::validate(
    std::string_view content,
    bool             allow_trailing_comma,
    bool             ignore_comments,
    bool             float_keep_precision
) {
    const detail::parse_context context{content, get_max_parse_depth()};
    auto                        result = detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments, JsoncNodeMap, true>(
        content,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        0,
        context
    );
    return result.has_value() && content.empty();
}

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail