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
#include <limits>
#include <ranges>

namespace sculk::jsonc::inline abi_v2_0_0::detail {

inline std::vector<std::string> split_comments(std::string_view comment) noexcept {
    std::vector<std::string> result{};
    if (!comment.empty()) {
        std::size_t pos = 0;
        while ((pos = comment.find('\n')) != std::string::npos) {
            if (pos != 0) {
                auto line = comment.substr(0, pos);
                if (!line.empty()) { result.emplace_back(line); }
            }
            comment.remove_prefix(pos + 1);
        }
        if (!comment.empty()) { result.emplace_back(comment); }
    }
    return result;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::basic_object(
    std::initializer_list<std::pair<std::string, basic_jsonc<JsoncIsOrdered, JsoncAllowComments>>> val
) {
    for (const auto& [k, v] : val) { storage_.try_emplace(k, v); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::operator[](std::string_view index) {
    if constexpr (!JsoncIsOrdered) {
        auto it = storage_.find(index);
        if (it != storage_.end()) { return it->second; }
        return storage_.try_emplace(std::string(index)).first->second;
    } else {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        return *storage_.try_emplace(index).first.value();
#else
        return storage_.try_emplace(index).first->second;
#endif
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::operator[](
    std::string_view index
) const {
    auto res = storage_.find(index);
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(*res.value()); }
    } else {
        if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    }
#else
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
#endif
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::at(
    std::string_view index
) {
    auto res = storage_.find(index);
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(*res.value()); }
    } else {
        if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    }
#else
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
#endif
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::at(
    std::string_view index
) const {
    auto res = storage_.find(index);
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(*res.value()); }
    } else {
        if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    }
#else
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
#endif
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::at(
    std::string_view                                       index,
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& default_value
) {
    auto res = storage_.find(index);
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        if (res != storage_.end()) { return *res.value(); }
    } else {
        if (res != storage_.end()) { return res->second; }
    }
#else
    if (res != storage_.end()) { return res->second; }
#endif
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return *storage_.try_emplace(index, default_value).first.value();
    } else {
        return storage_.try_emplace(std::string(index), default_value).first->second;
    }
#else
    if constexpr (JsoncIsOrdered) {
        return storage_.try_emplace(index, default_value).first->second;
    } else {
        return storage_.try_emplace(std::string(index), default_value).first->second;
    }
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::contains(std::string_view index) const noexcept {
    return storage_.contains(index);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::contains(std::string_view index, value_type type) const noexcept {
    auto result = storage_.find(index);
    if (result != storage_.end()) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        if constexpr (JsoncIsOrdered) {
            return result.value()->type() == type;
        } else {
            return result->second.type() == type;
        }
#else
        return result->second.type() == type;
#endif
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::size() const noexcept {
    return storage_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::empty() const noexcept {
    return storage_.empty();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::erase(std::string_view index) noexcept {
    if constexpr (JsoncAllowComments) {
        auto comment_it = key_comments_.find(index);
        if (comment_it != key_comments_.end()) { key_comments_.erase(comment_it); }
    }
    if constexpr (JsoncIsOrdered) {
        return storage_.erase(index);
    } else {
        auto it = storage_.find(index);
        if (it == storage_.end()) { return false; }
        storage_.erase(it);
        return true;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::clear() noexcept {
    storage_.clear();
    if constexpr (JsoncAllowComments) { key_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::string basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments>(*this, ensure_ascii, indent, ignore_comments, multi_line_comments_format);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline const std::string& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_index(std::size_t index) const noexcept {
    if constexpr (JsoncIsOrdered) {
        return storage_.key_index(index);
    } else {
        auto it =
            std::next(storage_.begin(), static_cast<std::map<std::string, basic_jsonc<JsoncIsOrdered, JsoncAllowComments>>::difference_type>(index));
        if (it != storage_.end()) { return it->first; }
        std::abort();
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::has_key_before_comments(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return !res->second.before_comments_.empty(); }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::has_key_after_comments(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return !res->second.after_comments_.empty(); }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return res->second.before_comments_;
    } else {
        return key_comments_.try_emplace(std::string(index)).first->second.before_comments_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return res->second.after_comments_;
    } else {
        return key_comments_.try_emplace(std::string(index)).first->second.after_comments_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::get_key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::get_key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_; }
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    std::string
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::get_key_before_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.before_comments_.size()) { return res->second.before_comments_[comment_index]; }
        JSONC_DETAIL_OUT_OF_RANGE("comment index out of range");
    }
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    std::string
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::get_key_after_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.after_comments_.size()) { return res->second.after_comments_[comment_index]; }
        JSONC_DETAIL_OUT_OF_RANGE("comment index out of range");
    }
    JSONC_DETAIL_KEY_ERROR(std::format("Invalid key: {}", index));
}


template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::set_key_before_comments(
    std::string_view                index,
    const std::vector<std::string>& comments
)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            res->second.before_comments_ = comments;
        } else {
            key_comments_.try_emplace(std::string(index)).first->second.before_comments_ = comments;
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::set_key_after_comments(
    std::string_view                index,
    const std::vector<std::string>& comments
)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            res->second.after_comments_ = comments;
        } else {
            key_comments_.try_emplace(std::string(index)).first->second.after_comments_ = comments;
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::add_key_before_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            auto parsed = split_comments(comment);
            res->second.before_comments_.insert(res->second.before_comments_.end(), parsed.begin(), parsed.end());
        } else {
            auto  parsed   = split_comments(comment);
            auto& comments = key_comments_.try_emplace(std::string(index)).first->second.before_comments_;
            comments.insert(comments.end(), parsed.begin(), parsed.end());
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::add_key_after_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            auto parsed = split_comments(comment);
            res->second.after_comments_.insert(res->second.after_comments_.end(), parsed.begin(), parsed.end());
        } else {
            auto  parsed   = split_comments(comment);
            auto& comments = key_comments_.try_emplace(std::string(index)).first->second.after_comments_;
            comments.insert(comments.end(), parsed.begin(), parsed.end());
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::clear_key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { res->second.before_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::clear_key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { res->second.after_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::remove_key_before_comment(std::string_view index, std::size_t comment_index)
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::remove_key_after_comment(std::string_view index, std::size_t comment_index)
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_before_comments_size(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_.size(); }
    return 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::key_after_comments_size(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_.size(); }
    return 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::begin() noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_begin();
    } else {
        return storage_.begin();
    }
#else
    return storage_.begin();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::end() noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_end();
    } else {
        return storage_.end();
    }
#else
    return storage_.end();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::begin() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_begin();
    } else {
        return storage_.begin();
    }
#else
    return storage_.begin();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::end() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_end();
    } else {
        return storage_.end();
    }
#else
    return storage_.end();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::cbegin() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_begin();
    } else {
        return storage_.cbegin();
    }
#else
    return storage_.cbegin();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::cend() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_end();
    } else {
        return storage_.cend();
    }
#else
    return storage_.cend();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::entry_begin() noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_begin();
    } else {
        return storage_.begin();
    }
#else
    return storage_.begin();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::entry_end() noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_end();
    } else {
        return storage_.end();
    }
