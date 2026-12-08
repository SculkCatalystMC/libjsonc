// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <cstdlib>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>

#if defined(JSONC_USE_TSL_ORDERED_MAP)
#include <tsl/ordered_map.h>
#endif

namespace sculk::jsonc::inline abi_v2_0_0::detail {

struct string_hash {
    using is_transparent = void;
    std::size_t operator()(std::string_view sv) const noexcept { return std::hash<std::string_view>{}(sv); }
    std::size_t operator()(const std::string& s) const noexcept { return std::hash<std::string>{}(s); }
    std::size_t operator()(const char* s) const noexcept { return std::hash<std::string_view>{}(s); }
};

struct string_equal {
    using is_transparent = void;
    bool operator()(std::string_view a, std::string_view b) const noexcept { return a == b; }
};

template <typename T>
using string_hash_map = std::unordered_map<std::string, T, string_hash, string_equal>;

template <typename T>
using string_map = std::map<std::string, T, std::less<>>;

#if defined(JSONC_USE_TSL_ORDERED_MAP)
template <typename T, bool Const>
class ordered_map_entry_iterator {
private:
    using base_iterator = std::conditional_t<
        Const,
        typename tsl::ordered_map<std::string, std::unique_ptr<T>, string_hash, string_equal>::const_iterator,
        typename tsl::ordered_map<std::string, std::unique_ptr<T>, string_hash, string_equal>::iterator>;
    using mapped_type = std::conditional_t<Const, const T, T>;
    using entry_type  = std::pair<const std::string&, mapped_type&>;

public:
    using iterator_category = std::forward_iterator_tag;
    using difference_type   = std::ptrdiff_t;
    using value_type        = entry_type;
    using reference         = entry_type&;
    using pointer           = entry_type*;

    ordered_map_entry_iterator() = default;
    explicit ordered_map_entry_iterator(base_iterator it, base_iterator end) : it_(it), end_(end) { refresh(); }

    ordered_map_entry_iterator(const ordered_map_entry_iterator& other) : it_(other.it_), end_(other.end_) { refresh(); }
    ordered_map_entry_iterator& operator=(const ordered_map_entry_iterator& other) {
        if (this != &other) {
            destroy_entry();
            it_  = other.it_;
            end_ = other.end_;
            refresh();
        }
        return *this;
    }
    ~ordered_map_entry_iterator() { destroy_entry(); }

    reference operator*() const noexcept { return *std::launder(reinterpret_cast<entry_type*>(entry_storage_)); }
    pointer   operator->() const noexcept { return std::launder(reinterpret_cast<entry_type*>(entry_storage_)); }

    ordered_map_entry_iterator& operator++() noexcept {
        destroy_entry();
        ++it_;
        refresh();
        return *this;
    }

    ordered_map_entry_iterator operator++(int) noexcept {
        auto result = *this;
        ++*this;
        return result;
    }

    [[nodiscard]] bool operator==(const ordered_map_entry_iterator& other) const noexcept { return it_ == other.it_; }

private:
    void refresh() noexcept {
        if (it_ == end_) { return; }
        ::new (entry_storage_) entry_type(const_cast<std::string&>(it_.key()), *it_.value());
        entry_active_ = true;
    }

    void destroy_entry() noexcept {
        if (entry_active_) {
            std::destroy_at(std::launder(reinterpret_cast<entry_type*>(entry_storage_)));
            entry_active_ = false;
        }
    }

    base_iterator it_{};
    base_iterator end_{};
    alignas(entry_type) mutable unsigned char entry_storage_[sizeof(entry_type)]{};
    bool entry_active_{false};
};

template <typename T>
class ordered_string_map {
private:
    using base_type = tsl::ordered_map<std::string, std::unique_ptr<T>, string_hash, string_equal>;

public:
    using iterator               = base_type::iterator;
    using const_iterator         = base_type::const_iterator;
    using reverse_iterator       = base_type::reverse_iterator;
    using const_reverse_iterator = base_type::const_reverse_iterator;
    using entry_iterator         = ordered_map_entry_iterator<T, false>;
    using const_entry_iterator   = ordered_map_entry_iterator<T, true>;

