// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "config.hpp"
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

namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail {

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
class flat_string_map {
    std::vector<std::string> keys_;
    std::vector<T>           values_;

    [[nodiscard]] std::size_t lower_index(std::string_view key) const noexcept {
        return static_cast<std::size_t>(std::lower_bound(keys_.begin(), keys_.end(), key) - keys_.begin());
    }

public:
    template <bool Const>
    class entry_iterator {
        friend class flat_string_map;
        template <bool>
        friend class entry_iterator;
        using owner_type   = std::conditional_t<Const, const flat_string_map, flat_string_map>;
        owner_type* owner_ = nullptr;
        std::size_t index_ = 0;

    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = std::pair<std::string, T>;
        using reference         = std::pair<const std::string&, std::conditional_t<Const, const T&, T&>>;

        struct pointer {
            reference                      entry;
            [[nodiscard]] const reference* operator->() const noexcept { return &entry; }
        };

        entry_iterator() = default;
        entry_iterator(owner_type* owner, std::size_t index) noexcept : owner_(owner), index_(index) {}
        template <bool OtherConst>
            requires(Const && !OtherConst)
        // NOLINTNEXTLINE(google-explicit-constructor)
        entry_iterator(const entry_iterator<OtherConst>& other) noexcept : owner_(other.owner_),
                                                                           index_(other.index_) {}
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): valid iterator; vectors have equal sizes.
        [[nodiscard]] reference operator*() const noexcept { return {owner_->keys_[index_], owner_->values_[index_]}; }
        [[nodiscard]] pointer   operator->() const noexcept { return {**this}; }
        entry_iterator&         operator++() noexcept {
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

    flat_string_map()                       = default;
    flat_string_map(const flat_string_map&) = default;
    flat_string_map(flat_string_map&& other) noexcept : keys_(std::move(other.keys_)), values_(std::move(other.values_)) { other.clear(); }
    flat_string_map& operator=(const flat_string_map& other) {
        if (this != &other) {
            flat_string_map copy(other);
            keys_.swap(copy.keys_);
            values_.swap(copy.values_);
        }
        return *this;
    }
    flat_string_map& operator=(flat_string_map&& other) noexcept {
        if (this != &other) {
            keys_   = std::move(other.keys_);
            values_ = std::move(other.values_);
            other.clear();
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return keys_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return keys_.empty(); }
    void                      reserve(std::size_t count) {
        keys_.reserve(count);
        values_.reserve(count);
    }
    [[nodiscard]] iterator               begin() noexcept { return {this, 0}; }
    [[nodiscard]] iterator               end() noexcept { return {this, size()}; }
    [[nodiscard]] const_iterator         begin() const noexcept { return {this, 0}; }
    [[nodiscard]] const_iterator         end() const noexcept { return {this, size()}; }
    [[nodiscard]] const_iterator         cbegin() const noexcept { return begin(); }
    [[nodiscard]] const_iterator         cend() const noexcept { return end(); }
    [[nodiscard]] reverse_iterator       rbegin() noexcept { return reverse_iterator(end()); }
    [[nodiscard]] reverse_iterator       rend() noexcept { return reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    [[nodiscard]] const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return rend(); }
    [[nodiscard]] iterator               find(std::string_view key) noexcept {
        const auto position = lower_index(key);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
        return {this, position < size() && keys_[position] == key ? position : size()};
    }
    [[nodiscard]] const_iterator find(std::string_view key) const noexcept {
        const auto position = lower_index(key);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
        return {this, position < size() && keys_[position] == key ? position : size()};
    }
    [[nodiscard]] bool contains(std::string_view key) const noexcept { return find(key) != end(); }

private:
    template <typename Key, typename... Args>
    std::pair<iterator, bool> try_emplace_impl(Key&& key, Args&&... args) {
        const std::string_view view(key);
        const auto             position = !keys_.empty() && keys_.back() < view ? size() : lower_index(view);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the size check precedes indexing.
        if (position < size() && keys_[position] == view) { return {iterator(this, position), false}; }
        std::string new_key(std::forward<Key>(key));
        T           new_value(std::forward<Args>(args)...);
        struct mutation_guard {
            flat_string_map& map;
            bool             active = true;
            ~mutation_guard() {
                if (active) { map.clear(); }
            }
        } guard{*this};
        keys_.insert(keys_.begin() + static_cast<std::ptrdiff_t>(position), std::move(new_key));
        values_.insert(values_.begin() + static_cast<std::ptrdiff_t>(position), std::move(new_value));
        guard.active = false;
        return {iterator(this, position), true};
    }

public:
    template <typename... Args>
    std::pair<iterator, bool> try_emplace(std::string_view key, Args&&... args) {
        return try_emplace_impl(key, std::forward<Args>(args)...);
    }
    template <typename... Args>
    std::pair<iterator, bool> try_emplace_owned(std::string&& key, Args&&... args) {
        return try_emplace_impl(std::move(key), std::forward<Args>(args)...);
    }

    void erase(iterator it) {
        struct mutation_guard {
            flat_string_map& map;
            bool             active = true;
            ~mutation_guard() {
                if (active) { map.clear(); }
            }
        } guard{*this};
        keys_.erase(keys_.begin() + static_cast<std::ptrdiff_t>(it.index_));
        values_.erase(values_.begin() + static_cast<std::ptrdiff_t>(it.index_));
        guard.active = false;
    }
    void clear() noexcept {
        keys_.clear();
        values_.clear();
    }
    [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept {
        if (index >= size()) { std::abort(); }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked above.
        return keys_[index];
    }
    [[nodiscard]] bool operator==(const flat_string_map& other) const { return keys_ == other.keys_ && values_ == other.values_; }
};

template <typename T>
using string_hash_map = std::unordered_map<std::string, T, string_hash, string_equal>;

template <typename T>
class node_string_map {
    using storage_type = std::map<std::string, T, std::less<>>;
    storage_type storage_;

public:
    template <bool Const>
    class entry_iterator {
        friend class node_string_map;
        template <bool>
        friend class entry_iterator;
        using base_iterator = std::conditional_t<Const, typename storage_type::const_iterator, typename storage_type::iterator>;
        base_iterator iterator_{};
        explicit entry_iterator(base_iterator iterator) : iterator_(iterator) {}

    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = std::pair<std::string, T>;
        using reference         = std::pair<const std::string&, std::conditional_t<Const, const T&, T&>>;
        struct pointer {
            reference                      entry;
            [[nodiscard]] const reference* operator->() const noexcept { return &entry; }
        };

        entry_iterator() = default;
        template <bool OtherConst>
            requires(Const && !OtherConst)
        // NOLINTNEXTLINE(google-explicit-constructor): mutable iterators must implicitly convert to const iterators.
        entry_iterator(const entry_iterator<OtherConst>& other) : iterator_(other.iterator_) {}
        [[nodiscard]] reference operator*() const noexcept { return {iterator_->first, iterator_->second}; }
        [[nodiscard]] pointer   operator->() const noexcept { return {**this}; }
        entry_iterator&         operator++() noexcept {
            ++iterator_;
            return *this;
        }
        entry_iterator operator++(int) noexcept {
            auto copy = *this;
            ++*this;
            return copy;
        }
        entry_iterator& operator--() noexcept {
            --iterator_;
            return *this;
        }
        entry_iterator operator--(int) noexcept {
            auto copy = *this;
            --*this;
            return copy;
        }
        [[nodiscard]] bool operator==(const entry_iterator& other) const noexcept { return iterator_ == other.iterator_; }
    };

    using iterator               = entry_iterator<false>;
    using const_iterator         = entry_iterator<true>;
    using reverse_iterator       = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    [[nodiscard]] std::size_t            size() const noexcept { return storage_.size(); }
    [[nodiscard]] bool                   empty() const noexcept { return storage_.empty(); }
    void                                 reserve(std::size_t) noexcept {}
    [[nodiscard]] iterator               begin() noexcept { return iterator(storage_.begin()); }
    [[nodiscard]] iterator               end() noexcept { return iterator(storage_.end()); }
    [[nodiscard]] const_iterator         begin() const noexcept { return const_iterator(storage_.begin()); }
    [[nodiscard]] const_iterator         end() const noexcept { return const_iterator(storage_.end()); }
    [[nodiscard]] const_iterator         cbegin() const noexcept { return begin(); }
    [[nodiscard]] const_iterator         cend() const noexcept { return end(); }
    [[nodiscard]] reverse_iterator       rbegin() noexcept { return reverse_iterator(end()); }
    [[nodiscard]] reverse_iterator       rend() noexcept { return reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    [[nodiscard]] const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return rend(); }
    [[nodiscard]] iterator               find(std::string_view key) noexcept { return iterator(storage_.find(key)); }
    [[nodiscard]] const_iterator         find(std::string_view key) const noexcept { return const_iterator(storage_.find(key)); }
    [[nodiscard]] bool                   contains(std::string_view key) const noexcept { return storage_.contains(key); }

    template <typename... Args>
    std::pair<iterator, bool> try_emplace(std::string_view key, Args&&... args) {
        auto it = storage_.lower_bound(key);
        if (it != storage_.end() && it->first == key) { return {iterator(it), false}; }
        it = storage_.try_emplace(it, std::string(key), std::forward<Args>(args)...);
        return {iterator(it), true};
    }

    template <typename... Args>
    std::pair<iterator, bool> try_emplace_owned(std::string&& key, Args&&... args) {
        auto [it, inserted] = storage_.try_emplace(std::move(key), std::forward<Args>(args)...);
        return {iterator(it), inserted};
    }

    void                             erase(iterator it) { storage_.erase(it.iterator_); }
    void                             clear() noexcept { storage_.clear(); }
    [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept {
        if (index >= size()) { std::abort(); }
        auto it = storage_.begin();
        std::advance(it, static_cast<std::ptrdiff_t>(index));
        return it->first;
    }
    [[nodiscard]] bool operator==(const node_string_map& other) const { return storage_ == other.storage_; }
};

template <typename T, bool Node>
using sorted_string_map = std::conditional_t<Node, node_string_map<T>, flat_string_map<T>>;

template <typename T>
class ordered_string_map {
private:
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    using stored_entry = std::pair<std::string, T>;
    using storage_type = tsl::ordered_map<std::string, T, string_hash, string_equal, std::allocator<stored_entry>, std::vector<stored_entry>>;
#else
    using index_type = std::unordered_map<std::string, std::size_t, string_hash, string_equal>;
    struct stored_entry {
        const std::string* key;
        std::size_t*       index;
        T                  value;

        template <typename... Args>
        stored_entry(const std::string* key, std::size_t* index, Args&&... args) : key(key),
                                                                                   index(index),
                                                                                   value(std::forward<Args>(args)...) {}
    };
    using storage_type = std::vector<stored_entry>;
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
        using value_type        = std::pair<std::string, T>;
        using reference         = std::pair<const std::string&, std::conditional_t<Const, const T&, T&>>;

        struct pointer {
            reference                      entry;
            [[nodiscard]] const reference* operator->() const noexcept { return &entry; }
        };

        entry_iterator() = default;
        entry_iterator(owner_type* owner, std::size_t index) noexcept : owner_(owner), index_(index) {}
        template <bool OtherConst>
            requires(Const && !OtherConst)
        // NOLINTNEXTLINE(google-explicit-constructor)
        entry_iterator(const entry_iterator<OtherConst>& other) noexcept : owner_(other.owner_),
                                                                           index_(other.index_) {}
        [[nodiscard]] reference operator*() const noexcept {
#if defined(JSONC_USE_TSL_ORDERED_MAP)
            auto it = owner_->storage_.nth(index_);
            return {it.key(), it.value()};
#else
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): dereference requires a valid iterator.
            auto& entry = owner_->storage_[index_];
            return {*entry.key, entry.value};
#endif
        }
        [[nodiscard]] pointer operator->() const noexcept { return {**this}; }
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
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    ordered_string_map(const ordered_string_map&) = default;
#else
    ordered_string_map(const ordered_string_map& other) : index_(other.index_), storage_(other.storage_) {
        for (auto& [key, index] : index_) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): copied index entries refer to copied storage positions.
            auto& entry = storage_[index];
            entry.key   = &key;
            entry.index = &index;
        }
    }
#endif
    ordered_string_map(ordered_string_map&&) noexcept(
        std::is_nothrow_move_constructible_v<storage_type>
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
        && std::is_nothrow_move_constructible_v<index_type>
#endif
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
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return storage_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return storage_.empty(); }
    void                      reserve(std::size_t count) {
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
        index_.reserve(count);
#endif
        storage_.reserve(count);
    }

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
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop bounds each storage index.
        for (auto i = position; i < storage_.size(); ++i) { *storage_[i].index = i; }
#endif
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

private:
    template <typename Key, typename... MappedArgs>
    std::pair<iterator, bool> try_emplace_impl(Key&& key, MappedArgs&&... mapped_args) {
        const auto position = find_index(std::string_view(key));
        if (position != size()) { return {iterator(this, position), false}; }
        std::string owned_key(std::forward<Key>(key));
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        storage_.try_emplace(std::move(owned_key), std::forward<MappedArgs>(mapped_args)...);
#else
        auto index_entry = index_.emplace(std::move(owned_key), position);
        struct rollback_index {
            index_type&                   index;
            typename index_type::iterator entry;
            bool                          active = true;
            ~rollback_index() {
                if (active) { index.erase(entry); }
            }
        } rollback{index_, index_entry.first};
        storage_.emplace_back(&index_entry.first->first, &index_entry.first->second, std::forward<MappedArgs>(mapped_args)...);
        rollback.active = false;
#endif
        return {iterator(this, position), true};
    }

public:
    template <typename... MappedArgs>
    std::pair<iterator, bool> try_emplace(std::string_view key, MappedArgs&&... mapped_args) {
        return try_emplace_impl(key, std::forward<MappedArgs>(mapped_args)...);
    }
    template <typename... MappedArgs>
    std::pair<iterator, bool> try_emplace_owned(std::string&& key, MappedArgs&&... mapped_args) {
        return try_emplace_impl(std::move(key), std::forward<MappedArgs>(mapped_args)...);
    }

    void clear() noexcept {
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
        index_.clear();
#endif
        storage_.clear();
    }

    [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept {
        if (index >= storage_.size()) { std::abort(); }
#if defined(JSONC_USE_TSL_ORDERED_MAP)
        return storage_.nth(index).key();
#else
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked above.
        return *storage_[index].key;
#endif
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
    void swap(ordered_string_map& other) noexcept {
        storage_.swap(other.storage_);
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
        index_.swap(other.index_);
#endif
    }
#if !defined(JSONC_USE_TSL_ORDERED_MAP)
    // Move the potentially allocating index before moving the entry storage.
    index_type index_;
#endif
    storage_type storage_;
};

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail