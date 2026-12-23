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

template <typename T, typename Json, typename Allocator>
auto diagnostic_type_name(const Allocator& alloc) {
    if constexpr (std::same_as<T, std::monostate>) {
        return diagnostic_format(alloc, "null");
    } else if constexpr (std::same_as<T, bool>) {
        return diagnostic_format(alloc, "boolean");
    } else if constexpr (std::is_integral_v<T>) {
        return diagnostic_format(alloc, "{} {}-bit integer", std::is_signed_v<T> ? "signed" : "unsigned", sizeof(T) * CHAR_BIT);
    } else if constexpr (std::is_floating_point_v<T>) {
        return diagnostic_format(alloc, "{}-bit floating point", sizeof(T) * CHAR_BIT);
    } else if constexpr (std::same_as<T, typename Json::big_integer_type>) {
        return diagnostic_format(alloc, "big integer");
    } else if constexpr (std::same_as<T, typename Json::high_precision_float_type>) {
        return diagnostic_format(alloc, "high-precision float");
    } else if constexpr (std::is_convertible_v<T, std::string_view>) {
        return diagnostic_format(alloc, "string");
    } else if constexpr (std::same_as<T, typename Json::object_type> || is_object_like<T>) {
        return diagnostic_format(alloc, "object");
    } else {
        return diagnostic_format(alloc, "array");
    }
}

template <typename T, typename Json, typename Allocator>
auto diagnostic_conversion_error(std::string_view operation, std::string_view actual, const Allocator& alloc) {
    const auto expected = diagnostic_type_name<T, Json>(alloc);
    return diagnostic_format(alloc, "{}: expected {}; actual type is {}", operation, std::string_view(expected), actual);
}

template <typename Comments>
inline void append_comment_lines(Comments& comments, std::string_view text) {
    bool skip_empty = comments.empty();
    for (;;) {
        const auto pos  = text.find('\n');
        const auto line = text.substr(0, pos);
        if (!skip_empty || !line.empty()) {
            if (line.empty()) {
                comments.emplace_back();
            } else {
                comments.emplace_back(line.data(), line.size());
            }
            skip_empty = false;
        }
        if (pos == std::string_view::npos) { break; }
        text.remove_prefix(pos + 1);
    }
}