    ordered_string_map() = default;
    ordered_string_map(std::initializer_list<std::pair<std::string, T>> values) {
        for (const auto& [key, value] : values) { try_emplace(key, value); }
    }
    ordered_string_map(const ordered_string_map& other) {
        for (auto it = other.base_.begin(); it != other.base_.end(); ++it) { try_emplace(it.key(), *it.value()); }
    }
    ordered_string_map(ordered_string_map&&) noexcept = default;
    ordered_string_map& operator=(const ordered_string_map& other) {
        if (this != &other) {
            clear();
            for (auto it = other.base_.begin(); it != other.base_.end(); ++it) { try_emplace(it.key(), *it.value()); }
        }
        return *this;
    }
    ordered_string_map& operator=(ordered_string_map&& other) noexcept {
        if (this != &other) {
            clear();
            base_ = std::move(other.base_);
        }
        return *this;
    }

    ~ordered_string_map() { clear(); }

    [[nodiscard]] std::size_t size() const noexcept { return base_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return base_.empty(); }

    [[nodiscard]] bool contains(std::string_view key) const { return base_.find(key) != base_.end(); }

    [[nodiscard]] bool erase(std::string_view key) {
        auto it = base_.find(key);
        if (it == base_.end()) { return false; }
        return base_.erase(key) != 0;
    }

    [[nodiscard]] iterator find(std::string_view key) { return base_.find(key); }

    [[nodiscard]] const_iterator find(std::string_view key) const { return base_.find(key); }

    template <typename... MappedArgs>
    std::pair<iterator, bool> try_emplace(std::string_view key, MappedArgs&&... mapped_args) {
        auto existing = base_.find(key);
        if (existing != base_.end()) { return {existing, false}; }
        std::unique_ptr<T> value{};
#ifdef JSONC_NO_EXCEPTION
        T* raw;
        if constexpr (sizeof...(MappedArgs) == 0) {
            raw = new (std::nothrow) T();
        } else {
            raw = new (std::nothrow) T(std::forward<MappedArgs>(mapped_args)...);
        }
        if (raw == nullptr) { std::abort(); }
        value.reset(raw);
#else
        if constexpr (sizeof...(MappedArgs) == 0) {
            value = std::make_unique<T>();
        } else {
            value = std::make_unique<T>(std::forward<MappedArgs>(mapped_args)...);
        }
#endif
        auto inserted = base_.try_emplace(std::string(key), std::move(value));
        return inserted;
    }

    [[nodiscard]] iterator       begin() noexcept { return base_.begin(); }
    [[nodiscard]] iterator       end() noexcept { return base_.end(); }
    [[nodiscard]] const_iterator begin() const noexcept { return base_.begin(); }
    [[nodiscard]] const_iterator end() const noexcept { return base_.end(); }
    [[nodiscard]] const_iterator cbegin() const noexcept { return base_.cbegin(); }
    [[nodiscard]] const_iterator cend() const noexcept { return base_.cend(); }

    [[nodiscard]] reverse_iterator       rbegin() noexcept { return base_.rbegin(); }
    [[nodiscard]] reverse_iterator       rend() noexcept { return base_.rend(); }
    [[nodiscard]] const_reverse_iterator rbegin() const noexcept { return base_.rbegin(); }
    [[nodiscard]] const_reverse_iterator rend() const noexcept { return base_.rend(); }
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return base_.crbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return base_.crend(); }

    [[nodiscard]] entry_iterator       entry_begin() noexcept { return entry_iterator(base_.begin(), base_.end()); }
    [[nodiscard]] entry_iterator       entry_end() noexcept { return entry_iterator(base_.end(), base_.end()); }
    [[nodiscard]] const_entry_iterator entry_begin() const noexcept { return const_entry_iterator(base_.cbegin(), base_.cend()); }
    [[nodiscard]] const_entry_iterator entry_end() const noexcept { return const_entry_iterator(base_.cend(), base_.cend()); }

    void clear() noexcept { base_.clear(); }

