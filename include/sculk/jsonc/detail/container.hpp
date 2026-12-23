// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "config.hpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <map>
#include <memory>
#include <memory_resource>
#include <optional>
#include <scoped_allocator>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>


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

template <typename Allocator, typename T>
using rebind_allocator_t = typename std::allocator_traits<Allocator>::template rebind_alloc<T>;

template <typename Allocator>
using allocator_string_t = std::basic_string<char, std::char_traits<char>, rebind_allocator_t<Allocator, char>>;

template <typename Allocator>
inline constexpr bool is_polymorphic_allocator = false;

template <typename T>
inline constexpr bool is_polymorphic_allocator<std::pmr::polymorphic_allocator<T>> = true;

template <typename Allocator>
inline constexpr bool is_standard_allocator = false;

template <typename T>
inline constexpr bool is_standard_allocator<std::allocator<T>> = true;

// PMR allocators already propagate to nested objects; wrapping them would supply the allocator twice.
template <typename Allocator, typename T>
using nested_allocator_t = std::conditional_t<
    is_polymorphic_allocator<Allocator> || is_standard_allocator<Allocator>,
    rebind_allocator_t<Allocator, T>,
    std::scoped_allocator_adaptor<rebind_allocator_t<Allocator, T>>>;

template <typename Allocator, typename NestedAllocator>
[[nodiscard]] Allocator root_allocator(const NestedAllocator& alloc) {
    if constexpr (is_polymorphic_allocator<Allocator> || is_standard_allocator<Allocator>) {
        return Allocator(alloc);
    } else {
        return Allocator(alloc.outer_allocator());
    }
}

template <typename T, typename Allocator = std::allocator<std::byte>>
using string_hash_map = std::unordered_map<
    allocator_string_t<Allocator>,
    T,
    string_hash,
    string_equal,
    nested_allocator_t<Allocator, std::pair<const allocator_string_t<Allocator>, T>>>;

template <typename T, typename Allocator = std::allocator<std::byte>>
class sorted_string_map {
    using string_type  = allocator_string_t<Allocator>;
    using entry_type   = std::pair<const string_type, T>;
    using storage_type = std::map<string_type, T, std::less<>, nested_allocator_t<Allocator, entry_type>>;
    storage_type storage_;

public:
    using allocator_type = Allocator;

    sorted_string_map() = default;
    explicit sorted_string_map(const Allocator& alloc) : storage_(typename storage_type::allocator_type(alloc)) {}
    sorted_string_map(const sorted_string_map&) = default;
    sorted_string_map(const sorted_string_map& other, const Allocator& alloc)
    : storage_(other.storage_, typename storage_type::allocator_type(alloc)) {}
    sorted_string_map(sorted_string_map&&) = default;
    sorted_string_map(sorted_string_map&& other, const Allocator& alloc)
    : storage_(std::move(other.storage_), typename storage_type::allocator_type(alloc)) {}
    sorted_string_map& operator=(const sorted_string_map& other) {
        if (this != &other) {
            if constexpr (std::allocator_traits<Allocator>::propagate_on_container_copy_assignment::value) {
                storage_ = other.storage_;
            } else {
                sorted_string_map copy(other, get_allocator());
                storage_.swap(copy.storage_);
            }
        }
        return *this;
    }
    sorted_string_map& operator=(sorted_string_map&& other) noexcept(
        std::allocator_traits<Allocator>::is_always_equal::value
        && (!std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value || std::is_empty_v<Allocator>)
        && std::is_nothrow_move_assignable_v<storage_type>
    ) {
        if (this != &other) {
            if constexpr (!std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value) {
                if (get_allocator() != other.get_allocator()) {
                    sorted_string_map moved(get_allocator());
                    struct source_guard {
                        sorted_string_map& source;
                        ~source_guard() { source.clear(); }
                    } guard{other};
                    for (auto entry : other) { moved.try_emplace(std::string_view(entry.first), std::move(entry.second)); }
                    storage_.swap(moved.storage_);
                    return *this;
                }
            }
            storage_ = std::move(other.storage_);
        }
        return *this;
    }
    [[nodiscard]] allocator_type get_allocator() const { return root_allocator<Allocator>(storage_.get_allocator()); }

    template <bool Const>
    class entry_iterator {
        friend class sorted_string_map;
        template <bool>
        friend class entry_iterator;
        using base_iterator = std::conditional_t<Const, typename storage_type::const_iterator, typename storage_type::iterator>;
        base_iterator iterator_{};
        explicit entry_iterator(base_iterator iterator) : iterator_(std::move(iterator)) {}

    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = std::pair<string_type, T>;
        using reference         = std::pair<const string_type&, std::conditional_t<Const, const T&, T&>>;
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
        it = storage_.try_emplace(it, string_type(key, rebind_allocator_t<Allocator, char>(get_allocator())), std::forward<Args>(args)...);
        return {iterator(it), true};
    }