template <typename Comments>
inline void assign_comment_lines(Comments& target, const Comments& source) {
    if (std::addressof(target) == std::addressof(source)) { return; }
    target.clear();
    target.reserve(source.size());
    for (const auto& line : source) { target.emplace_back(line.data(), line.size()); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::basic_object(
    std::initializer_list<std::pair<std::string, basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>>> val
) {
    for (const auto& [k, v] : val) { storage_.try_emplace(k, v); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::operator[](std::string_view index) {
    return storage_.try_emplace(index).first->second;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::operator[](std::string_view index) const {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    JSONC_DETAIL_KEY_ERROR(
        diagnostic_format(get_allocator(), "object key {} was not found", std::string_view(diagnostic_quote(index, get_allocator())))
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::at(std::string_view index) {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    JSONC_DETAIL_KEY_ERROR(
        diagnostic_format(get_allocator(), "object key {} was not found", std::string_view(diagnostic_quote(index, get_allocator())))
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::at(std::string_view index) const {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
    JSONC_DETAIL_KEY_ERROR(
        diagnostic_format(get_allocator(), "object key {} was not found", std::string_view(diagnostic_quote(index, get_allocator())))
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::at(
    std::string_view                                                  index,
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& default_value
) {
    auto res = storage_.find(index);
    if (res != storage_.end()) { return res->second; }
    return storage_.try_emplace(index, default_value).first->second;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::contains(std::string_view index) const noexcept {
    return storage_.contains(index);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::contains(std::string_view index, value_type type) const noexcept {
    auto result = storage_.find(index);
    if (result != storage_.end()) { return result->second.type() == type; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::size() const noexcept {
    return storage_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::empty() const noexcept {
    return storage_.empty();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::erase(std::string_view index) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::clear() noexcept {
    storage_.clear();
    if constexpr (JsoncAllowComments) { key_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_SERIALIZATION_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, false, Allocator>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments,
        get_allocator()
    );
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::optional<allocator_string_t<Allocator>> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::try_dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, true, Allocator>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments,
        get_allocator()
    );
}
#endif

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::validate_ascii() const noexcept {
    return std::all_of(begin(), end(), [](const auto& entry) { return valid_utf8(entry.first) && entry.second.validate_ascii(); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline const typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::string_type&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_index(std::size_t index) const noexcept {
    return storage_.key_index(index);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::has_key_before_comments(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return !res->second.before_comments_.empty(); }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::has_key_after_comments(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return !res->second.after_comments_.empty(); }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline json_comment_list_t<Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return res->second.before_comments_;
    } else {
        return key_comments_for(index).before_comments_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const json_comment_list_t<Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_before_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_; }
    JSONC_DETAIL_KEY_ERROR(diagnostic_format(
        get_allocator(),
        "no before-comment record exists for object key {}",
        std::string_view(diagnostic_quote(index, get_allocator()))
    ));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline json_comment_list_t<Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return res->second.after_comments_;
    } else {
        return key_comments_for(index).after_comments_;
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const json_comment_list_t<Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_after_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_; }
    JSONC_DETAIL_KEY_ERROR(diagnostic_format(
        get_allocator(),
        "no after-comment record exists for object key {}",
        std::string_view(diagnostic_quote(index, get_allocator()))
    ));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(json_comment_list_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::get_key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return json_comment_list_t<Allocator>(res->second.before_comments_, nested_allocator_t<Allocator, string_type>(get_allocator()));
    }
    JSONC_DETAIL_KEY_ERROR(diagnostic_format(
        get_allocator(),
        "no before-comment record exists for object key {}",
        std::string_view(diagnostic_quote(index, get_allocator()))
    ));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(json_comment_list_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::get_key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        return json_comment_list_t<Allocator>(res->second.after_comments_, nested_allocator_t<Allocator, string_type>(get_allocator()));
    }
    JSONC_DETAIL_KEY_ERROR(diagnostic_format(
        get_allocator(),
        "no after-comment record exists for object key {}",
        std::string_view(diagnostic_quote(index, get_allocator()))
    ));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::get_key_before_comment(
    std::string_view index,
    std::size_t      comment_index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.before_comments_.size()) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): size was checked above; avoid repeating the check.
            return string_type(res->second.before_comments_[comment_index], rebind_allocator_t<Allocator, char>(get_allocator()));
        }
        JSONC_DETAIL_OUT_OF_RANGE(diagnostic_format(
            get_allocator(),
            "before-comment index {} is out of range for object key {} (count: {})",
            comment_index,
            std::string_view(diagnostic_quote(index, get_allocator())),
            res->second.before_comments_.size()
        ));
    }
    JSONC_DETAIL_KEY_ERROR(diagnostic_format(
        get_allocator(),
        "no before-comment record exists for object key {}",
        std::string_view(diagnostic_quote(index, get_allocator()))
    ));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::get_key_after_comment(
    std::string_view index,
    std::size_t      comment_index
) const
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) {
        if (comment_index < res->second.after_comments_.size()) {
            return string_type(res->second.after_comments_[comment_index], rebind_allocator_t<Allocator, char>(get_allocator()));
        }
        JSONC_DETAIL_OUT_OF_RANGE(diagnostic_format(
            get_allocator(),
            "after-comment index {} is out of range for object key {} (count: {})",
            comment_index,
            std::string_view(diagnostic_quote(index, get_allocator())),
            res->second.after_comments_.size()
        ));
    }
    JSONC_DETAIL_KEY_ERROR(diagnostic_format(
        get_allocator(),
        "no after-comment record exists for object key {}",
        std::string_view(diagnostic_quote(index, get_allocator()))
    ));
}


template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::set_key_before_comments(
    std::string_view                      index,
    const json_comment_list_t<Allocator>& comments
)
    requires(JsoncAllowComments)
{
    if (!contains(index)) { return false; }
    auto& target = key_comments_for(index).before_comments_;
    assign_comment_lines(target, comments);
    trim_comment_edges(target);
    return true;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::set_key_after_comments(
    std::string_view                      index,
    const json_comment_list_t<Allocator>& comments
)
    requires(JsoncAllowComments)
{
    if (!contains(index)) { return false; }
    auto& target = key_comments_for(index).after_comments_;
    assign_comment_lines(target, comments);
    trim_comment_edges(target);
    return true;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::add_key_before_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            append_comment_lines(res->second.before_comments_, comment);
        } else {
            auto& comments = key_comments_for(index).before_comments_;
            append_comment_lines(comments, comment);
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::add_key_after_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (contains(index)) {
        auto res = key_comments_.find(index);
        if (res != key_comments_.end()) {
            append_comment_lines(res->second.after_comments_, comment);
        } else {
            auto& comments = key_comments_for(index).after_comments_;
            append_comment_lines(comments, comment);
        }
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::clear_key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { res->second.before_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::clear_key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { res->second.after_comments_.clear(); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::remove_key_before_comment(std::string_view index, std::size_t comment_index)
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::remove_key_after_comment(std::string_view index, std::size_t comment_index)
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::size_t
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_before_comments_size(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.before_comments_.size(); }
    return 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::size_t
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::key_after_comments_size(std::string_view index) const noexcept
    requires(JsoncAllowComments)
{
    auto res = key_comments_.find(index);
    if (res != key_comments_.end()) { return res->second.after_comments_.size(); }
    return 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::cbegin() const noexcept {
    return storage_.cbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::cend() const noexcept {
    return storage_.cend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::entry_begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::entry_end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::entry_begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_entry_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::entry_end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::rbegin() noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::rend() noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::rbegin() const noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::rend() const noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::crbegin() const noexcept {
    return storage_.crbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::crend() const noexcept {
    return storage_.crend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::deep_merge(const basic_object& other, bool merge_list) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the source may alias the destination.
    const basic_object source(other);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    for (const auto& [key, val] : source) { operator[](key).deep_merge_impl(val, merge_list); }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::deep_merge(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& other,
    bool                                                              merge_list
) {
    if (auto* rhs = std::get_if<basic_object>(&other.storage_)) {
        deep_merge(*rhs, merge_list);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", other.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::merge_patch(const basic_object& patch) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::merge_patch(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& patch
) {
    if (auto* rhs = std::get_if<basic_object>(&patch.storage_)) {
        merge_patch(*rhs);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", patch.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::merge_comments(const basic_object& other)
    requires(JsoncAllowComments)
{
    for (const auto& [key, val] : other) {
        if (contains(key)) {
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): contains confirms the object key.
            operator[](key).merge_comments(val);
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        }
        if (contains(key)) {
            const auto source = other.key_comments_.find(key);
            if (source != other.key_comments_.end() && (!source->second.before_comments_.empty() || !source->second.after_comments_.empty())) {
                auto  before = copy_comments(source->second.before_comments_, get_allocator());
                auto  after  = copy_comments(source->second.after_comments_, get_allocator());
                auto& target = key_comments_for(key);
                if (!before.empty()) {
                    assign_comment_lines(target.before_comments_, before);
                    trim_comment_edges(target.before_comments_);
                }
                if (!after.empty()) {
                    assign_comment_lines(target.after_comments_, after);
                    trim_comment_edges(target.after_comments_);
                }
            }
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::move_comments_to_before()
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::operator==(const basic_object& other) const {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_object::operator==(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& other
) const {
    if (auto* rhs = std::get_if<basic_object>(&other.storage_)) { return *this == *rhs; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::basic_array(
    std::initializer_list<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>> val
)
: storage_(val) {}


template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::operator[](std::size_t index) noexcept {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): unchecked indexing is this operator's documented precondition.
    return storage_[index];
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::operator[](std::size_t index) const noexcept {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): unchecked indexing is this operator's documented precondition.
    return JSONC_DETAIL_MAKE_RESULT(storage_[index]);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::at(std::size_t index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
    if (index < storage_.size()) { return JSONC_DETAIL_MAKE_RESULT(storage_[index]); }
    JSONC_DETAIL_OUT_OF_RANGE(diagnostic_format(get_allocator(), "array index {} is out of range (size: {})", index, storage_.size()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::at(std::size_t index) const {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
    if (index < storage_.size()) { return JSONC_DETAIL_MAKE_RESULT(storage_[index]); }
    JSONC_DETAIL_OUT_OF_RANGE(diagnostic_format(get_allocator(), "array index {} is out of range (size: {})", index, storage_.size()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::size() const noexcept {
    return storage_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::empty() const noexcept {
    return storage_.empty();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::clear() noexcept {
    storage_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::erase(std::size_t where) {
    if (where < storage_.size()) {
        storage_.erase(storage_.begin() + static_cast<decltype(storage_)::difference_type>(where));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::erase(std::size_t first, std::size_t last) {
    if (first < last && last < storage_.size()) {
        storage_.erase(
            storage_.begin() + static_cast<decltype(storage_)::difference_type>(first),
            storage_.begin() + static_cast<decltype(storage_)::difference_type>(last)
        );
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::erase(const_iterator where) {
    return storage_.erase(where);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::erase(const_iterator first, const_iterator last) {
    return storage_.erase(first, last);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::push_back(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& val
) {
    storage_.push_back(val);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::push_back(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&& val) {
    storage_.push_back(std::move(val));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <typename... Args>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::emplace_back(Args&&... args) {
    return storage_.emplace_back(std::forward<Args>(args)...);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::front() const noexcept {
    return storage_.front();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::front() noexcept {
    return storage_.front();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::back() const noexcept {
    return storage_.back();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::back() noexcept {
    return storage_.back();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_SERIALIZATION_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, false, Allocator>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments,
        get_allocator()
    );
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::optional<allocator_string_t<Allocator>> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::try_dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool sanitize_block_comments
) const {
    return dump_typed<JsoncIsOrdered, JsoncAllowComments, true, Allocator>(
        *this,
        ensure_ascii,
        indent,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments,
        get_allocator()
    );
}
#endif

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::validate_ascii() const noexcept {
    return std::all_of(begin(), end(), [](const auto& value) { return value.validate_ascii(); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::begin() noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::end() noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::begin() const noexcept {
    return storage_.begin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::end() const noexcept {
    return storage_.end();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::cbegin() const noexcept {
    return storage_.cbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::cend() const noexcept {
    return storage_.cend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::rbegin() noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::rend() noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::rbegin() const noexcept {
    return storage_.rbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::rend() const noexcept {
    return storage_.rend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::crbegin() const noexcept {
    return storage_.crbegin();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::crend() const noexcept {
    return storage_.crend();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::deep_merge(const basic_array& other) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::deep_merge(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& other
) {
    if (auto* rhs = std::get_if<basic_array>(&other.storage_)) {
        deep_merge(*rhs);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", other.type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::merge_comments(const basic_array& other)
    requires(JsoncAllowComments)
{
    if (other.empty()) { return; }
    for (const auto& val : other.storage_) {
        for (auto& tag : storage_) {
            if (tag == val) {
                auto before = val.get_before_comments();
                auto after  = val.get_after_comments();
                assign_comment_lines(tag.before_comments(), before);
                assign_comment_lines(tag.after_comments(), after);
                trim_comment_edges(tag.before_comments());
                trim_comment_edges(tag.after_comments());
                break;
            }
        }
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::move_comments_to_before()
    requires(JsoncAllowComments)
{
    for (auto& val : *this) {
        val.before_comments_.insert(val.before_comments_.end(), val.after_comments_.begin(), val.after_comments_.end());
        val.after_comments_.clear();
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::operator==(const basic_array& other) const {
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::basic_array::operator==(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& other
) const {
    if (auto* rhs = std::get_if<basic_array>(&other.storage_)) { return storage_ == rhs->storage_; }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr value_type basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::type() const noexcept {
    return static_cast<value_type>(storage_.index());
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr std::string_view basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::type_name() const noexcept {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::hold(value_type value_type) const noexcept {
    return type() == value_type;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_null() const noexcept {
    return hold(value_type::null);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_boolean() const noexcept {
    return hold(value_type::boolean);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_signed() const noexcept {
    return hold(value_type::number_integer_signed);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_unsigned() const noexcept {
    return hold(value_type::number_integer_unsigned);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_normal_integer() const noexcept {
    return is_number_signed() || is_number_unsigned();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_big_inteager() const noexcept {
    return hold(value_type::number_big_integer);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_integer() const noexcept {
    return is_number_normal_integer() || is_number_big_inteager();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_normal_float() const noexcept {
    return hold(value_type::number_floating_point);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_high_precision_float() const noexcept {
    return hold(value_type::number_high_precision_float);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number_float() const noexcept {
    return is_number_normal_float() || is_number_high_precision_float();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_normal_number() const noexcept {
    return is_number_normal_float() || is_number_normal_integer();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_high_precision_number() const noexcept {
    return is_number_high_precision_float() || is_number_big_inteager();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_number() const noexcept {
    return is_normal_number() || is_high_precision_number();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_string() const noexcept {
    return hold(value_type::string);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_object() const noexcept {
    return hold(value_type::object);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_array() const noexcept {
    return hold(value_type::array);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_primitive() const noexcept {
    return is_null() || is_string() || is_number();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::is_structured() const noexcept {
    return is_array() || is_object();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::size() const {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::contains(std::string_view index) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->contains(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::contains(std::string_view index, value_type type) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->contains(index, type); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::empty() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(bool) {
            using T = std::decay_t<decltype(val)>;
            if constexpr (std::is_same_v<T, basic_object> || std::is_same_v<T, basic_array>) {
                return val.empty();
            } else {
                JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object or array, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::erase(std::string_view index) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->erase(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::erase(std::size_t where) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->erase(where); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::erase(std::size_t first, std::size_t last) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->erase(first, last); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

// Decimal order and significand comparisons retain every input digit. In particular,
// rounding a textual boundary through long double before checking it is not safe.
template <typename Allocator>
struct numeric_decimal {
    allocator_string_t<Allocator> digits;
    std::int64_t                  order    = 0;
    bool                          negative = false;

    explicit numeric_decimal(std::string_view text, const Allocator& alloc) : digits(rebind_allocator_t<Allocator, char>(alloc)) {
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

template <typename Allocator>
inline int compare_numeric_magnitude(const numeric_decimal<Allocator>& lhs, const numeric_decimal<Allocator>& rhs) {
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

template <typename T, typename Allocator>
allocator_string_t<Allocator> numeric_integer_text(T value, const Allocator& alloc) {
    char       buffer[std::numeric_limits<T>::digits10 + 4]{};
    const auto result = std::to_chars(std::begin(buffer), std::end(buffer), value);
    return allocator_string_t<Allocator>(buffer, result.ptr, rebind_allocator_t<Allocator, char>(alloc));
}

template <typename T, typename Allocator>
numeric_decimal<Allocator> numeric_float_max(const Allocator& alloc) {
    return [&] {
        // max = (radix^digits - 1) * radix^(max_exponent - digits).
        allocator_string_t<Allocator> digits{"1", rebind_allocator_t<Allocator, char>(alloc)};
        const auto                    multiply = [&] {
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
        return numeric_decimal<Allocator>(digits, alloc);
    }();
}

template <typename T, typename Allocator>
JSONC_RESULT(T) checked_numeric_text(std::string_view text, const Allocator& alloc) {
    const auto get_allocator = [&] { return alloc; };
    (void)get_allocator;
    const numeric_decimal<Allocator> number(text, alloc);
    if constexpr (std::same_as<T, bool>) {
        return !number.digits.empty();
    } else if constexpr (std::is_integral_v<T>) {
        const numeric_decimal<Allocator> bound(
            numeric_integer_text(number.negative && std::is_signed_v<T> ? std::numeric_limits<T>::lowest() : std::numeric_limits<T>::max(), alloc),
            alloc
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
        const auto exceeds_max = [&] {
            if constexpr (is_standard_allocator<Allocator>) {
                static const auto bound = numeric_float_max<T>(Allocator{});
                return compare_numeric_magnitude(number, bound) > 0;
            } else {
                return compare_numeric_magnitude(number, numeric_float_max<T>(alloc)) > 0;
            }
        };
        if (exceeds_max()) { JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: value is outside the destination floating-point range"); }
        T value{};
        if constexpr (has_float_from_chars<T>) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (result.ec == std::errc{} && result.ptr == text.data() + text.size()) { return value; }
            if (result.ec == std::errc::result_out_of_range) { return number.negative ? -T{0} : T{0}; }
        } else {
#if defined(__APPLE__)
            if (parse_float_c_locale(text, value, true, alloc)) { return value; }
#else
            static_assert(has_float_from_chars<T>, "Floating-point std::from_chars is required on this platform");
#endif
        }
        JSONC_DETAIL_OUT_OF_RANGE("numeric conversion: floating-point text cannot be converted");
    }
}

template <typename T, typename Source, typename Allocator>
constexpr JSONC_RESULT(T) checked_numeric_value(Source value, const Allocator& alloc) {
    const auto get_allocator = [&] { return alloc; };
    (void)get_allocator;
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

template <typename T, typename Json, typename Storage, typename Allocator>
constexpr JSONC_RESULT(T) checked_numeric_storage(const Storage& storage, const Allocator& alloc) {
    const auto get_allocator = [&] { return alloc; };
    (void)get_allocator;
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(T) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::is_arithmetic_v<Type>) {
                return checked_numeric_value<T>(val, alloc);
            } else if constexpr (
                std::same_as<Type, typename Json::big_integer_type> || std::same_as<Type, typename Json::high_precision_float_type>
            ) {
                return checked_numeric_text<T>(val.text(), alloc);
            } else {
                JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, Json>(
                    "get<T>() conversion",
                    std::string_view(diagnostic_type_name<Type, Json>(get_allocator())),
                    get_allocator()
                )));
            }
        },
        storage
    );
}

#ifndef JSONC_USE_EXPECTED
template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <typename T>
    requires std::is_arithmetic_v<T>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator T() const {
    return checked_numeric_storage<T, basic_jsonc>(storage_, allocator_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator string_type() const {
    if (auto* storage = std::get_if<string_type>(&storage_)) { return string_type(*storage, rebind_allocator_t<Allocator, char>(allocator_)); }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<string_type, basic_jsonc>("string conversion", type_name(), get_allocator())));
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <is_array_like T>
    requires(!is_basic_jsonc_specialization<T>)
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator T() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return T(storage->begin(), storage->end()); }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("array conversion", type_name(), get_allocator())));
#endif
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <is_object_like T>
    requires(!is_basic_jsonc_specialization<T>)
inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator T() const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return T(storage->begin(), storage->end()); }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("object conversion", type_name(), get_allocator())));
#endif
}
#endif // JSONC_USE_EXPECTED

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <bool IsOrdered, bool AllowComments>
[[nodiscard]] inline constexpr basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator basic_jsonc<IsOrdered, AllowComments>() const {
    return basic_jsonc<IsOrdered, AllowComments>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_SERIALIZATION_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::dump(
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
                return dump_typed<JsoncIsOrdered, JsoncAllowComments, false, Allocator>(
                    val,
                    ensure_ascii,
                    indent,
                    ignore_comments,
                    multi_line_comments_format,
                    sanitize_block_comments,
                    allocator_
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
            auto before = format_comments(
                before_comments_,
                "",
                false,
                multi_line_comments_format,
                sanitize_block_comments,
                "global before comment",
                allocator_
            );
            auto after =
                format_comments(after_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global after comment", allocator_);
#ifdef JSONC_USE_EXPECTED
            if (!before) { return before; }
            if (!after) { return after; }
            const auto& before_text = *before;
            const auto& after_text  = *after;
#else
            const auto& before_text = before;
            const auto& after_text  = after;
#endif
            if (!before_text.empty()) { text.insert(0, before_text); }
            if (!after_text.empty()) {
                if (indent >= 0) { text.push_back(' '); }
                text.append(after_text);
            }
        }
        return result;
    } else {
        return visit_valid_storage(
            [&](const auto& val) {
                return dump_typed<JsoncIsOrdered, JsoncAllowComments, false, Allocator>(
                    val,
                    ensure_ascii,
                    indent,
                    ignore_comments,
                    multi_line_comments_format,
                    sanitize_block_comments,
                    allocator_
                );
            },
            storage_
        );
    }
}

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::optional<allocator_string_t<Allocator>> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::try_dump(
    int  indent,
    bool ensure_ascii,
    bool ignore_comments,
    bool multi_line_comments_format,
    bool global_comments,
    bool sanitize_block_comments
) const {
    auto result = visit_valid_storage(
        [&](const auto& val) {
            return dump_typed<JsoncIsOrdered, JsoncAllowComments, true, Allocator>(
                val,
                ensure_ascii,
                indent,
                ignore_comments,
                multi_line_comments_format,
                sanitize_block_comments,
                allocator_
            );
        },
        storage_
    );
    if (!result) { return std::nullopt; }

    if constexpr (JsoncAllowComments) {
        if (!ignore_comments && global_comments) {
            auto before = format_comments<
                true>(before_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global before comment", allocator_);
            auto after = format_comments<
                true>(after_comments_, "", false, multi_line_comments_format, sanitize_block_comments, "global after comment", allocator_);
            if (!before || !after) { return std::nullopt; }
            if (!before->empty()) { result->insert(0, *before); }
            if (!after->empty()) {
                if (indent >= 0) { result->push_back(' '); }
                result->append(*after);
            }
        }
    }

    return result;
}
#endif

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::validate_ascii() const noexcept {
    if (storage_.valueless_by_exception()) { return false; }
    return std::visit(
        [](const auto& value) {
            using T = std::remove_cvref_t<decltype(value)>;
            if constexpr (std::is_same_v<T, string_type>) {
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

template <typename T, bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
constexpr bool is_jsonc_type_convertible_v = [] {
    return []<std::size_t... I>(std::index_sequence<I...>) {
        return (
            std::same_as<std::variant_alternative_t<I, typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::type_variant>, T> || ...
        );
    }(std::make_index_sequence<std::variant_size_v<typename basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::type_variant>>{});
}();

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <typename T>
inline JSONC_RESULT(T&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::as() {
    if constexpr (is_jsonc_type_convertible_v<T, JsoncIsOrdered, JsoncAllowComments, Allocator>) {
        return visit_valid_storage(
            [this](auto& val) -> JSONC_RESULT(T&) {
                using Type = std::decay_t<decltype(val)>;
                if constexpr (std::same_as<Type, T>) {
                    return val;
                } else {
                    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>(
                        "as<T>() exact access",
                        std::string_view(diagnostic_type_name<Type, basic_jsonc>(get_allocator())),
                        get_allocator()
                    )));
                }
            },
            storage_
        );
    } else {
        static_assert(always_false_v<T>, "Type is not any jsonc internal Type, use get<T> instead of as<T>");
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <typename T>
inline JSONC_RESULT(const T&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::as() const {
    if constexpr (is_jsonc_type_convertible_v<T, JsoncIsOrdered, JsoncAllowComments, Allocator>) {
        return visit_valid_storage(
            [this](const auto& val) -> JSONC_RESULT(const T&) {
                using Type = std::decay_t<decltype(val)>;
                if constexpr (std::same_as<Type, T>) {
                    return val;
                } else {
                    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>(
                        "as<T>() exact access",
                        std::string_view(diagnostic_type_name<Type, basic_jsonc>(get_allocator())),
                        get_allocator()
                    )));
                }
            },
            storage_
        );
    } else {
        static_assert(always_false_v<T>, "Type is not any jsonc internal Type, use get<T> instead of as<T>");
    }
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <typename T>
    requires std::is_arithmetic_v<T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get() const {
    return checked_numeric_storage<T, basic_jsonc>(storage_, allocator_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <typename T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get() const
    requires std::same_as<T, string_type>
{
    if (auto* storage = std::get_if<string_type>(&storage_)) { return string_type(*storage, rebind_allocator_t<Allocator, char>(allocator_)); }
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("get<T>() conversion", type_name(), get_allocator())));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <is_array_like T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get() const {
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
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("get<T>() conversion", type_name(), get_allocator())));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
template <is_object_like T>
inline JSONC_RESULT(T) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get() const {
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
    JSONC_DETAIL_TYPE_ERROR((diagnostic_conversion_error<T, basic_jsonc>("get<T>() conversion", type_name(), get_allocator())));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(std::string_view) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_big_int_view() const {
    if (auto* storage = std::get_if<big_integer_type>(&storage_)) { return storage->text(); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be a big integer, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_any_int_string() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(string_type) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<big_integer_type, Type>) {
                return string_type(val.text(), rebind_allocator_t<Allocator, char>(allocator_));
            } else if constexpr (std::same_as<std::int64_t, Type> || std::same_as<std::uint64_t, Type>) {
                string_type result{rebind_allocator_t<Allocator, char>(allocator_)};
                std::format_to(std::back_inserter(result), "{}", val);
                return result;
            } else {
                JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be any integer type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(std::string_view) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_high_precision_float_view() const {
    if (auto* storage = std::get_if<high_precision_float_type>(&storage_)) { return storage->text(); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be a high-precision float, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_any_float_string() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(string_type) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<high_precision_float_type, Type>) {
                return string_type(val.text(), rebind_allocator_t<Allocator, char>(allocator_));
            } else if constexpr (std::same_as<long double, Type>) {
                string_type result{rebind_allocator_t<Allocator, char>(allocator_)};
                std::format_to(std::back_inserter(result), "{}", val);
                return result;
            } else {
                JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be any floating-point type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(allocator_string_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_any_number_string() const {
    return visit_valid_storage(
        [&](const auto& val) -> JSONC_RESULT(string_type) {
            using Type = std::decay_t<decltype(val)>;
            if constexpr (std::same_as<high_precision_float_type, Type> || std::same_as<big_integer_type, Type>) {
                return string_type(val.text(), rebind_allocator_t<Allocator, char>(allocator_));
            } else if constexpr (std::same_as<long double, Type> || std::same_as<std::int64_t, Type> || std::same_as<std::uint64_t, Type>) {
                string_type result{rebind_allocator_t<Allocator, char>(allocator_)};
                std::format_to(std::back_inserter(result), "{}", val);
                return result;
            } else {
                JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be any number type, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator[](std::string_view index) {
    if (hold(value_type::null)) { emplace(value_type::object); }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator[](std::string_view index) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        auto res = storage->storage_.find(index);
        if (res != storage->storage_.end()) { return JSONC_DETAIL_MAKE_RESULT(res->second); }
        JSONC_DETAIL_OUT_OF_RANGE(
            diagnostic_format(get_allocator(), "object key {} was not found", std::string_view(diagnostic_quote(index, get_allocator())))
        );
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator[](std::size_t index) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): operator[] intentionally keeps unchecked indexing semantics.
        return (*storage)[index];
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator[](std::size_t index) const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return (*storage)[index]; }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::at(
    std::string_view index
) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::at(
    std::string_view                                                  index,
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& default_value
) {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index, default_value); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::at(
    std::string_view index
) const {
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::at(
    std::size_t index
) {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::at(
    std::size_t index
) const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->at(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::push_back(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& val
) {
    if (hold(value_type::null)) { emplace(value_type::array); }
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        storage->push_back(std::move(val));
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::push_back(
    basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&& val
) {
    if (hold(value_type::null)) { emplace(value_type::array); }
    if (auto* storage = std::get_if<basic_array>(&storage_)) {
        storage->push_back(std::move(val));
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::front() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->front(); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::front() {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->front(); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::back() const {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->back(); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::back() {
    if (auto* storage = std::get_if<basic_array>(&storage_)) { return storage->back(); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::clear() {
    return visit_valid_storage(
        [&](auto& val) -> JSONC_RESULT(void) {
            using T = std::decay_t<decltype(val)>;
            if constexpr (std::is_same_v<T, basic_object> || std::is_same_v<T, basic_array>) {
                val.clear();
                return JSONC_DETAIL_MAKE_VOID_RESULT();
            } else {
                JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an array or object, but is {}", type_name()));
            }
        },
        storage_
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::begin() {
    return iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::iterator basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::end() {
    return iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::begin() const {
    return const_iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::end() const {
    return const_iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::cbegin() const {
    return const_iterator::template make_begin<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::cend() const {
    return const_iterator::template make_end<false>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::rbegin() {
    return reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::rend() {
    return reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::rbegin() const {
    return const_reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::rend() const {
    return const_reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::crbegin() const {
    return const_reverse_iterator::template make_begin<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::const_reverse_iterator
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::crend() const {
    return const_reverse_iterator::template make_end<true>(*this);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::deep_merge(const basic_jsonc& other, bool merge_list) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the source may alias the destination.
    const basic_jsonc source(other);
    deep_merge_impl(source, merge_list);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::deep_merge_impl(const basic_jsonc& other, bool merge_list) {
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::merge_patch(const basic_jsonc& patch) {
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): the patch may alias the destination.
    const basic_jsonc source(patch);
    merge_patch_impl(source);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::merge_patch_impl(const basic_jsonc& patch) {
    const auto* source = std::get_if<basic_object>(&patch.storage_);
    if (!source) {
        operator=(patch);
        return;
    }
    if (!is_object()) { emplace(value_type::object); }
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::merge_comments(const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& other)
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
    auto before = other.get_before_comments();
    auto after  = other.get_after_comments();
    assign_comment_lines(before_comments_, before);
    assign_comment_lines(after_comments_, after);
    trim_comment_edges(before_comments_);
    trim_comment_edges(after_comments_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::move_comments_to_before()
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

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::operator==(
    const basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>& other
) const {
    return storage_ == other.storage_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::has_before_comments() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_.size() != 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::has_after_comments() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_.size() != 0;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline json_comment_list_t<Allocator>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::before_comments() noexcept
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline const json_comment_list_t<Allocator>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::before_comments() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline json_comment_list_t<Allocator>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::after_comments() noexcept
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline const json_comment_list_t<Allocator>& basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::after_comments() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline json_comment_list_t<Allocator> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_before_comments() const
    requires(JsoncAllowComments)
{
    return copy_comments(before_comments_, allocator_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline json_comment_list_t<Allocator> basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_after_comments() const
    requires(JsoncAllowComments)
{
    return copy_comments(after_comments_, allocator_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::set_before_comments(const json_comment_list_t<Allocator>& comments)
    requires(JsoncAllowComments)
{
    assign_comment_lines(before_comments_, comments);
    trim_comment_edges(before_comments_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::set_after_comments(const json_comment_list_t<Allocator>& comments)
    requires(JsoncAllowComments)
{
    assign_comment_lines(after_comments_, comments);
    trim_comment_edges(after_comments_);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::add_before_comment(std::string_view comment)
    requires(JsoncAllowComments)
{
    append_comment_lines(before_comments_, comment);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::add_after_comment(std::string_view comment)
    requires(JsoncAllowComments)
{
    append_comment_lines(after_comments_, comment);
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::clear_before_comments()
    requires(JsoncAllowComments)
{
    before_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline void basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::clear_after_comments()
    requires(JsoncAllowComments)
{
    after_comments_.clear();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::remove_before_comment(std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (comment_index < before_comments_.size()) {
        before_comments_.erase(before_comments_.begin() + static_cast<decltype(before_comments_)::difference_type>(comment_index));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::remove_after_comment(std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (comment_index < after_comments_.size()) {
        after_comments_.erase(after_comments_.begin() + static_cast<decltype(after_comments_)::difference_type>(comment_index));
        return true;
    }
    return false;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::before_comments_size() const noexcept
    requires(JsoncAllowComments)
{
    return before_comments_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline constexpr std::size_t basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::after_comments_size() const noexcept
    requires(JsoncAllowComments)
{
    return after_comments_.size();
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::has_key_before_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->has_key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::has_key_after_comments(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->has_key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(json_comment_list_t<Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::key_before_comments(
    std::string_view index
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(const json_comment_list_t<Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(json_comment_list_t<Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::key_after_comments(
    std::string_view index
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(const json_comment_list_t<Allocator>&) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(json_comment_list_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_key_before_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_before_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(json_comment_list_t<Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_key_after_comments(
    std::string_view index
) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_after_comments(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    allocator_string_t<Allocator>
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_key_before_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_before_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    allocator_string_t<Allocator>
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::get_key_after_comment(std::string_view index, std::size_t comment_index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->get_key_after_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::set_key_before_comments(
    std::string_view                      index,
    const json_comment_list_t<Allocator>& comments
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->set_key_before_comments(index, comments); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(bool) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::set_key_after_comments(
    std::string_view                      index,
    const json_comment_list_t<Allocator>& comments
)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->set_key_after_comments(index, comments); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::add_key_before_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->add_key_before_comment(index, comment); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::add_key_after_comment(std::string_view index, std::string_view comment)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->add_key_after_comment(index, comment); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::clear_key_before_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        storage->clear_key_before_comments(index);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(void) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::clear_key_after_comments(std::string_view index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) {
        storage->clear_key_after_comments(index);
        return JSONC_DETAIL_MAKE_VOID_RESULT();
    }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::remove_key_before_comment(std::string_view index, std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->remove_key_before_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(
    bool
) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::remove_key_after_comment(std::string_view index, std::size_t comment_index)
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->remove_key_after_comment(index, comment_index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(std::size_t) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::key_before_comments_size(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_before_comments_size(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_RESULT(std::size_t) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::key_after_comments_size(std::string_view index) const
    requires(JsoncAllowComments)
{
    if (auto* storage = std::get_if<basic_object>(&storage_)) { return storage->key_after_comments_size(index); }
    JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
}

template <typename Allocator>
inline std::optional<allocated_big_integer<Allocator>> allocated_big_integer<Allocator>::from_text(std::string_view text, const Allocator& alloc) {
    if (text.empty()) { return std::nullopt; }
    bool       is_integer{true};
    bool       is_negative{false};
    bool       is_scientific{false};
    const auto number = extract_jsonc_number(text, is_integer, is_negative, is_scientific);
    if (number.empty() || !text.empty() || !is_integer) { return std::nullopt; }
    return allocated_big_integer(number, alloc, validated_text_t{});
}

template <typename Allocator>
inline std::optional<allocated_high_precision_float<Allocator>>
allocated_high_precision_float<Allocator>::from_text(std::string_view text, const Allocator& alloc) {
    if (text.empty()) { return std::nullopt; }
    bool       is_integer{true};
    bool       is_negative{false};
    bool       is_scientific{false};
    const auto number = extract_jsonc_number(text, is_integer, is_negative, is_scientific);
    if (number.empty() || !text.empty() || is_integer) { return std::nullopt; }
    return allocated_high_precision_float(number, alloc, validated_text_t{});
}

inline bool is_int(std::string_view view) {
    if (view.starts_with('-') || view.starts_with('+')) { view.remove_prefix(1); }
    return std::ranges::all_of(view, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::from_any_int(std::string_view view, const Allocator& alloc) {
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
                auto big_integer = big_integer_type::from_text(num_str, alloc);
                if (!big_integer) { return std::nullopt; }
                return basic_jsonc(*big_integer, alloc);
            }
            return basic_jsonc(res, alloc);
        } else {
            std::uint64_t res{};
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
            if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                auto big_integer = big_integer_type::from_text(num_str, alloc);
                if (!big_integer) { return std::nullopt; }
                return basic_jsonc(*big_integer, alloc);
            }
            return basic_jsonc(res, alloc);
        }
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::from_any_float(std::string_view view, bool float_keep_precision, const Allocator& alloc) {
    bool is_int{true};
    bool is_negative{false};
    bool is_scientific{false};
    auto num_str = extract_jsonc_number(view, is_int, is_negative, is_scientific);
    if (!is_int && view.empty()) {
        long double res{};
        if (!parse_float_compat(num_str, res, alloc) || (float_keep_precision && !float_roundtrips(num_str, res, alloc))) {
            auto high_precision_float = high_precision_float_type::from_text(num_str, alloc);
            if (!high_precision_float) { return std::nullopt; }
            return basic_jsonc(*high_precision_float, alloc);
        }
        return basic_jsonc(res, alloc);
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline std::optional<basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>>
basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::from_any_number(
    std::string_view view,
    bool             float_keep_precision,
    const Allocator& alloc
) {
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
                    auto big_integer = big_integer_type::from_text(num_str, alloc);
                    if (!big_integer) { return std::nullopt; }
                    return basic_jsonc(*big_integer, alloc);
                }
                return basic_jsonc(res, alloc);
            } else {
                std::uint64_t res{};
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
                auto [ptr, ec] = std::from_chars(num_str.data(), num_str.data() + num_str.size(), res);
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the string-view range.
                if (ec != std::errc() || ptr != num_str.data() + num_str.size()) {
                    auto big_integer = big_integer_type::from_text(num_str, alloc);
                    if (!big_integer) { return std::nullopt; }
                    return basic_jsonc(*big_integer, alloc);
                }
                return basic_jsonc(res, alloc);
            }
        } else {
            long double res{};
            if (!parse_float_compat(num_str, res, alloc) || (float_keep_precision && !float_roundtrips(num_str, res, alloc))) {
                auto high_precision_float = high_precision_float_type::from_text(num_str, alloc);
                if (!high_precision_float) { return std::nullopt; }
                return basic_jsonc(*high_precision_float, alloc);
            }
            return basic_jsonc(res, alloc);
        }
    }
    return std::nullopt;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_PARSE_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::
    parse(std::string_view content, bool allow_trailing_comma, bool ignore_comments, bool float_keep_precision, const Allocator& alloc) {
    const detail::parse_context context{content, get_max_parse_depth()};
    return detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments>(
        content,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        0,
        context,
        alloc
    );
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline JSONC_PARSE_RESULT(basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>) basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::
    parse_full(std::string_view content, bool allow_trailing_comma, bool ignore_comments, bool float_keep_precision, const Allocator& alloc) {
    const detail::parse_context context{content, get_max_parse_depth()};
    auto                        result = detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments>(
        content,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        0,
        context,
        alloc
    );
#if defined(JSONC_USE_EXPECTED) || defined(JSONC_NO_EXCEPTION)
    if (!result) { return result; }
#endif
    if (!content.empty()) {
        JSONC_DETAIL_PARSE_ERROR(
            trailing_input,
            context.describe(
                content,
                diagnostic_format(
                    alloc,
                    "unexpected trailing input; expected end of input, found {}",
                    std::string_view(diagnostic_token(content, alloc))
                ),
                alloc
            ),
            alloc
        );
    }
    return result;
}

template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
inline bool basic_jsonc<JsoncIsOrdered, JsoncAllowComments, Allocator>::validate(
    std::string_view content,
    bool             allow_trailing_comma,
    bool             ignore_comments,
    bool             float_keep_precision,
    const Allocator& alloc
) {
    const detail::parse_context context{content, get_max_parse_depth()};
    auto                        result = detail::parse_basic_jsonc<JsoncIsOrdered, JsoncAllowComments, true>(
        content,
        allow_trailing_comma,
        ignore_comments,
        float_keep_precision,
        0,
        context,
        alloc
    );
    return result.has_value() && content.empty();
}

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail