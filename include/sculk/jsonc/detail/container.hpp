// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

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

template <typename T>
class ordered_string_map {
private:
    using stored_entry      = std::pair<std::string, T>;
    using entry_proxy       = std::pair<const std::string&, T&>;
    using const_entry_proxy = std::pair<const std::string&, const T&>;
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    using storage_type = tsl::ordered_map<std::string, T, string_hash, string_equal, std::allocator<stored_entry>, std::vector<stored_entry>>;
#else
    using storage_type = std::vector<stored_entry>;
    using index_type   = std::unordered_map<std::string, std::size_t, string_hash, string_equal>;
#endif

public:
    template <bool Const>
    class entry_iterator {
        friend class ordered_string_map;
        template <bool>
        friend class entry_iterator;
        using owner_type   = std::conditional_t<Const, const ordered_string_map, ordered_string_map>;
        owner_type* owner_ = nullptr;
        std::size_t index_ = 0;

    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = std::conditional_t<Const, const_entry_proxy, entry_proxy>;
        using reference         = std::conditional_t<Const, const value_type&, value_type&>;
        using pointer           = std::add_pointer_t<std::remove_reference_t<reference>>;

        entry_iterator() = default;
        entry_iterator(owner_type* owner, std::size_t index) noexcept : owner_(owner), index_(index) {}
        template <bool OtherConst>
            requires(Const && !OtherConst)
        // NOLINTNEXTLINE(google-explicit-constructor)
        entry_iterator(const entry_iterator<OtherConst>& other) noexcept : owner_(other.owner_),
                                                                           index_(other.index_) {}
        [[nodiscard]] reference operator*() const noexcept {
            if constexpr (Const) {
                return owner_->const_entries_[index_];
            } else {
                return owner_->entries_[index_];
            }
        }
        [[nodiscard]] pointer operator->() const noexcept { return std::addressof(**this); }
        entry_iterator&       operator++() noexcept {
            ++index_;
            return *this;
        }
        entry_iterator operator++(int) noexcept {
            auto copy = *this;
            ++*this;
            return copy;
        }
        entry_iterator& operator--() noexcept {
            --index_;
            return *this;
        }
        entry_iterator operator--(int) noexcept {
            auto copy = *this;
            --*this;
            return copy;
        }
        [[nodiscard]] bool operator==(const entry_iterator& other) const noexcept { return owner_ == other.owner_ && index_ == other.index_; }
    };

    using iterator               = entry_iterator<false>;
    using const_iterator         = entry_iterator<true>;
    using reverse_iterator       = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    ordered_string_map() = default;
    ordered_string_map(const ordered_string_map& other)
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
    : index_(other.index_),
      storage_(other.storage_)
#else
    : storage_(other.storage_)
#endif
    {
        reserve_proxies(other.size());
        rebuild_proxies();
    }