    template <typename... Args>
    std::pair<iterator, bool> try_emplace_owned(string_type&& key, Args&&... args) {
        auto [it, inserted] = storage_.try_emplace(std::move(key), std::forward<Args>(args)...);
        return {iterator(it), inserted};
    }

    // NOLINTNEXTLINE(performance-unnecessary-value-param): iterator handles are small value objects; keep the standard by-value erase API.
    void                             erase(iterator it) { storage_.erase(it.iterator_); }
    void                             clear() noexcept { storage_.clear(); }
    [[nodiscard]] const string_type& key_index(std::size_t index) const noexcept {
        if (index >= size()) { std::abort(); }
        auto it = storage_.begin();
        std::advance(it, static_cast<std::ptrdiff_t>(index));
        return it->first;
    }
    [[nodiscard]] bool operator==(const sorted_string_map& other) const { return storage_ == other.storage_; }
    void               swap(sorted_string_map& other) {
        if (this == &other) { return; }
        if constexpr (std::allocator_traits<Allocator>::propagate_on_container_swap::value) {
            storage_.swap(other.storage_);
        } else {
            assert(get_allocator() == other.get_allocator());
            storage_.swap(other.storage_);
        }
    }
};

// Ordered indexed storage was developed with reference to TSL ordered-map; see THIRD_PARTY_NOTICES.
template <typename T, typename Allocator = std::allocator<std::byte>>
class ordered_string_map {
    using string_type = allocator_string_t<Allocator>;
    struct stored_entry {
        string_type key;
        T           value;