    [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept {
        if (index >= base_.size()) { std::abort(); }
        return base_.nth(index)->first;
    }

    [[nodiscard]] bool operator==(const ordered_string_map& other) const {
        if (base_.size() != other.base_.size()) { return false; }
        for (auto it = base_.begin(); it != base_.end(); ++it) {
            auto other_it = other.base_.find(it.key());
            if (other_it == other.base_.end() || !(*it.value() == *other_it.value())) { return false; }
        }
        return true;
    }

private:
    base_type base_{};
};
#else
template <typename T>
class ordered_string_map {
private:
    using storage_type  = std::list<std::pair<std::string, T>>;
    using iterator_type = storage_type::iterator;
    using entry_type    = std::unordered_map<std::string_view, iterator_type>;

public:
    using iterator               = storage_type::iterator;
    using const_iterator         = storage_type::const_iterator;
    using reverse_iterator       = storage_type::reverse_iterator;
    using const_reverse_iterator = storage_type::const_reverse_iterator;

public:
    [[nodiscard]] ordered_string_map() = default;
    [[nodiscard]] ordered_string_map(const ordered_string_map& other) : storage_(other.storage_) {
        for (auto it = storage_.begin(); it != storage_.end(); ++it) { entry_.emplace(it->first, it); }
    }
    ordered_string_map& operator=(const ordered_string_map& other) {
        storage_ = other.storage_;
        entry_.clear();
        for (auto it = storage_.begin(); it != storage_.end(); ++it) { entry_.emplace(it->first, it); }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return storage_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return storage_.empty(); }

    [[nodiscard]] bool contains(std::string_view key) const noexcept { return entry_.contains(key); }

    [[nodiscard]] bool erase(std::string_view key) noexcept {
        auto it = entry_.find(key);
        if (it != entry_.end()) {
            auto storage_it = it->second;
            entry_.erase(it);
            storage_.erase(storage_it);
            return true;
        }
        return false;
    }

    [[nodiscard]] iterator begin() noexcept { return storage_.begin(); }
    [[nodiscard]] iterator end() noexcept { return storage_.end(); }

    [[nodiscard]] const_iterator begin() const noexcept { return storage_.begin(); }
    [[nodiscard]] const_iterator end() const noexcept { return storage_.end(); }

    [[nodiscard]] const_iterator cbegin() const noexcept { return storage_.cbegin(); }
    [[nodiscard]] const_iterator cend() const noexcept { return storage_.cend(); }

    [[nodiscard]] reverse_iterator rbegin() noexcept { return storage_.rbegin(); }
    [[nodiscard]] reverse_iterator rend() noexcept { return storage_.rend(); }

    [[nodiscard]] const_reverse_iterator rbegin() const noexcept { return storage_.rbegin(); }
    [[nodiscard]] const_reverse_iterator rend() const noexcept { return storage_.rend(); }

    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return storage_.crbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return storage_.crend(); }

    [[nodiscard]] const_iterator find(std::string_view key) const {
        auto it = entry_.find(key);
        if (it != entry_.end()) { return it->second; }
        return storage_.end();
    }
    [[nodiscard]] iterator find(std::string_view key) {
        auto it = entry_.find(key);
        if (it != entry_.end()) { return it->second; }
        return storage_.end();
    }

    template <typename... MappedArgs>
    std::pair<iterator, bool> try_emplace(std::string_view key, MappedArgs&&... mapped_args) {
        auto it = entry_.find(key);
        if (it != entry_.end()) { return {it->second, false}; }
        if constexpr (sizeof...(MappedArgs) > 0) {
            auto res           = storage_.emplace(storage_.end(), key, std::forward<MappedArgs>(mapped_args)...);
            entry_[res->first] = res;
            return {res, true};
        } else {
            auto res           = storage_.emplace(storage_.end(), key, T{});
            entry_[res->first] = res;
            return {res, true};
        }
    }

    void clear() noexcept {
        storage_.clear();
        entry_.clear();
    }

    [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept {
        if (index >= storage_.size()) { std::abort(); }
        auto it = std::next(storage_.begin(), static_cast<storage_type::difference_type>(index));
        return it->first;
    }

    [[nodiscard]] bool operator==(const ordered_string_map& other) const { return storage_ == other.storage_; }

private:
    storage_type storage_;
    entry_type   entry_;
};
#endif

} // namespace sculk::jsonc::inline abi_v2_0_0::detail