    ordered_string_map(ordered_string_map&&) noexcept(
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        std::is_nothrow_move_constructible_v<storage_type> &&
#else
        std::is_nothrow_move_constructible_v<index_type> && std::is_nothrow_move_constructible_v<storage_type> &&
#endif
        std::is_nothrow_move_constructible_v<std::vector<entry_proxy>> && std::is_nothrow_move_constructible_v<std::vector<const_entry_proxy>>
    ) = default;
    ordered_string_map& operator=(const ordered_string_map& other) {
        if (this != &other) {
            ordered_string_map copy(other);
            swap(copy);
        }
        return *this;
    }
    ordered_string_map& operator=(ordered_string_map&& other) noexcept {
        if (this != &other) {
            storage_ = std::move(other.storage_);
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
            index_ = std::move(other.index_);
#endif
            entries_       = std::move(other.entries_);
            const_entries_ = std::move(other.const_entries_);
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return storage_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return storage_.empty(); }

    [[nodiscard]] bool contains(std::string_view key) const noexcept { return find(key) != end(); }

    [[nodiscard]] bool erase(std::string_view key) {
        auto it = find(key);
        if (it == end()) { return false; }
        const auto position = it.index_;
        struct erase_guard {
            ordered_string_map& self;
            bool                active = true;
            ~erase_guard() {
                if (active) { self.clear(); }
            }
        } guard{*this};
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        storage_.erase(storage_.nth(position));
#else
        index_.erase(index_.find(key));
        storage_.erase(storage_.begin() + static_cast<typename storage_type::difference_type>(position));
        for (auto i = position; i < storage_.size(); ++i) { index_.find(storage_[i].first)->second = i; }
#endif
        rebuild_proxies();
        guard.active = false;
        return true;
    }

    [[nodiscard]] iterator               begin() noexcept { return iterator(this, 0); }
    [[nodiscard]] iterator               end() noexcept { return iterator(this, size()); }
    [[nodiscard]] const_iterator         begin() const noexcept { return const_iterator(this, 0); }
    [[nodiscard]] const_iterator         end() const noexcept { return const_iterator(this, size()); }
    [[nodiscard]] const_iterator         cbegin() const noexcept { return begin(); }
    [[nodiscard]] const_iterator         cend() const noexcept { return end(); }
    [[nodiscard]] reverse_iterator       rbegin() noexcept { return reverse_iterator(end()); }
    [[nodiscard]] reverse_iterator       rend() noexcept { return reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    [[nodiscard]] const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return rend(); }

    [[nodiscard]] const_iterator find(std::string_view key) const { return const_iterator(this, find_index(key)); }
    [[nodiscard]] iterator       find(std::string_view key) { return iterator(this, find_index(key)); }

    template <typename... MappedArgs>
    std::pair<iterator, bool> try_emplace(std::string_view key, MappedArgs&&... mapped_args) {
        const auto position = find_index(key);
        if (position != size()) { return {iterator(this, position), false}; }
        std::string owned_key(key);
        reserve_proxies(size() + 1);
        struct rebind_guard {
            ordered_string_map& self;
            bool                active = true;
            ~rebind_guard() {
                if (active) { self.rebuild_proxies(); }
            }
        } guard{*this};
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        const auto* old_data = storage_.values_container().data();
        storage_.try_emplace(std::move(owned_key), std::forward<MappedArgs>(mapped_args)...);
        if (old_data != storage_.values_container().data()) {
            rebuild_proxies();
        } else {
            append_proxy(position);
        }
#else
        auto index_entry = index_.emplace(owned_key, position);
        struct rollback_index {
            index_type&                   index;
            typename index_type::iterator entry;
            bool                          active = true;
            ~rollback_index() {
                if (active) { index.erase(entry); }
            }
        } rollback{index_, index_entry.first};
        const auto* old_data = storage_.data();
        storage_.emplace_back(
            std::piecewise_construct,
            std::forward_as_tuple(std::move(owned_key)),
            std::forward_as_tuple(std::forward<MappedArgs>(mapped_args)...)
        );
        rollback.active = false;
        if (old_data != storage_.data()) {
            rebuild_proxies();
        } else {
            append_proxy(position);
        }
#endif
        guard.active = false;
        return {iterator(this, position), true};
    }

    void clear() noexcept {
        entries_.clear();
        const_entries_.clear();
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
        index_.clear();
#endif
        storage_.clear();
    }

    [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept {
        if (index >= storage_.size()) { std::abort(); }
        return const_entries_[index].first;
    }

    [[nodiscard]] bool operator==(const ordered_string_map& other) const { return std::equal(cbegin(), cend(), other.cbegin(), other.cend()); }

private:
    [[nodiscard]] std::size_t find_index(std::string_view key) const {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        auto it = storage_.find(key);
        return it == storage_.end() ? size() : static_cast<std::size_t>(it - storage_.begin());
#else
        auto it = index_.find(key);
        return it == index_.end() ? size() : it->second;
#endif
    }
    void reserve_proxies(std::size_t needed) {
        if (entries_.capacity() < needed) {
            const auto capacity = entries_.capacity();
            entries_.reserve(capacity > entries_.max_size() / 2 ? needed : std::max(needed, capacity * 2));
        }
        if (const_entries_.capacity() < needed) {
            const auto capacity = const_entries_.capacity();
            const_entries_.reserve(capacity > const_entries_.max_size() / 2 ? needed : std::max(needed, capacity * 2));
        }
    }
    void append_proxy(std::size_t position) noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        auto it = storage_.nth(position);
        entries_.emplace_back(it.key(), it.value());
        const_entries_.emplace_back(it.key(), it.value());
#else
        auto& entry = storage_[position];
        entries_.emplace_back(entry.first, entry.second);
        const_entries_.emplace_back(entry.first, entry.second);
#endif
    }
    void rebuild_proxies() noexcept {
        entries_.clear();
        const_entries_.clear();
        for (std::size_t i = 0; i < size(); ++i) { append_proxy(i); }
    }
    void swap(ordered_string_map& other) noexcept {
        storage_.swap(other.storage_);
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
        index_.swap(other.index_);
#endif
        entries_.swap(other.entries_);
        const_entries_.swap(other.const_entries_);
    }
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
    // Move the potentially allocating index before moving the entry storage.
    index_type index_;
#endif
    storage_type                   storage_;
    std::vector<entry_proxy>       entries_;
    std::vector<const_entry_proxy> const_entries_;
};

} // namespace sculk::jsonc::inline abi_v2_0_0::detail