        stored_entry(string_type&& key, T&& value) : key(std::move(key)), value(std::move(value)) {}
        stored_entry(const stored_entry& other)
            requires(std::is_copy_constructible_v<T>)
        : key(other.key, other.key.get_allocator()),
          value(std::make_obj_using_allocator<T>(Allocator(other.key.get_allocator()), other.value)) {}
        stored_entry(stored_entry&&)                 = default;
        stored_entry& operator=(const stored_entry&) = default;
        stored_entry& operator=(stored_entry&&)      = default;
    };
    struct bucket_entry {
        std::size_t index = 0;
        std::size_t hash  = 0;
    };
    using storage_type = std::vector<stored_entry, rebind_allocator_t<Allocator, stored_entry>>;
    using bucket_type  = std::vector<bucket_entry, rebind_allocator_t<Allocator, bucket_entry>>;

public:
    using allocator_type = Allocator;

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
        using value_type        = std::pair<string_type, T>;
        using reference         = std::pair<const string_type&, std::conditional_t<Const, const T&, T&>>;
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
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): iterator must be valid.
            auto& entry = owner_->storage_[index_];
            return {entry.key, entry.value};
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
    explicit ordered_string_map(const Allocator& alloc) : buckets_(alloc), storage_(alloc) {}
    ordered_string_map(const ordered_string_map& other)
    : ordered_string_map(other, std::allocator_traits<Allocator>::select_on_container_copy_construction(other.get_allocator())) {}
    ordered_string_map(const ordered_string_map& other, const Allocator& alloc) : ordered_string_map(alloc) {
        reserve(other.size());
        for (const auto& entry : other.storage_) {
            string_type key(entry.key, rebind_allocator_t<Allocator, char>(alloc));
            T           value = std::make_obj_using_allocator<T>(alloc, entry.value);
            storage_.emplace_back(std::move(key), std::move(value));
        }
        for (const auto& entry : other.buckets_) {
            if (entry.index != 0) { insert_bucket(buckets_, entry, entry.hash & (buckets_.size() - 1)); }
        }
    }
    ordered_string_map(
        ordered_string_map&& other
    ) noexcept(std::is_nothrow_move_constructible_v<bucket_type> && std::is_nothrow_move_constructible_v<storage_type>)
    : buckets_(std::move(other.buckets_)),
      storage_(std::move(other.storage_)) {
        other.clear();
    }
    ordered_string_map(ordered_string_map&& other, const Allocator& alloc) : ordered_string_map(alloc) {
        if (get_allocator() == other.get_allocator()) {
            bucket_type  buckets(std::move(other.buckets_), buckets_.get_allocator());
            storage_type storage(std::move(other.storage_), storage_.get_allocator());
            buckets_.swap(buckets);
            storage_.swap(storage);
        } else {
            reserve(other.size());
            struct source_guard {
                ordered_string_map& source;
                ~source_guard() { source.clear(); }
            } guard{other};
            for (auto entry : other) { try_emplace(std::string_view(entry.first), std::move(entry.second)); }
        }
        other.clear();
    }
    [[nodiscard]] allocator_type get_allocator() const { return allocator_type(storage_.get_allocator()); }
    ordered_string_map&          operator=(const ordered_string_map& other) {
        if (this != &other) {
            if constexpr (std::allocator_traits<Allocator>::propagate_on_container_copy_assignment::value) {
                buckets_ = other.buckets_;
                storage_ = other.storage_;
            } else {
                ordered_string_map copy(other, get_allocator());
                swap_storage(copy);
            }
        }
        return *this;
    }
    ordered_string_map& operator=(ordered_string_map&& other) noexcept(
        (std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value || std::allocator_traits<Allocator>::is_always_equal::value)
        && std::is_nothrow_move_assignable_v<bucket_type> && std::is_nothrow_move_assignable_v<storage_type>
    ) {
        if (this != &other) {
            if constexpr (!std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value) {
                if (get_allocator() != other.get_allocator()) {
                    ordered_string_map moved(get_allocator());
                    moved.reserve(other.size());
                    struct source_guard {
                        ordered_string_map& source;
                        ~source_guard() { source.clear(); }
                    } guard{other};
                    for (auto entry : other) { moved.try_emplace(std::string_view(entry.first), std::move(entry.second)); }
                    swap_storage(moved);
                    return *this;
                }
            }
            buckets_ = std::move(other.buckets_);
            storage_ = std::move(other.storage_);
            other.clear();
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return storage_.size(); }
    [[nodiscard]] bool        empty() const noexcept { return storage_.empty(); }
    void                      reserve(std::size_t count) {
        ensure_capacity(count);
        if constexpr (std::is_nothrow_move_constructible_v<stored_entry> || std::is_copy_constructible_v<stored_entry>) {
            storage_.reserve(count);
        } else {
            struct guard_type {
                ordered_string_map& self;
                bool                active = true;
                ~guard_type() {
                    if (active) { self.clear(); }
                }
            } guard{*this};
            storage_.reserve(count);
            guard.active = false;
        }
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
    [[nodiscard]] iterator               find(std::string_view key) noexcept { return iterator(this, find_index(key)); }
    [[nodiscard]] const_iterator         find(std::string_view key) const noexcept { return const_iterator(this, find_index(key)); }
    [[nodiscard]] bool                   contains(std::string_view key) const noexcept { return find_index(key) != size(); }

    template <typename... Args>
    std::pair<iterator, bool> try_emplace(std::string_view key, Args&&... args) {
        return try_emplace_impl(key, std::forward<Args>(args)...);
    }
    template <typename... Args>
    std::pair<iterator, bool> try_emplace_owned(string_type&& key, Args&&... args) {
        return try_emplace_impl(std::move(key), std::forward<Args>(args)...);
    }
    [[nodiscard]] bool erase(std::string_view key) {
        const auto result = find_slot(key, string_hash{}(key));
        if (!result.found) { return false; }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): find_slot returned a live bucket.
        const auto position = buckets_[result.slot].index - 1;
        struct guard_type {
            ordered_string_map& self;
            bool                active = true;
            ~guard_type() {
                if (active) { self.clear(); }
            }
        } guard{*this};
        erase_bucket(result.slot);
        storage_.erase(storage_.begin() + static_cast<typename storage_type::difference_type>(position));
        if (position != size()) {
            for (auto& bucket : buckets_) {
                if (bucket.index > position + 1) { --bucket.index; }
            }
        }
        guard.active = false;
        return true;
    }
    void clear() noexcept {
        storage_.clear();
        std::fill(buckets_.begin(), buckets_.end(), bucket_entry{});
    }
    [[nodiscard]] const string_type& key_index(std::size_t index) const noexcept {
        if (index >= size()) { std::abort(); }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked above; avoid a redundant check.
        return storage_[index].key;
    }
    [[nodiscard]] bool operator==(const ordered_string_map& other) const { return std::equal(cbegin(), cend(), other.cbegin(), other.cend()); }
    void               swap(ordered_string_map& other) {
        if (this == &other) { return; }
        if constexpr (std::allocator_traits<Allocator>::propagate_on_container_swap::value) {
            buckets_.swap(other.buckets_);
            storage_.swap(other.storage_);
        } else {
            assert(get_allocator() == other.get_allocator());
            buckets_.swap(other.buckets_);
            storage_.swap(other.storage_);
        }
    }

private:
    [[noreturn]] static void capacity_error() {
#ifndef JSONC_NO_EXCEPTION
        throw std::length_error("ordered map capacity exceeds its maximum size");
#else
        std::abort();
#endif
    }
    static void insert_bucket(bucket_type& buckets, bucket_entry entry, std::size_t slot) noexcept {
        const auto mask     = buckets.size() - 1;
        auto       distance = (slot - (entry.hash & mask)) & mask;
        while (true) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): mask bounds the slot.
            auto& current = buckets[slot];
            if (current.index == 0) {
                current = entry;
                return;
            }
            const auto current_distance = (slot - (current.hash & mask)) & mask;
            if (distance > current_distance) {
                std::swap(entry, current);
                distance = current_distance;
            }
            slot = (slot + 1) & mask;
            ++distance;
        }
    }
    void ensure_capacity(std::size_t count) {
        if (count > storage_.max_size()) { capacity_error(); }
        if (count <= buckets_.size() - buckets_.size() / 4) { return; }
        std::size_t capacity = buckets_.empty() ? 8 : buckets_.size();
        if (capacity > buckets_.max_size()) { capacity_error(); }
        while (count > capacity - capacity / 4) {
            if (capacity > buckets_.max_size() / 2) { capacity_error(); }
            capacity *= 2;
        }
        bucket_type buckets(capacity, bucket_entry{}, buckets_.get_allocator());
        for (const auto& entry : buckets_) {
            if (entry.index != 0) { insert_bucket(buckets, entry, entry.hash & (capacity - 1)); }
        }
        buckets_.swap(buckets);
    }
    void erase_bucket(std::size_t hole) noexcept {
        const auto mask = buckets_.size() - 1;
        auto       slot = (hole + 1) & mask;
        while (true) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): mask bounds the slot.
            const auto& entry = buckets_[slot];
            if (entry.index == 0 || ((slot - (entry.hash & mask)) & mask) == 0) { break; }
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): hole is bounded by mask.
            buckets_[hole] = entry;
            hole           = slot;
            slot           = (slot + 1) & mask;
        }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): hole is bounded by mask.
        buckets_[hole] = {};
    }
    struct lookup_result {
        std::size_t slot;
        bool        found;
    };
    [[nodiscard]] lookup_result find_slot(std::string_view key, std::size_t hash) const noexcept {
        if (buckets_.empty()) { return {0, false}; }
        const auto  mask     = buckets_.size() - 1;
        auto        slot     = hash & mask;
        std::size_t distance = 0;
        while (true) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): mask bounds the slot.
            const auto& entry = buckets_[slot];
            if (entry.index == 0) { return {slot, false}; }
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): buckets refer to live entries.
            if (entry.hash == hash && std::string_view(storage_[entry.index - 1].key) == key) { return {slot, true}; }
            if (distance > ((slot - (entry.hash & mask)) & mask)) { return {slot, false}; }
            slot = (slot + 1) & mask;
            ++distance;
        }
    }
    [[nodiscard]] std::size_t find_index(std::string_view key) const noexcept {
        const auto result = find_slot(key, string_hash{}(key));
        if (!result.found) { return size(); }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): find_slot returned a live bucket.
        return buckets_[result.slot].index - 1;
    }
    template <typename Key, typename... Args>
    std::pair<iterator, bool> try_emplace_impl(Key&& key, Args&&... args) {
        const auto hash   = string_hash{}(std::string_view(key));
        const auto result = find_slot(std::string_view(key), hash);
        if (result.found) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): find_slot returned a live bucket.
            return {iterator(this, buckets_[result.slot].index - 1), false};
        }
        if (size() == storage_.max_size()) { capacity_error(); }
        string_type owned_key(std::forward<Key>(key), rebind_allocator_t<Allocator, char>(get_allocator()));
        T           value            = std::make_obj_using_allocator<T>(get_allocator(), std::forward<Args>(args)...);
        const auto  old_bucket_count = buckets_.size();
        ensure_capacity(size() + 1);
        if constexpr (std::is_nothrow_move_constructible_v<stored_entry> || std::is_copy_constructible_v<stored_entry>) {
            storage_.emplace_back(std::move(owned_key), std::move(value));
        } else {
            struct guard_type {
                ordered_string_map& self;
                bool                active = true;
                ~guard_type() {
                    if (active) { self.clear(); }
                }
            } guard{*this};
            storage_.emplace_back(std::move(owned_key), std::move(value));
            guard.active = false;
        }
        const auto position = size() - 1;
        const auto slot     = buckets_.size() == old_bucket_count ? result.slot : hash & (buckets_.size() - 1);
        insert_bucket(buckets_, bucket_entry{position + 1, hash}, slot);
        return {iterator(this, position), true};
    }
    void swap_storage(ordered_string_map& other) noexcept {
        buckets_.swap(other.buckets_);
        storage_.swap(other.storage_);
    }
    bucket_type  buckets_;
    storage_type storage_;
};

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE::detail