#else
    return storage_.end();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::entry_begin() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_begin();
    } else {
        return storage_.begin();
    }
#else
    return storage_.begin();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::entry_end() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        return storage_.entry_end();
    } else {
        return storage_.end();
    }
#else
    return storage_.end();
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::rbegin() noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::rend() noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::rbegin() const noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::rend() const noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::crbegin() const noexcept {
    return storage_.crbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::crend() const noexcept {
    return storage_.crend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::merge_patch(const basic_object& other, bool merge_list) {
    for (const auto& [key, val] : other) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        if constexpr (JsoncIsOrdered) {
            operator[](key).merge_patch(val, merge_list);
        } else {
            operator[](key).merge_patch(val, merge_list);
        }
#else
        operator[](key).merge_patch(val, merge_list);
#endif
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::merge_patch(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other,
    bool                                                   merge_list
) {
    if (auto* rhs = std::get_if<basic_object>(&other.storage_)) {
        merge_patch(*rhs, merge_list);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", other.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::merge_comments(const basic_object& other)
    requires(JsoncAllowComments)
{
    for (const auto& [key, val] : other) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        if constexpr (JsoncIsOrdered) {
            const basic_jsonc& value = val;
            if (contains(key)) {
                operator[](key).set_before_comments(value.get_before_comments());
                operator[](key).set_after_comments(value.get_after_comments());
                operator[](key).merge_comments(value);
            }
        } else {
            if (contains(key)) {
                operator[](key).set_before_comments(val.get_before_comments());
                operator[](key).set_after_comments(val.get_after_comments());
                operator[](key).merge_comments(val);
            }
        }
#else
        if (contains(key)) {
            operator[](key).set_before_comments(val.get_before_comments());
            operator[](key).set_after_comments(val.get_after_comments());
            operator[](key).merge_comments(val);
        }
#endif
#ifndef JSONC_USE_TSL_ORDERED_MAP
#ifdef JSONC_USE_EXPECTED
        if (other.has_key_before_comments(key)) { set_key_before_comments(key, *other.get_key_before_comments(key)); }
        if (other.has_key_after_comments(key)) { set_key_after_comments(key, *other.get_key_after_comments(key)); }
#else
        if (other.has_key_before_comments(key)) { set_key_before_comments(key, other.get_key_before_comments(key)); }
        if (other.has_key_after_comments(key)) { set_key_after_comments(key, other.get_key_after_comments(key)); }
#endif
#else
        if (contains(key)) {
            if (other.has_key_before_comments(key)) {
#ifdef JSONC_USE_EXPECTED
                set_key_before_comments(key, *other.get_key_before_comments(key));
#else
                set_key_before_comments(key, other.get_key_before_comments(key));
#endif
            }
            if (other.has_key_after_comments(key)) {
#ifdef JSONC_USE_EXPECTED
                set_key_after_comments(key, *other.get_key_after_comments(key));
#else
                set_key_after_comments(key, other.get_key_after_comments(key));
#endif
            }
        }
#endif
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::move_comments_to_before()
    requires(JsoncAllowComments)
{
    for (const auto& [key, val] : *this) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        if constexpr (JsoncIsOrdered) {
            basic_jsonc& value = val;
            if (has_key_after_comments(key)) {
#ifdef JSONC_USE_EXPECTED
                auto& source = *key_after_comments(key);
#else
                auto& source = key_after_comments(key);
#endif
                key_before_comments(key).insert(key_before_comments(key).end(), source.begin(), source.end());
                clear_key_after_comments(key);
            }
            auto& before = value.before_comments();
            key_before_comments(key).insert(key_before_comments(key).end(), before.begin(), before.end());
            value.clear_before_comments();
            auto& after = value.after_comments();
            key_before_comments(key).insert(key_before_comments(key).end(), after.begin(), after.end());
            value.clear_after_comments();
            value.move_comments_to_before();
            continue;
        }
#endif
        if (has_key_after_comments(key)) {
#ifdef JSONC_USE_EXPECTED
            auto& source = *key_after_comments(key);
#else
            auto& source = key_after_comments(key);
#endif
            key_before_comments(key).insert(key_before_comments(key).end(), source.begin(), source.end());
            clear_key_after_comments(key);
        }
        auto& before = operator[](key).before_comments();
        key_before_comments(key).insert(key_before_comments(key).end(), before.begin(), before.end());
        operator[](key).clear_before_comments();
        auto& after = operator[](key).after_comments();
        key_before_comments(key).insert(key_before_comments(key).end(), after.begin(), after.end());
        operator[](key).clear_after_comments();
        operator[](key).move_comments_to_before();
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::operator==(const basic_object& other) const {
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
    if constexpr (JsoncIsOrdered) {
        if (storage_.size() != other.storage_.size()) { return false; }
        for (const auto& [key, value] : storage_) {
            auto it = other.storage_.find(key);
            if (it == other.storage_.end() || !(value == it->second)) { return false; }
        }
        return true;
    }
#endif
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_object::operator==(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other) const {
    if (auto* rhs = std::get_if<basic_object>(&other.storage_)) { return *this == *rhs; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::basic_array(
    std::initializer_list<basic_jsonc<JsoncIsOrdered, JsoncAllowComments>> val
)
: storage_(val) {}


template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::operator[](std::size_t index) noexcept {
    return storage_[index];
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::operator[](std::size_t index) const noexcept {
    return JSONC_DETAIL_MAKE_RESULT(storage_[index]);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::at(
    std::size_t index
) {
    if (index < storage_.size()) { return JSONC_DETAIL_MAKE_RESULT(storage_[index]); }
    JSONC_DETAIL_OUT_OF_RANGE("Index out of range");
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::at(std::size_t index) const {
    if (index < storage_.size()) { return JSONC_DETAIL_MAKE_RESULT(storage_[index]); }
    JSONC_DETAIL_OUT_OF_RANGE("Index out of range");
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::size() const noexcept {
    return storage_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::empty() const noexcept {
    return storage_.empty();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::clear() noexcept {
    storage_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::erase(std::size_t where) {
    if (where < storage_.size()) {
        storage_.erase(storage_.begin() + static_cast<decltype(storage_)::difference_type>(where));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::erase(std::size_t first, std::size_t last) {
    if (first < last && last < storage_.size()) {
        storage_.erase(
            storage_.begin() + static_cast<decltype(storage_)::difference_type>(first),
            storage_.begin() + static_cast<decltype(storage_)::difference_type>(last)
        );
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::erase(const_iterator where) {
    return storage_.erase(where);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::erase(const_iterator first, const_iterator last) {
    return storage_.erase(first, last);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::push_back(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& val) {
    storage_.push_back(val);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::push_back(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&& val) {
    storage_.push_back(std::move(val));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::front() const noexcept {
    return storage_.front();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::front() noexcept {
    return storage_.front();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::back() const noexcept {
    return storage_.back();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::back() noexcept {
    return storage_.back();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::string basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments>(*this, ensure_ascii, indent, ignore_comments, multi_line_comments_format);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::cbegin() const noexcept {
    return storage_.cbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::cend() const noexcept {
    return storage_.cend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::rbegin() noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::rend() noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::rbegin() const noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::rend() const noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::crbegin() const noexcept {
    return storage_.crbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::crend() const noexcept {
    return storage_.crend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::merge_patch(const basic_array& other) {
    if (other.empty()) { return; }
    for (const auto& val : other.storage_) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::merge_patch(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other
) {
    if (auto* rhs = std::get_if<basic_array>(&other.storage_)) {
        merge_patch(*rhs);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", other.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::merge_comments(const basic_array& other)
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::move_comments_to_before()
    requires(JsoncAllowComments)
{
    for (auto& val : *this) {
        val.before_comments_.insert(val.before_comments_.end(), val.after_comments_.begin(), val.after_comments_.end());
        val.after_comments_.clear();
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::operator==(const basic_array& other) const {
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_array::operator==(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other) const {
    if (auto* rhs = std::get_if<basic_array>(&other.storage_)) { return storage_ == rhs->storage_; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <bool IsOrdered, bool AllowComments>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_jsonc(const basic_jsonc<IsOrdered, AllowComments>& other) noexcept {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments) {
        storage_ = other.storage_;
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = other.before_comments_;
            after_comments_  = other.after_comments_;
        }
    } else {
        std::visit(
            [&](const auto val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::object_type>) {
                    auto value = object_type();
#if defined(JSONC_USE_TSL_ORDERED_MAP)
                    if constexpr (IsOrdered) {
                        for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(*v); }
                    } else {
                        for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(v); }
                    }
#else
                    for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(v); }
#endif
                    if constexpr (JsoncAllowComments && AllowComments) { value.key_comments_ = other.key_comments_; }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::array_type>) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <bool IsOrdered, bool AllowComments>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::basic_jsonc(basic_jsonc<IsOrdered, AllowComments>&& other) noexcept {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments) {
        storage_ = std::move(other.storage_);
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = std::move(other.before_comments_);
            after_comments_  = std::move(other.after_comments_);
        }
    } else {
        std::visit(
            [&](const auto val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::object_type>) {
                    auto value = object_type();
#if defined(JSONC_USE_TSL_ORDERED_MAP)
                    if constexpr (IsOrdered) {
                        for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(*v)); }
                    } else {
                        for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(v)); }
                    }
#else
                    for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(v)); }
#endif
                    if constexpr (JsoncAllowComments && AllowComments) { value.key_comments_ = std::move(other.key_comments_); }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::array_type>) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <bool IsOrdered, bool AllowComments>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator=(const basic_jsonc<IsOrdered, AllowComments>& other) noexcept {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments) {
        storage_ = other.storage_;
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = other.before_comments_;
            after_comments_  = other.after_comments_;
        }
    } else {
        std::visit(
            [&](const auto val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::object_type>) {
                    auto value = object_type();
#if defined(JSONC_USE_TSL_ORDERED_MAP)
                    if constexpr (IsOrdered) {
                        for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(*v); }
                    } else {
                        for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(v); }
                    }
#else
                    for (const auto& [k, v] : val.storage_) { value[k] = basic_jsonc(v); }
#endif
                    if constexpr (JsoncAllowComments && AllowComments) { value.key_comments_ = other.key_comments_; }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::array_type>) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <bool IsOrdered, bool AllowComments>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator=(basic_jsonc<IsOrdered, AllowComments>&& other) noexcept {
    if constexpr (JsoncIsOrdered == IsOrdered && JsoncAllowComments == AllowComments) {
        storage_ = std::move(other.storage_);
        if constexpr (JsoncAllowComments && AllowComments) {
            before_comments_ = std::move(other.before_comments_);
            after_comments_  = std::move(other.after_comments_);
        }
    } else {
        std::visit(
            [&](const auto val) {
                using VT = std::remove_cvref_t<decltype(val)>;
                if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::object_type>) {
                    auto value = object_type();
#if defined(JSONC_USE_TSL_ORDERED_MAP)
                    if constexpr (IsOrdered) {
                        for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(*v)); }
                    } else {
                        for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(v)); }
                    }
#else
                    for (auto&& [k, v] : val.storage_) { value[k] = basic_jsonc(std::move(v)); }
#endif
                    if constexpr (JsoncAllowComments && AllowComments) { value.key_comments_ = std::move(other.key_comments_); }
                    storage_ = std::move(value);
                } else if constexpr (std::same_as<VT, typename basic_jsonc<IsOrdered, AllowComments>::array_type>) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr value_type basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::type() const noexcept {
    return static_cast<value_type>(storage_.index());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr std::string_view basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::type_name() const noexcept {
    switch (type()) {
    case value_type::null:
        return "null";
    case value_type::boolean:
        return "boolean";
    case value_type::number_integer_signed:
        return "signed inteager";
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
        return "big inteager";
    case value_type::number_high_precision_float:
        return "high-precision float";
    }
    std::unreachable();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::hold(value_type value_type) const noexcept {
    return type() == value_type;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_null() const noexcept {
    return hold(value_type::null);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_boolean() const noexcept {
    return hold(value_type::boolean);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_signed() const noexcept {
    return hold(value_type::number_integer_signed);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_unsigned() const noexcept {
    return hold(value_type::number_integer_unsigned);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_normal_integer() const noexcept {
    return is_number_signed() || is_number_unsigned();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_big_inteager() const noexcept {
    return hold(value_type::number_big_integer);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_integer() const noexcept {
    return is_number_normal_integer() || is_number_big_inteager();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_normal_float() const noexcept {
    return hold(value_type::number_floating_point);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_high_precision_float() const noexcept {
    return hold(value_type::number_high_precision_float);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number_float() const noexcept {
    return is_number_normal_float() || is_number_high_precision_float();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_normal_number() const noexcept {
    return is_number_normal_float() || is_number_normal_integer();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_high_precision_number() const noexcept {
    return is_number_high_precision_float() || is_number_big_inteager();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_number() const noexcept {
    return is_normal_number() || is_high_precision_number();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_string() const noexcept {
    return hold(value_type::string);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_object() const noexcept {
    return hold(value_type::object);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_array() const noexcept {
    return hold(value_type::array);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_primitive() const noexcept {
    return is_null() || is_string() || is_number();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::is_structured() const noexcept {
    return is_array() || is_object();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::size() const noexcept {
    return std::visit(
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
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::contains(std::string_view index) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->contains(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::contains(std::string_view index, value_type type) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->contains(index, type); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::empty() const {
    return std::visit(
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::erase(std::string_view index) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->erase(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::erase(std::size_t where) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->erase(where); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::erase(std::size_t first, std::size_t last) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->erase(first, last); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <typename T>
    requires(std::is_arithmetic_v<T> && !std::same_as<T, bool>)
constexpr T truncate_high_precision_number(std::string_view num_str) {
    T value{};
    if constexpr (std::is_floating_point_v<T>) {
        long double parsed{};
        if (parse_float_compat(num_str, parsed)) { return static_cast<T>(parsed); }
    } else {
        auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), value);
        if (ec == std::errc{} && ptr == num_str.data() + num_str.size()) { return value; }
    }
    return num_str.starts_with('-') ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <typename T>
    requires std::is_arithmetic_v<T>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator T() const {
    return std::visit(
        [](const auto& val) -> T {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::is_convertible_v<Type, T>) {
                return static_cast<T>(val);
            } else if constexpr (std::same_as<Type, basic_big_integer>) {
                if constexpr (std::same_as<T, bool>) {
                    return val.view_ != "0";
                } else {
                    return truncate_high_precision_number<T>(val.view_);
                }
            } else if constexpr (std::same_as<Type, basic_high_precision_float>) {
                if constexpr (std::same_as<T, bool>) {
                    return val.view_ != "0";
                } else {
                    return static_cast<T>(truncate_high_precision_number<long double>(val.view_));
                }
            } else {
#ifdef JSONC_NO_EXCEPTION
                std::abort();
#else
                JSONC_DETAIL_TYPE_ERROR("bad type cast");
#endif
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <typename T>
    requires std::is_convertible_v<T, std::string>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator T() const {
    if (auto* storage = std::get_if<std::string>(&storage_)) { return *storage; }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR("bad type cast");
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <is_array_like T>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator T() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return T(storage->begin(), storage->end()); }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR("bad type cast");
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <is_object_like T>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator T() const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        if constexpr (JsoncIsOrdered) {
            if constexpr (requires { typename T::mapped_type; }) {
                T result{};
                for (auto it = storage->begin(); it != storage->end(); ++it) {
                    result.emplace(it.key(), static_cast<typename T::mapped_type>(*it.value()));
                }
                return result;
            }
        }
#endif
        return T(storage->begin(), storage->end());
    }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR("bad type cast");
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <bool IsOrdered, bool AllowComments>
[[nodiscard]] inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator basic_jsonc<IsOrdered, AllowComments>() noexcept {
    return basic_jsonc<IsOrdered, AllowComments>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::string basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool global_comments
) const {
    if constexpr (JsoncAllowComments) {
        auto result = std::visit(
            [&](const auto& val) {
                return dump_typed<JsoncIsOrdered, JsoncAllowComments>(val, ensure_ascii, indent, ignore_comments, multi_line_comments_format);
            },
            storage_
        );
        if (!ignore_comments && global_comments) {
            auto before = format_comments(before_comments_, "", false, multi_line_comments_format);
            if (!before.empty()) { result = before + result; }
            auto after = format_comments(after_comments_, "", false, multi_line_comments_format);
            if (!after.empty()) {
                if (indent >= 0) { result.push_back(' '); }
                result.append(after);
            }
        }
        return result;
    } else {
        return std::visit(
            [&](const auto& val) {
                return dump_typed<JsoncIsOrdered, JsoncAllowComments>(val, ensure_ascii, indent, ignore_comments, multi_line_comments_format);
            },
            storage_
        );
    }
}

template <typename T>
constexpr bool always_false_v = false;

template <typename T, bool JsoncIsOrdered, bool JsoncAllowComments>
constexpr bool is_jsonc_type_convertible_v = [] {
    return []<std::size_t... I>(std::index_sequence<I...>) {
        return (std::same_as<std::variant_alternative_t<I, typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::type_variant>, T> || ...);
    }(std::make_index_sequence<std::variant_size_v<typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::type_variant>>{});
}();

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <typename T>
inline JSONC_RESULT(T&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::as() {
    if constexpr (is_jsonc_type_convertible_v<T, JsoncIsOrdered, JsoncAllowComments>) {
        return std::visit(
            [](auto& val) -> JSONC_RESULT(T&) {
                using Type = std::decay_t<decltype(val)>;
                if constexpr (std::same_as<Type, T>) {
                    return val;
                } else {
                    JSONC_DETAIL_TYPE_ERROR("bad type cast");
                }
            },
            storage_
        );
    } else {
        static_assert(always_false_v<T>, "Type is not any jsonc internal Type, use get<T> instead of as<T>");
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <typename T>
inline JSONC_RESULT(const T&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::as() const {
    if constexpr (is_jsonc_type_convertible_v<T, JsoncIsOrdered, JsoncAllowComments>) {
        return std::visit(
            [](const auto& val) -> JSONC_RESULT(const T&) {
                using Type = std::decay_t<decltype(val)>;
                if constexpr (std::same_as<Type, T>) {
                    return val;
                } else {
                    JSONC_DETAIL_TYPE_ERROR("bad type cast");
                }
            },
            storage_
        );
    } else {
        static_assert(always_false_v<T>, "Type is not any jsonc internal Type, use get<T> instead of as<T>");
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <typename T>
    requires std::is_arithmetic_v<T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get() const {
    return std::visit(
        [](const auto& val) -> JSONC_RESULT(T) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::is_convertible_v<Type, T>) {
                return static_cast<T>(val);
            } else if constexpr (std::same_as<Type, basic_big_integer>) {
                if constexpr (std::same_as<T, bool>) {
                    return val.view_ != "0";
                } else {
                    return truncate_high_precision_number<T>(val.view_);
                }
            } else if constexpr (std::same_as<Type, basic_high_precision_float>) {
                if constexpr (std::same_as<T, bool>) {
                    return val.view_ != "0";
                } else {
                    return static_cast<T>(truncate_high_precision_number<long double>(val.view_));
                }
            } else {
                JSONC_DETAIL_TYPE_ERROR("bad type cast");
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <typename T>
    requires std::is_convertible_v<T, std::string>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get() const {
    if (auto* storage = std::get_if<std::string>(&storage_)) { return *storage; }
    JSONC_DETAIL_TYPE_ERROR("bad type cast");
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <is_array_like T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return T(storage->begin(), storage->end()); }
    JSONC_DETAIL_TYPE_ERROR("bad type cast");
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
template <is_object_like T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get() const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return T(storage->begin(), storage->end()); }
    JSONC_DETAIL_TYPE_ERROR("bad type cast");
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_big_int_view() const {
    if (auto* storage = std::get_if<basic_big_integer>(&storage_)) { return storage->view_; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be a big integer, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_any_int_view() const {
    return std::visit(
        [&](const auto& val) -> JSONC_RESULT(std::string) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<basic_big_integer, Type>) {
                return val.view_;
            } else if constexpr (std::same_as<std::int64_t, Type> || std::same_as<std::uint64_t, Type>) {
                return std::to_string(val);
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be any integer type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_high_precision_float_view() const {
    if (auto* storage = std::get_if<basic_high_precision_float>(&storage_)) { return storage->view_; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be a high-precision float, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_any_float_view() const {
    return std::visit(
        [&](const auto& val) -> JSONC_RESULT(std::string) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<basic_high_precision_float, Type>) {
                return val.view_;
            } else if constexpr (std::same_as<long double, Type>) {
                return std::format("{}", val);
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be any floating-point type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::string) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_any_number_view() const {
    return std::visit(
        [&](const auto& val) -> JSONC_RESULT(std::string) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<basic_high_precision_float, Type> || std::same_as<basic_big_integer, Type>) {
                return val.view_;
            } else if constexpr (std::same_as<long double, Type> || std::same_as<std::int64_t, Type> || std::same_as<std::uint64_t, Type>) {
                return std::format("{}", val);
            } else {
                JSONC_DETAIL_TYPE_ERROR(std::format("Type must be any number type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator[](
    std::string_view index
) {
    if (hold(value_type::null)) { storage_.template emplace<6>(); }
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator[](
    std::string_view index
) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        auto res = storage->storage_.find(index);
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        if constexpr (JsoncIsOrdered) {
            if (res != storage->storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(*res.value()); }
        } else {
            if (res != storage->storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
        }
#else
        if (res != storage->storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
#endif
        JSONC_DETAIL_OUT_OF_RANGE(std::format("Invalid key: {}", index));
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator[](std::size_t index) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator[](
    std::size_t index
) const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::at(std::string_view index) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::at(std::string_view index, const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& default_value) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index, default_value); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::at(
    std::string_view index
) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::at(std::size_t index) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::at(
    std::size_t index
) const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::push_back(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& val) {
    if (hold(value_type::null)) { storage_.template emplace<7>(); }
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        storage->push_back(std::move(val));
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::push_back(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&& val) {
    if (hold(value_type::null)) { storage_.template emplace<7>(); }
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        storage->push_back(std::move(val));
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::front() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->front(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::front() {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->front(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::back() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->back(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::back() {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->back(); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::clear() {
    return std::visit(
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::begin() noexcept {
    return iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::end() noexcept {
    return iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::begin() const noexcept {
    return const_iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::end() const noexcept {
    return const_iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::cbegin() const noexcept {
    return const_iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::cend() const noexcept {
    return const_iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::reverse_iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::rbegin() noexcept {
    return reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::reverse_iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::rend() noexcept {
    return reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::rbegin() const noexcept {
    return const_reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::rend() const noexcept {
    return const_reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::crbegin() const noexcept {
    return const_reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::crend() const noexcept {
    return const_reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::merge_patch(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other, bool merge_list) {
    if (is_object() && other.is_object()) {
#ifdef JSONC_USE_EXPECTED
        as<basic_object>()->get().merge_patch(other.as<basic_object>()->get(), merge_list);
#else
        as<basic_object>().merge_patch(other.as<basic_object>(), merge_list);
#endif
    } else if (is_array() && other.is_array() && merge_list) {
#ifdef JSONC_USE_EXPECTED
        as<basic_array>()->get().merge_patch(other.as<basic_array>()->get());
#else
        as<basic_array>().merge_patch(other.as<basic_array>());
#endif
    } else {
        operator=(other);
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::merge_comments(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other)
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::move_comments_to_before()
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

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::operator==(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments>& other) const {
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::has_before_comments() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_.size() != 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::has_after_comments() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_.size() != 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::before_comments() noexcept
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline const std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::before_comments() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::after_comments() noexcept
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline const std::vector<std::string>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::after_comments() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::vector<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_before_comments() const
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::vector<std::string> basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_after_comments() const
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::set_before_comments(const std::vector<std::string>& comments)
    requires(JsoncAllowComments)
{
    before_comments_ = comments;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::set_after_comments(const std::vector<std::string>& comments)
    requires(JsoncAllowComments)
{
    after_comments_ = comments;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::add_before_comment(std::string_view comment)
    requires(JsoncAllowComments)
{
    auto parsed = split_comments(comment);
    before_comments_.insert(before_comments_.end(), parsed.begin(), parsed.end());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::add_after_comment(std::string_view comment)
    requires(JsoncAllowComments)
{
    auto parsed = split_comments(comment);
    after_comments_.insert(after_comments_.end(), parsed.begin(), parsed.end());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::clear_before_comments()
    requires(JsoncAllowComments)
{
    before_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::clear_after_comments()
    requires(JsoncAllowComments)
{
    after_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::remove_before_comment(std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (comment_index < before_comments_.size()) {
        before_comments_.erase(before_comments_.begin() + static_cast<decltype(before_comments_)::difference_type>(comment_index));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::remove_after_comment(std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (comment_index < after_comments_.size()) {
        after_comments_.erase(after_comments_.begin() + static_cast<decltype(after_comments_)::difference_type>(comment_index));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::before_comments_size() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::after_comments_size() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::has_key_before_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->has_key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::has_key_after_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->has_key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(const std::vector<std::string>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::key_after_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_key_before_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::vector<std::string>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_key_after_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    std::string
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_key_before_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_before_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    std::string
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::get_key_after_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_after_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::set_key_before_comments(std::string_view index, const std::vector<std::string>& comments)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->set_key_before_comments(index, comments); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::set_key_after_comments(std::string_view index, const std::vector<std::string>& comments)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->set_key_after_comments(index, comments); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::add_key_before_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->add_key_before_comment(index, comment); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::add_key_after_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->add_key_after_comment(index, comment); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::clear_key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        storage->clear_key_before_comments(index);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::clear_key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        storage->clear_key_after_comments(index);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::remove_key_before_comment(std::string_view index, std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->remove_key_before_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::remove_key_after_comment(std::string_view index, std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->remove_key_after_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::size_t) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::key_before_comments_size(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments_size(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_RESULT(std::size_t) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::key_after_comments_size(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments_size(index); }
    JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
}

inline bool is_int(std::string_view view) {
    if (view.starts_with('-') || view.starts_with('+')) { view.remove_prefix(1); }
    return std::ranges::all_of(view, [](unsigned char c) { return std::isdigit(c); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::from_any_int(std::string_view view) noexcept {
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (is_int && view.empty()) {
        if (is_negative) {
            std::int64_t res{};
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) { return basic_big_integer(num_str); }
            return res;
        } else {
            std::uint64_t res{};
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) { return basic_big_integer(num_str); }
            return res;
        }
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::from_any_float(std::string_view view, bool float_keep_precision) noexcept {
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (!is_int && view.empty()) {
        long double res{};
        if (!parse_float_compat(num_str, res)) { return basic_high_precision_float(num_str); }
        if (float_keep_precision && !is_scientific && std::format("{}", res) != num_str) { return basic_high_precision_float(num_str); }
        return res;
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::from_any_number(std::string_view view, bool float_keep_precision) noexcept {
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (view.empty()) {
        if (is_int) {
            if (is_negative) {
                std::int64_t res{};
                auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
                if (ec != std::errc() || ptr != num_str.data() + num_str.size()) { return basic_big_integer(num_str); }
                return res;
            } else {
                std::uint64_t res{};
                auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
                if (ec != std::errc() || ptr != num_str.data() + num_str.size()) { return basic_big_integer(num_str); }
                return res;
            }
        } else {
            long double res{};
            if (!parse_float_compat(num_str, res)) { return basic_high_precision_float(num_str); }
            if (float_keep_precision && !is_scientific && std::format("{}", res) != num_str) { return basic_high_precision_float(num_str); }
            return res;
        }
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments>
inline JSONC_PARSE_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments>::parse(
    std::string_view content,
    bool             allow_trailing_comma,
    bool             ignore_comments,
    bool             float_keep_precision
) {
    return detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments>(content, allow_trailing_comma, ignore_comments, float_keep_precision);
}

} // namespace sculk::jsonc::inline abi_v2_0_0::detail