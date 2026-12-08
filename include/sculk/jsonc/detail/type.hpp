// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "container.hpp"
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <variant>
#include <vector>

namespace sculk::jsonc {
inline namespace abi_v1_4_1 {

/// Discriminator for the stored JSON value, corresponding to type_variant alternatives.
enum class value_type : std::uint8_t {
    null                        = 0, ///< Null.
    boolean                     = 1, ///< Boolean.
    number_integer_signed       = 2, ///< Signed 64-bit integer.
    number_integer_unsigned     = 3, ///< Unsigned 64-bit integer.
    number_floating_point       = 4, ///< Long double.
    string                      = 5, ///< Owned string.
    object                      = 6, ///< Object.
    array                       = 7, ///< Array.
    number_big_integer          = 8, ///< Integer stored as text.
    number_high_precision_float = 9, ///< Floating-point number stored as text.
};

namespace detail {

/// Non-string bounded array or type with member begin/end.
template <typename T>
concept is_range_loopable = !std::is_constructible_v<std::string, T> && (std::is_bounded_array_v<std::remove_cvref_t<T>> || requires(T t) {
    t.begin();
    t.end();
});
/// Range without a mapped_type, treated as array-like for conversion.
template <typename T>
concept is_array_like = is_range_loopable<T> && !requires { typename std::remove_cvref_t<T>::mapped_type; };
/// Range with key_type and mapped_type, treated as object-like for conversion.
template <typename T>
concept is_object_like = is_range_loopable<T> && requires {
    typename std::remove_cvref_t<T>::key_type;
    typename std::remove_cvref_t<T>::mapped_type;
};
/// Default-emplace alternative @p idx in @p v using the supplied index sequence; return false if out of range.
template <typename Var, std::size_t... Is>
constexpr bool emplace_variant_impl(Var& v, std::size_t idx, std::index_sequence<Is...>) noexcept {
    using emplace_func             = void (*)(Var&);
    constexpr emplace_func table[] = {+[](Var& var) { var.template emplace<Is>(); }...};
    if (idx >= sizeof...(Is)) { return false; }
    table[idx](v);
    return true;
}
/// Default-emplace alternative @p idx in @p v; return false if out of range.
template <typename Var>
constexpr bool emplace_variant(Var& v, std::size_t idx) noexcept {
    constexpr std::size_t N = std::variant_size_v<std::remove_reference_t<Var>>;
    return emplace_variant_impl(v, idx, std::make_index_sequence<N>{});
}

/// Owned textual representation of an integer; construction does not validate the text.
struct basic_big_integer {
    /// Construct with empty text.
    basic_big_integer() noexcept = default;
    /// Copy the representation from @p val.
    basic_big_integer(std::string_view val) noexcept : view_(val) {}
    /// Compare representations as strings, not as numeric values.
    bool        operator==(const basic_big_integer& other) const noexcept { return view_ == other.view_; }
    /// Owned representation.
    std::string view_;
};

/// Owned textual representation of a float; construction does not validate the text.
struct basic_high_precision_float {
    /// Construct with empty text.
    basic_high_precision_float() noexcept = default;
    /// Copy the representation from @p val.
    basic_high_precision_float(std::string_view val) noexcept : view_(val) {}
    /// Compare representations as strings, not as numeric values.
    bool        operator==(const basic_high_precision_float& other) const noexcept { return view_ == other.view_; }
    /// Owned representation.
    std::string view_;
};

/**
 * JSON value with configurable object ordering and comment storage.
 * @tparam JsoncIsOrdered Preserve object insertion order rather than sorting keys.
 * @tparam JsoncAllowComments Store comments and enable comment APIs.
 *
 * JSONC_RESULT operations report errors by exception, std::expected, or abort,
 * depending on configuration. References and iterators borrow this value and
 * can be invalidated by destruction or mutations of their underlying storage.
 */
template <bool JsoncIsOrdered, bool JsoncAllowComments>
class basic_jsonc {
public:
    /// Object storage. Iteration yields key/value pairs in the configured order.
    class basic_object {
    public:
        using map_type               = std::conditional_t<JsoncIsOrdered, ordered_string_map<basic_jsonc>, string_map<basic_jsonc>>; ///< Underlying map.
        using jsonc_type             = basic_jsonc; ///< Member value type.
        using iterator               = map_type::iterator; ///< Mutable member iterator.
        using const_iterator         = map_type::const_iterator; ///< Const member iterator.
        using reverse_iterator       = map_type::reverse_iterator; ///< Mutable reverse member iterator.
        using const_reverse_iterator = map_type::const_reverse_iterator; ///< Const reverse member iterator.

    public:
        /// Construct an empty object.
        basic_object() = default;
        /// Construct from @p val; for duplicate keys the first value is retained.
        basic_object(std::initializer_list<std::pair<std::string, basic_jsonc>> val);

        /// Return the value at @p index, inserting null if absent.
        [[nodiscard]] basic_jsonc& operator[](std::string_view index);
        /// Return the value at @p index; report an error if absent.
        [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](std::string_view index) const;

        /// Return the value at @p index; report an error if absent.
        [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::string_view index);
        /// Return the value at @p index, inserting a copy of @p default_value if absent.
        [[nodiscard]] basic_jsonc& at(std::string_view index, const basic_jsonc& default_value);
        /// Return the value at @p index; report an error if absent.
        [[nodiscard]] JSONC_RESULT(const basic_jsonc&) at(std::string_view index) const;

        /// Return whether @p index is present.
        [[nodiscard]] bool contains(std::string_view index) const noexcept;
        /// Return whether @p index is present and has @p type.
        [[nodiscard]] bool contains(std::string_view index, value_type type) const noexcept;

        /// Erase @p index and its key comments; return whether a value was erased.
        bool erase(std::string_view index) noexcept;

        /// Return whether the object has no members.
        [[nodiscard]] bool empty() const noexcept;

        /// Remove all members and key comments.
        void clear() noexcept;

        /// Return the number of members.
        [[nodiscard]] std::size_t size() const noexcept;

        /// Serialize the object; options have the same meaning as basic_jsonc::dump().
        [[nodiscard]] std::string
        dump(int indent = 4, bool ensure_ascii = false, bool ignore_comments = false, bool multi_line_comments_format = true) const;

        /// Return the key at iteration position @p index; @p index must be less than size().
        [[nodiscard]] const std::string& key_index(std::size_t index) const noexcept;

        /// Return the mutable beginning of the member range.
        [[nodiscard]] iterator begin() noexcept;
        /// Return the mutable end of the member range.
        [[nodiscard]] iterator end() noexcept;

        /// Return the const beginning of the member range.
        [[nodiscard]] const_iterator begin() const noexcept;
        /// Return the const end of the member range.
        [[nodiscard]] const_iterator end() const noexcept;

        /// Return the const beginning of the member range.
        [[nodiscard]] const_iterator cbegin() const noexcept;
        /// Return the const end of the member range.
        [[nodiscard]] const_iterator cend() const noexcept;

        /// Return the mutable beginning of the reverse member range.
        [[nodiscard]] reverse_iterator rbegin() noexcept;
        /// Return the mutable end of the reverse member range.
        [[nodiscard]] reverse_iterator rend() noexcept;

        /// Return the const beginning of the reverse member range.
        [[nodiscard]] const_reverse_iterator rbegin() const noexcept;
        /// Return the const end of the reverse member range.
        [[nodiscard]] const_reverse_iterator rend() const noexcept;

        /// Return the const beginning of the reverse member range.
        [[nodiscard]] const_reverse_iterator crbegin() const noexcept;
        /// Return the const end of the reverse member range.
        [[nodiscard]] const_reverse_iterator crend() const noexcept;

        /// Merge each member of @p other recursively; @p merge_list enables array union.
        void merge_patch(const basic_object& other, bool merge_list = false);
        /// As above, reporting a type error if @p other is not an object.
        JSONC_RESULT(void) merge_patch(const basic_jsonc& other, bool merge_list = false);

        /// Copy comments from matching members of @p other, recursively for objects.
        void merge_comments(const basic_object& other)
            requires(JsoncAllowComments);
        /// Move member key/value comments before keys and process nested values.
        void move_comments_to_before()
            requires(JsoncAllowComments);

        /// Compare member storage with @p other; key comments are ignored.
        [[nodiscard]] bool operator==(const basic_object& other) const;
        /// Compare with @p other if it holds an object; otherwise return false.
        [[nodiscard]] bool operator==(const basic_jsonc& other) const;

        /**
         * @name Key comments
         * Available only when comments are enabled. The index identifies a key;
         * before/after refers to the position relative to that key. Mutable
         * reference access creates a comment record even for an absent key;
         * const access and get operations report an error if no record exists.
         * Returned references borrow the object and may be invalidated by mutation.
         * @{
         */
        /// Return whether @p index has any before-key comments.
        [[nodiscard]] bool has_key_before_comments(std::string_view index) const noexcept
            requires(JsoncAllowComments);
        /// Return whether @p index has any after-key comments.
        [[nodiscard]] bool has_key_after_comments(std::string_view index) const noexcept
            requires(JsoncAllowComments);

        /// Return a mutable reference to the before-key comments for @p index.
        [[nodiscard]] std::vector<std::string>& key_before_comments(std::string_view index)
            requires(JsoncAllowComments);
        /// Return a const reference to the before-key comments for @p index.
        [[nodiscard]] JSONC_RESULT(const std::vector<std::string>&) key_before_comments(std::string_view index) const
            requires(JsoncAllowComments);

        /// Return a mutable reference to the after-key comments for @p index.
        [[nodiscard]] std::vector<std::string>& key_after_comments(std::string_view index)
            requires(JsoncAllowComments);
        /// Return a const reference to the after-key comments for @p index.
        [[nodiscard]] JSONC_RESULT(const std::vector<std::string>&) key_after_comments(std::string_view index) const
            requires(JsoncAllowComments);

        /// Return a copy of the before-key comments for @p index.
        [[nodiscard]] JSONC_RESULT(std::vector<std::string>) get_key_before_comments(std::string_view index) const
            requires(JsoncAllowComments);
        /// Return a copy of the after-key comments for @p index.
        [[nodiscard]] JSONC_RESULT(std::vector<std::string>) get_key_after_comments(std::string_view index) const
            requires(JsoncAllowComments);

        /// Copy the before-key comment at @p comment_index; report an error if out of range.
        [[nodiscard]] JSONC_RESULT(std::string) get_key_before_comment(std::string_view index, std::size_t comment_index) const
            requires(JsoncAllowComments);
        /// Copy the after-key comment at @p comment_index; report an error if out of range.
        [[nodiscard]] JSONC_RESULT(std::string) get_key_after_comment(std::string_view index, std::size_t comment_index) const
            requires(JsoncAllowComments);

        /// Replace before-key @p comments; return false if @p index is not a member.
        bool set_key_before_comments(std::string_view index, const std::vector<std::string>& comments)
            requires(JsoncAllowComments);
        /// Replace after-key @p comments; return false if @p index is not a member.
        bool set_key_after_comments(std::string_view index, const std::vector<std::string>& comments)
            requires(JsoncAllowComments);

        /// Append nonempty lines of @p comment before @p index; return false if the key is absent.
        bool add_key_before_comment(std::string_view index, std::string_view comment)
            requires(JsoncAllowComments);
        /// Append nonempty lines of @p comment after @p index; return false if the key is absent.
        bool add_key_after_comment(std::string_view index, std::string_view comment)
            requires(JsoncAllowComments);

        /// Clear before-key comments for @p index, if a record exists.
        void clear_key_before_comments(std::string_view index)
            requires(JsoncAllowComments);
        /// Clear after-key comments for @p index, if a record exists.
        void clear_key_after_comments(std::string_view index)
            requires(JsoncAllowComments);

        /// Remove a before-key comment by @p comment_index; see implementation caveat below.
        /// @warning The current implementation passes a before-comment iterator to after-comment erase.
        bool remove_key_before_comment(std::string_view index, std::size_t comment_index)
            requires(JsoncAllowComments);
        /// Remove the after-key comment at @p comment_index; return false if unavailable.
        bool remove_key_after_comment(std::string_view index, std::size_t comment_index)
            requires(JsoncAllowComments);

        /// Return the before-key comment count for @p index, or zero without a record.
        [[nodiscard]] std::size_t key_before_comments_size(std::string_view index) const noexcept
            requires(JsoncAllowComments);
        /// Return the after-key comment count for @p index, or zero without a record.
        [[nodiscard]] std::size_t key_after_comments_size(std::string_view index) const noexcept
            requires(JsoncAllowComments);
        /// @}

    private:
        struct key_comments {
            std::vector<std::string> before_comments_{};
            std::vector<std::string> after_comments_{};
        };
        using key_comments_map_type = std::conditional_t<JsoncAllowComments, string_hash_map<key_comments>, std::monostate>;
        template <bool O, bool A>
        friend class basic_jsonc;
        map_type                                    storage_{};
        [[no_unique_address]] key_comments_map_type key_comments_{};
    };

    /// Array storage backed by a vector; vector invalidation rules apply.
    class basic_array {
    public:
        using jsonc_type             = basic_jsonc; ///< Element type.
        using iterator               = std::vector<basic_jsonc>::iterator; ///< Mutable element iterator.
        using const_iterator         = std::vector<basic_jsonc>::const_iterator; ///< Const element iterator.
        using reverse_iterator       = std::vector<basic_jsonc>::reverse_iterator; ///< Mutable reverse iterator.
        using const_reverse_iterator = std::vector<basic_jsonc>::const_reverse_iterator; ///< Const reverse iterator.

    public:
        /// Construct an empty array.
        basic_array() = default;
        /// Construct an array containing copies of @p val.
        basic_array(std::initializer_list<basic_jsonc> val);

        /// Return element @p index without bounds checking; index must be less than size().
        [[nodiscard]] constexpr basic_jsonc& operator[](std::size_t index) noexcept;
        /// Return element @p index without bounds checking; index must be less than size().
        [[nodiscard]] constexpr JSONC_RESULT(const basic_jsonc&) operator[](std::size_t index) const noexcept;

        /// Return element @p index, reporting an out-of-range error if absent.
        [[nodiscard]] constexpr JSONC_RESULT(basic_jsonc&) at(std::size_t index);
        /// Return element @p index, reporting an out-of-range error if absent.
        [[nodiscard]] constexpr JSONC_RESULT(const basic_jsonc&) at(std::size_t index) const;

        /// Return the element count.
        [[nodiscard]] constexpr std::size_t size() const noexcept;

        /// Remove all elements.
        void clear() noexcept;

        /// Return whether the array has no elements.
        [[nodiscard]] constexpr bool empty() const noexcept;

        /// Append a copy of @p val.
        void push_back(const basic_jsonc& val);
        /// Append @p val by move.
        void push_back(basic_jsonc&& val);

        /// Erase element @p where; return false if out of range.
        bool erase(std::size_t where);
        /// Erase [@p first, @p last); return false unless first < last < size().
        bool erase(std::size_t first, std::size_t last);

        /// Return the first element; the array must not be empty.
        [[nodiscard]] const basic_jsonc& front() const noexcept;
        /// Return the first element; the array must not be empty.
        [[nodiscard]] basic_jsonc&       front() noexcept;

        /// Return the last element; the array must not be empty.
        [[nodiscard]] const basic_jsonc& back() const noexcept;
        /// Return the last element; the array must not be empty.
        [[nodiscard]] basic_jsonc&       back() noexcept;

        /// Erase the element at valid iterator @p where; return the following iterator.
        iterator erase(const_iterator where);
        /// Erase valid iterator range [@p first, @p last); return the following iterator.
        iterator erase(const_iterator first, const_iterator last);

        /// Serialize the array; options have the same meaning as basic_jsonc::dump().
        [[nodiscard]] std::string
        dump(int indent = 4, bool ensure_ascii = false, bool ignore_comments = false, bool multi_line_comments_format = true) const;

        /// Return the mutable beginning of the element range.
        [[nodiscard]] iterator begin() noexcept;
        /// Return the mutable end of the element range.
        [[nodiscard]] iterator end() noexcept;

        /// Return the const beginning of the element range.
        [[nodiscard]] const_iterator begin() const noexcept;
        /// Return the const end of the element range.
        [[nodiscard]] const_iterator end() const noexcept;

        /// Return the const beginning of the element range.
        [[nodiscard]] const_iterator cbegin() const noexcept;
        /// Return the const end of the element range.
        [[nodiscard]] const_iterator cend() const noexcept;

        /// Return the mutable beginning of the reverse element range.
        [[nodiscard]] reverse_iterator rbegin() noexcept;
        /// Return the mutable end of the reverse element range.
        [[nodiscard]] reverse_iterator rend() noexcept;

        /// Return the const beginning of the reverse element range.
        [[nodiscard]] const_reverse_iterator rbegin() const noexcept;
        /// Return the const end of the reverse element range.
        [[nodiscard]] const_reverse_iterator rend() const noexcept;

        /// Return the const beginning of the reverse element range.
        [[nodiscard]] const_reverse_iterator crbegin() const noexcept;
        /// Return the const end of the reverse element range.
        [[nodiscard]] const_reverse_iterator crend() const noexcept;

        /// Append values from @p other that are not already equal to an element.
        void merge_patch(const basic_array& other);
        /// As above; report a type error if @p other is not an array.
        JSONC_RESULT(void) merge_patch(const basic_jsonc& other);

        /// Copy value comments from @p other to the first equal element, if any.
        void merge_comments(const basic_array& other)
            requires(JsoncAllowComments);
        /// Append each immediate element's after-comments to its before-comments.
        void move_comments_to_before()
            requires(JsoncAllowComments);

        /// Compare the elements of @p other in order.
        [[nodiscard]] bool operator==(const basic_array& other) const;
        /// Compare elements if @p other is an array; otherwise return false.
        [[nodiscard]] bool operator==(const basic_jsonc& other) const;

    private:
        template <bool O, bool A>
        friend class basic_jsonc;
        std::vector<basic_jsonc> storage_{};
    };

public:
    /// Variant containing the internal representation selected by value_type.
    using type_variant = std::variant<
        std::monostate,
        bool,
        std::int64_t,
        std::uint64_t,
        long double,
        std::string,
        basic_object,
        basic_array,
        basic_big_integer,
        basic_high_precision_float>;

    /// Object representation for this value configuration.
    using object_type = basic_object;
    /// Array representation for this value configuration.
    using array_type  = basic_array;

public:
    /// Iterator over values: object member values, array elements, or a single non-null scalar.
    template <bool IteratorIsConst, bool IteratorReverse>
    class basic_iterator {
    public:
        using reference = std::conditional_t<IteratorIsConst, const basic_jsonc, basic_jsonc>&; ///< Referenced value type.
        using pointer   = std::add_pointer_t<reference>; ///< Pointer to value.

    private:
        friend class basic_jsonc;
        using IteratorType = std::conditional_t<
            IteratorIsConst,
            std::variant<
                const basic_jsonc*,
                std::conditional_t<IteratorReverse, typename basic_object::const_reverse_iterator, typename basic_object::const_iterator>,
                std::conditional_t<IteratorReverse, typename basic_array::const_reverse_iterator, typename basic_array::const_iterator>>,
            std::variant<
                basic_jsonc*,
                std::conditional_t<IteratorReverse, typename basic_object::reverse_iterator, typename basic_object::iterator>,
                std::conditional_t<IteratorReverse, typename basic_array::reverse_iterator, typename basic_array::iterator>>>;
        IteratorType iterator_;

        /// Build the beginning iterator for @p var, in reverse order when Reserve is true.
        template <bool Reserve>
        [[nodiscard]] static basic_iterator make_begin(auto& var) noexcept {
            basic_iterator result{};
            std::visit(
                [&](auto& val) {
                    using T = std::decay_t<decltype(val)>;
                    if constexpr (std::is_same_v<T, basic_object>) {
                        if constexpr (Reserve) {
                            result.iterator_.template emplace<1>(val.rbegin());
                        } else {
                            result.iterator_.template emplace<1>(val.begin());
                        }
                    } else if constexpr (std::is_same_v<T, basic_array>) {
                        if constexpr (Reserve) {
                            result.iterator_.template emplace<2>(val.rbegin());
                        } else {
                            result.iterator_.template emplace<2>(val.begin());
                        }
                    } else if constexpr (std::is_same_v<T, std::monostate>) {
                        result.iterator_.template emplace<0>(std::addressof(var) + 1);
                    } else {
                        result.iterator_.template emplace<0>(std::addressof(var));
                    }
                },
                var.storage_
            );
            return result;
        }

        /// Build the end iterator for @p var, in reverse order when Reserve is true.
        template <bool Reserve>
        [[nodiscard]] static basic_iterator make_end(auto& var) noexcept {
            basic_iterator result{};
            std::visit(
                [&](auto& val) {
                    using T = std::decay_t<decltype(val)>;
                    if constexpr (std::is_same_v<T, basic_object>) {
                        if constexpr (Reserve) {
                            result.iterator_.template emplace<1>(val.rend());
                        } else {
                            result.iterator_.template emplace<1>(val.end());
                        }
                    } else if constexpr (std::is_same_v<T, basic_array>) {
                        if constexpr (Reserve) {
                            result.iterator_.template emplace<2>(val.rend());
                        } else {
                            result.iterator_.template emplace<2>(val.end());
                        }
                    } else {
                        result.iterator_.template emplace<0>(std::addressof(var) + 1);
                    }
                },
                var.storage_
            );
            return result;
        }

    public:
        /// Return the current value; the iterator must be dereferenceable.
        [[nodiscard]] reference operator*() const noexcept {
            return std::visit(
                [](auto& val) -> reference {
                    using T          = std::decay_t<decltype(val)>;
                    using ObjectType = std::conditional_t<
                        IteratorIsConst,
                        std::conditional_t<IteratorReverse, typename basic_object::const_reverse_iterator, typename basic_object::const_iterator>,
                        std::conditional_t<IteratorReverse, typename basic_object::reverse_iterator, typename basic_object::iterator>>;
                    if constexpr (std::is_same_v<T, ObjectType>) {
                        return val->second;
                    } else {
                        return *val;
                    }
                },
                iterator_
            );
        }

        /// Return a pointer to the current value; the iterator must be dereferenceable.
        [[nodiscard]] pointer operator->() const noexcept { return std::addressof(**this); }

        /// Advance and return this iterator.
        basic_iterator& operator++() noexcept {
            std::visit([](auto& val) { ++val; }, iterator_);
            return *this;
        }

        /// Advance and return the previous iterator.
        basic_iterator operator++(int) noexcept {
            basic_iterator tmp = *this;
            ++*this;
            return tmp;
        }

        /// Retreat and return this iterator.
        basic_iterator& operator--() noexcept {
            std::visit([](auto& val) { --val; }, iterator_);
            return *this;
        }

        /// Retreat and return the previous iterator.
        basic_iterator operator--(int) noexcept {
            basic_iterator tmp = *this;
            --*this;
            return tmp;
        }

        /// Return whether this iterator equals @p r.
        [[nodiscard]] bool operator==(basic_iterator const& r) const noexcept { return this->iterator_ == r.iterator_; }
    };

    /// Borrowed mutable object range returned by items(); the object must outlive it.
    class iterator_proxy {
    public:
        /// Return the beginning of the borrowed member range.
        basic_object::iterator begin() noexcept { return self_.begin(); }
        /// Return the end of the borrowed member range.
        basic_object::iterator end() noexcept { return self_.end(); }

    private:
        friend class basic_jsonc;
        basic_object& self_;
        /// Borrow the object @p self.
        iterator_proxy(basic_object& self) : self_(self) {}
    };

    /// Borrowed const object range returned by items(); the object must outlive it.
    class const_iterator_proxy {
    public:
        /// Return the beginning of the borrowed const member range.
        basic_object::const_iterator begin() const noexcept { return self_.begin(); }
        /// Return the end of the borrowed const member range.
        basic_object::const_iterator end() const noexcept { return self_.end(); }

    private:
        friend class basic_jsonc;
        const basic_object& self_;
        /// Borrow the object @p self.
        const_iterator_proxy(const basic_object& self) : self_(self) {}
    };

public:
    using iterator               = basic_iterator<false, false>; ///< Mutable value iterator.
    using const_iterator         = basic_iterator<true, false>; ///< Const value iterator.
    using reverse_iterator       = basic_iterator<false, true>; ///< Mutable reverse value iterator.
    using const_reverse_iterator = basic_iterator<true, true>; ///< Const reverse value iterator.

public:
    /// Construct null.
    [[nodiscard]] basic_jsonc() = default;

    /// Default-construct the alternative selected by @p type; an invalid discriminator leaves null.
    [[nodiscard]] constexpr basic_jsonc(value_type type) noexcept { emplace_variant(storage_, static_cast<std::size_t>(type)); };

    /// Construct null.
    [[nodiscard]] constexpr basic_jsonc(std::nullptr_t) noexcept : storage_(std::monostate()) {};

    /// Construct a boolean from @p val.
    [[nodiscard]] constexpr basic_jsonc(bool val) noexcept : storage_(val) {};

    /// Store @p val as a signed 64-bit integer.
    template <std::signed_integral T>
    [[nodiscard]] constexpr basic_jsonc(T val) noexcept : storage_(static_cast<std::int64_t>(val)) {};

    /// Store @p val as an unsigned 64-bit integer.
    template <std::unsigned_integral T>
        requires(!std::same_as<T, bool>)
    [[nodiscard]] constexpr basic_jsonc(T val) noexcept : storage_(static_cast<std::uint64_t>(val)){};

    /// Copy @p val into owned string storage.
    [[nodiscard]] constexpr basic_jsonc(std::string_view val) noexcept : storage_(std::string(val)) {};
    /// Copy @p val into owned string storage.
    [[nodiscard]] constexpr basic_jsonc(const std::string& val) noexcept : storage_(val) {};

    /// Store @p val as a long double.
    [[nodiscard]] constexpr basic_jsonc(double val) noexcept : storage_(static_cast<long double>(val)) {};
    /// Round @p val to six decimal places and store it as a long double.
    [[nodiscard]] constexpr basic_jsonc(float val) noexcept : storage_(static_cast<long double>(std::round(val * 1e6) / 1e6)) {};
    /// Store @p val as a long double.
    [[nodiscard]] constexpr basic_jsonc(long double val) noexcept : storage_(val) {};

    /// Copy the first N-1 characters of @p val into a string.
    template <std::size_t N>
    [[nodiscard]] constexpr basic_jsonc(char const (&val)[N]) noexcept : storage_(std::string{val, N - 1}) {}

    /// Copy object @p val.
    [[nodiscard]] constexpr basic_jsonc(const basic_object& val) noexcept : storage_(val) {};
    /// Copy array @p val.
    [[nodiscard]] constexpr basic_jsonc(const basic_array& val) noexcept : storage_(val) {};
    /// Copy the textual big integer @p val.
    [[nodiscard]] constexpr basic_jsonc(const basic_big_integer& val) noexcept : storage_(val) {};
    /// Copy the textual high-precision float @p val.
    [[nodiscard]] constexpr basic_jsonc(const basic_high_precision_float& val) noexcept : storage_(val) {};

    /// Construct an object from @p val; duplicate keys retain their first value.
    [[nodiscard]] constexpr basic_jsonc(std::initializer_list<std::pair<std::string, basic_jsonc>> val) noexcept
    : storage_(std::in_place_type<basic_object>, val) {}

    /// Copy @p other, converting object/array representations to this configuration.
    template <bool IsOrdered, bool AllowComments>
    [[nodiscard]] constexpr basic_jsonc(const basic_jsonc<IsOrdered, AllowComments>& other) noexcept;

    /// Construct from @p other using the conversion for this configuration.
    template <bool IsOrdered, bool AllowComments>
    [[nodiscard]] constexpr basic_jsonc(basic_jsonc<IsOrdered, AllowComments>&& other) noexcept;

    /// Copy-assign from @p other and return this value.
    template <bool IsOrdered, bool AllowComments>
    constexpr basic_jsonc& operator=(const basic_jsonc<IsOrdered, AllowComments>& other) noexcept;

    /// Assign from @p other using the conversion for this configuration; return this value.
    template <bool IsOrdered, bool AllowComments>
    constexpr basic_jsonc& operator=(basic_jsonc<IsOrdered, AllowComments>&& other) noexcept;

    /// Replace the value with a default-constructed @p type; invalid discriminators leave it unchanged.
    constexpr void emplace(value_type type) noexcept { emplace_variant(storage_, static_cast<std::size_t>(type)); }

    /// Return the active value discriminator.
    [[nodiscard]] constexpr value_type       type() const noexcept;
    /// Return a static descriptive name for the active type.
    [[nodiscard]] constexpr std::string_view type_name() const noexcept;

    /// Return whether the active type equals @p value_type.
    [[nodiscard]] constexpr bool hold(value_type value_type) const noexcept;

    /// Return whether the value is null.
    [[nodiscard]] constexpr bool is_null() const noexcept;
    /// Return whether the value is a boolean.
    [[nodiscard]] constexpr bool is_boolean() const noexcept;
    /// Return whether the value is a signed integer.
    [[nodiscard]] constexpr bool is_number_signed() const noexcept;
    /// Return whether the value is an unsigned integer.
    [[nodiscard]] constexpr bool is_number_unsigned() const noexcept;
    /// Return whether the value is a signed or unsigned integer.
    [[nodiscard]] constexpr bool is_number_normal_integer() const noexcept;
    /// Return whether the value is a textual big integer.
    [[nodiscard]] constexpr bool is_number_big_inteager() const noexcept;
    /// Return whether the value is any integer representation.
    [[nodiscard]] constexpr bool is_number_integer() const noexcept;
    /// Return whether the value is a long double.
    [[nodiscard]] constexpr bool is_number_normal_float() const noexcept;
    /// Return whether the value is a textual high-precision float.
    [[nodiscard]] constexpr bool is_number_high_precision_float() const noexcept;
    /// Return whether the value is either float representation.
    [[nodiscard]] constexpr bool is_number_float() const noexcept;
    /// Return whether the value is a built-in integer or long double.
    [[nodiscard]] constexpr bool is_normal_number() const noexcept;
    /// Return whether the value is a textual big integer or high-precision float.
    [[nodiscard]] constexpr bool is_high_precision_number() const noexcept;
    /// Return whether the value is any numeric representation.
    [[nodiscard]] constexpr bool is_number() const noexcept;
    /// Return whether the value is a string.
    [[nodiscard]] constexpr bool is_string() const noexcept;
    /// Return whether the value is an object.
    [[nodiscard]] constexpr bool is_object() const noexcept;
    /// Return whether the value is an array.
    [[nodiscard]] constexpr bool is_array() const noexcept;
    /// Return whether the value is null, a string, or a number (not a boolean).
    [[nodiscard]] constexpr bool is_primitive() const noexcept;
    /// Return whether the value is an object or array.
    [[nodiscard]] constexpr bool is_structured() const noexcept;

    /// Return object/array size, zero for null, or one for any other value.
    [[nodiscard]] constexpr std::size_t size() const noexcept;

    /**
     * Serialize this value.
     * @param indent Spaces per level; negative selects compact output.
     * @param ensure_ascii Escape non-ASCII characters.
     * @param ignore_comments Omit stored comments.
     * @param multi_line_comments_format Format multiple comments as a multiline block.
     * @param global_comments Include this value's own before/after comments.
     * @return Serialized text.
     */
    [[nodiscard]] std::string dump(
        int  indent                     = 4,
        bool ensure_ascii               = false,
        bool ignore_comments            = false,
        bool multi_line_comments_format = true,
        bool global_comments            = true
    ) const;

    /// Return a mutable borrowed reference to the exact internal type @p T; report a type error on mismatch.
    template <typename T>
    [[nodiscard]] JSONC_RESULT(T&) as();

    /// Return a const borrowed reference to the exact internal type @p T; report a type error on mismatch.
    template <typename T>
    [[nodiscard]] JSONC_RESULT(const T&) as() const;

    /// Convert a stored arithmetic or textual numeric value to @p T; report a type error on mismatch.
    template <typename T>
        requires std::is_arithmetic_v<T>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /// Copy the stored string as @p T; report a type error if not a string.
    template <typename T>
        requires std::is_convertible_v<T, std::string>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /// Construct @p T from array iterators; report a type error if not an array.
    template <is_array_like T>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /// Construct @p T from object iterators; report a type error if not an object.
    template <is_object_like T>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /// Copy the textual big integer; report a type error for other types.
    [[nodiscard]] JSONC_RESULT(std::string) get_big_int_view() const;
    /// Return integer text, formatting built-in integers; report a type error for other types.
    [[nodiscard]] JSONC_RESULT(std::string) get_any_int_view() const;

    /// Copy the textual high-precision float; report a type error for other types.
    [[nodiscard]] JSONC_RESULT(std::string) get_high_precision_float_view() const;
    /// Return float text, formatting a long double; report a type error for other types.
    [[nodiscard]] JSONC_RESULT(std::string) get_any_float_view() const;

    /// Return numeric text, formatting built-in numbers; report a type error for other types.
    [[nodiscard]] JSONC_RESULT(std::string) get_any_number_view() const;

    /// Return member @p index, converting null to an object and inserting null if absent; otherwise require an object.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) operator[](std::string_view index);
    /// Return member @p index; report a type error for non-objects or out-of-range for a missing key.
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](std::string_view index) const;

    /// Access key @p index as a string view of its first N-1 characters.
    template <std::size_t N>
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) operator[](char const (&index)[N]) {
        return operator[](std::string_view{index, N - 1});
    }
    /// Access key @p index as a string view of its first N-1 characters.
    template <std::size_t N>
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](char const (&index)[N]) const {
        return operator[](std::string_view{index, N - 1});
    }

    /// Return array element @p index without bounds checking; report a type error for non-arrays.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) operator[](std::size_t index);
    /// Return array element @p index without bounds checking; report a type error for non-arrays.
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](std::size_t index) const;

    /// Return member @p index; report an error for a missing key or non-object.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::string_view index);
    /// Return member @p index, inserting @p default_value if absent; report a type error for non-objects.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::string_view index, const basic_jsonc& default_value);
    /// Return member @p index; report an error for a missing key or non-object.
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) at(std::string_view index) const;

    /// Return element @p index; report an error for an invalid index or non-array.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::size_t index);
    /// Return element @p index; report an error for an invalid index or non-array.
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) at(std::size_t index) const;

    /// Return whether object key @p index exists; report a type error for non-objects.
    [[nodiscard]] JSONC_RESULT(bool) contains(std::string_view index) const;
    /// Return whether key @p index exists with @p type; report a type error for non-objects.
    [[nodiscard]] JSONC_RESULT(bool) contains(std::string_view index, value_type type) const;

    /// Clear an object or array; report a type error for other values.
    JSONC_RESULT(void) clear();

    /// Return whether an object or array is empty; report a type error for other values.
    [[nodiscard]] JSONC_RESULT(bool) empty() const;

    /// Erase object member @p index and return whether it existed; report a type error for non-objects.
    JSONC_RESULT(bool) erase(std::string_view index);
    /// Erase array element @p where and return whether it existed; report a type error for non-arrays.
    JSONC_RESULT(bool) erase(std::size_t where);
    /// Erase array range [@p first, @p last); requires first < last < size(); report a type error for non-arrays.
    JSONC_RESULT(bool) erase(std::size_t first, std::size_t last);

    /// Append a copy of @p val; convert null to an array or report a type error for other non-arrays.
    JSONC_RESULT(void) push_back(const basic_jsonc& val);
    /// Append @p val by move; convert null to an array or report a type error for other non-arrays.
    JSONC_RESULT(void) push_back(basic_jsonc&& val);

    /// Return the first element; require a nonempty array, reporting a type error for non-arrays.
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) front() const;
    /// Return the first element; require a nonempty array, reporting a type error for non-arrays.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) front();

    /// Return the last element; require a nonempty array, reporting a type error for non-arrays.
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) back() const;
    /// Return the last element; require a nonempty array, reporting a type error for non-arrays.
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) back();

    /// Return a borrowed range of object key/value pairs; report a type error for non-objects.
    JSONC_RESULT(iterator_proxy) items() {
        if (auto* storage = std::get_if<basic_object>(&storage_)) { return iterator_proxy(*storage); }
        JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
    }

    /// Return a borrowed const range of object key/value pairs; report a type error for non-objects.
    JSONC_RESULT(const_iterator_proxy) items() const {
        if (auto* storage = std::get_if<basic_object>(&storage_)) { return const_iterator_proxy(*storage); }
        JSONC_DETAIL_TYPE_ERROR(std::format("Type must be an object, but is {}", type_name()));
    }

    /// Return the mutable beginning of the value range; null is empty and other scalars have one element.
    [[nodiscard]] iterator begin() noexcept;
    /// Return the mutable end of the value range.
    [[nodiscard]] iterator end() noexcept;

    /// Return the const beginning of the value range.
    [[nodiscard]] const_iterator begin() const noexcept;
    /// Return the const end of the value range.
    [[nodiscard]] const_iterator end() const noexcept;

    /// Return the const beginning of the value range.
    [[nodiscard]] const_iterator cbegin() const noexcept;
    /// Return the const end of the value range.
    [[nodiscard]] const_iterator cend() const noexcept;

    /// Return the mutable beginning of the reverse value range.
    [[nodiscard]] reverse_iterator rbegin() noexcept;
    /// Return the mutable end of the reverse value range.
    [[nodiscard]] reverse_iterator rend() noexcept;

    /// Return the const beginning of the reverse value range.
    [[nodiscard]] const_reverse_iterator rbegin() const noexcept;
    /// Return the const end of the reverse value range.
    [[nodiscard]] const_reverse_iterator rend() const noexcept;

    /// Return the const beginning of the reverse value range.
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept;
    /// Return the const end of the reverse value range.
    [[nodiscard]] const_reverse_iterator crend() const noexcept;

    /// Merge objects recursively; if @p merge_list is true merge arrays by union, otherwise replace with @p other.
    void merge_patch(const basic_jsonc& other, bool merge_list = false);
    /// Copy comments from @p other and merge comments in matching object or array contents.
    void merge_comments(const basic_jsonc& other)
        requires(JsoncAllowComments);
    /// Move after-comments to before-comments and process object/array contents.
    void move_comments_to_before()
        requires(JsoncAllowComments);

    /// Compare stored values with @p other; comments are ignored.
    [[nodiscard]] constexpr bool operator==(const basic_jsonc& other) const;

    /// Convert to arithmetic @p T; type mismatches throw or abort in no-exception builds.
    template <typename T>
        requires std::is_arithmetic_v<T>
    [[nodiscard]] constexpr operator T() const;

    /// Convert a stored string to @p T; type mismatches throw or abort in no-exception builds.
    template <typename T>
        requires std::is_convertible_v<T, std::string>
    [[nodiscard]] constexpr operator T() const;

    /// Construct array-like @p T from the elements; type mismatches throw or abort.
    template <is_array_like T>
    [[nodiscard]] constexpr operator T() const;

    /// Construct object-like @p T from members; type mismatches throw or abort.
    template <is_object_like T>
    [[nodiscard]] constexpr operator T() const;

    /// Convert this value to the requested ordering and comment configuration.
    template <bool IsOrdered, bool AllowComments>
    [[nodiscard]] constexpr operator basic_jsonc<IsOrdered, AllowComments>() noexcept;

    /**
     * @name Value comments
     * These functions are available only when comments are enabled. References
     * borrow this value; adding comments splits text on newlines and skips
     * empty lines, whereas setters copy the supplied strings unchanged.
     * @{
     */
    /// Return whether this value has before-comments.
    [[nodiscard]] constexpr bool has_before_comments() const noexcept
        requires(JsoncAllowComments);
    /// Return whether this value has after-comments.
    [[nodiscard]] constexpr bool has_after_comments() const noexcept
        requires(JsoncAllowComments);

    /// Return a mutable reference to the before-comments.
    [[nodiscard]] std::vector<std::string>& before_comments() noexcept
        requires(JsoncAllowComments);
    /// Return a const reference to the before-comments.
    [[nodiscard]] const std::vector<std::string>& before_comments() const noexcept
        requires(JsoncAllowComments);

    /// Return a mutable reference to the after-comments.
    [[nodiscard]] std::vector<std::string>& after_comments() noexcept
        requires(JsoncAllowComments);
    /// Return a const reference to the after-comments.
    [[nodiscard]] const std::vector<std::string>& after_comments() const noexcept
        requires(JsoncAllowComments);

    /// Return a copy of the before-comments.
    [[nodiscard]] std::vector<std::string> get_before_comments() const
        requires(JsoncAllowComments);
    /// Return a copy of the after-comments.
    [[nodiscard]] std::vector<std::string> get_after_comments() const
        requires(JsoncAllowComments);

    /// Replace the before-comments with @p comments.
    void set_before_comments(const std::vector<std::string>& comments)
        requires(JsoncAllowComments);
    /// Replace the after-comments with @p comments.
    void set_after_comments(const std::vector<std::string>& comments)
        requires(JsoncAllowComments);

    /// Append the nonempty lines of @p comment to the before-comments.
    void add_before_comment(std::string_view comment)
        requires(JsoncAllowComments);
    /// Append the nonempty lines of @p comment to the after-comments.
    void add_after_comment(std::string_view comment)
        requires(JsoncAllowComments);

    /// Remove all before-comments.
    void clear_before_comments()
        requires(JsoncAllowComments);
    /// Remove all after-comments.
    void clear_after_comments()
        requires(JsoncAllowComments);

    /// Remove the before-comment at @p comment_index; return false if out of range.
    bool remove_before_comment(std::size_t comment_index)
        requires(JsoncAllowComments);
    /// Remove the after-comment at @p comment_index; return false if out of range.
    bool remove_after_comment(std::size_t comment_index)
        requires(JsoncAllowComments);

    /// Return the number of before-comments.
    [[nodiscard]] constexpr std::size_t before_comments_size() const noexcept
        requires(JsoncAllowComments);
    /// Return the number of after-comments.
    [[nodiscard]] constexpr std::size_t after_comments_size() const noexcept
        requires(JsoncAllowComments);
    /// @}

    /**
     * @name Object key comments
     * Forward to basic_object's key-comment operations. The value must be an
     * object; otherwise a type error is reported. References borrow its storage.
     * @{
     */
    /// Return whether @p index has before-key comments.
    [[nodiscard]] JSONC_RESULT(bool) has_key_before_comments(std::string_view index) const
        requires(JsoncAllowComments);
    /// Return whether @p index has after-key comments.
    [[nodiscard]] JSONC_RESULT(bool) has_key_after_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /// Return a mutable reference to before-key comments for @p index, creating a record if absent.
    [[nodiscard]] JSONC_RESULT(std::vector<std::string>&) key_before_comments(std::string_view index)
        requires(JsoncAllowComments);
    /// Return a const reference to before-key comments for @p index; report an error if no record exists.
    [[nodiscard]] JSONC_RESULT(const std::vector<std::string>&) key_before_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /// Return a mutable reference to after-key comments for @p index, creating a record if absent.
    [[nodiscard]] JSONC_RESULT(std::vector<std::string>&) key_after_comments(std::string_view index)
        requires(JsoncAllowComments);
    /// Return a const reference to after-key comments for @p index; report an error if no record exists.
    [[nodiscard]] JSONC_RESULT(const std::vector<std::string>&) key_after_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /// Copy the before-key comments for @p index; report an error if no record exists.
    [[nodiscard]] JSONC_RESULT(std::vector<std::string>) get_key_before_comments(std::string_view index) const
        requires(JsoncAllowComments);
    /// Copy the after-key comments for @p index; report an error if no record exists.
    [[nodiscard]] JSONC_RESULT(std::vector<std::string>) get_key_after_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /// Copy the before-key comment at @p comment_index; report an error for a missing record or invalid index.
    [[nodiscard]] JSONC_RESULT(std::string) get_key_before_comment(std::string_view index, std::size_t comment_index) const
        requires(JsoncAllowComments);
    /// Copy the after-key comment at @p comment_index; report an error for a missing record or invalid index.
    [[nodiscard]] JSONC_RESULT(std::string) get_key_after_comment(std::string_view index, std::size_t comment_index) const
        requires(JsoncAllowComments);

    /// Replace before-key @p comments for @p index; return false if the key is absent.
    JSONC_RESULT(bool) set_key_before_comments(std::string_view index, const std::vector<std::string>& comments)  requires(JsoncAllowComments);
    /// Replace after-key @p comments for @p index; return false if the key is absent.
    JSONC_RESULT(bool) set_key_after_comments(std::string_view index, const std::vector<std::string>& comments)  requires(JsoncAllowComments);

    /// Append nonempty lines of @p comment before @p index; return false if the key is absent.
    JSONC_RESULT(bool) add_key_before_comment(std::string_view index, std::string_view comment)  requires(JsoncAllowComments);
    /// Append nonempty lines of @p comment after @p index; return false if the key is absent.
    JSONC_RESULT(bool) add_key_after_comment(std::string_view index, std::string_view comment)  requires(JsoncAllowComments);
    /// Clear before-key comments for @p index if a record exists.
    JSONC_RESULT(void) clear_key_before_comments(std::string_view index)  requires(JsoncAllowComments);
    /// Clear after-key comments for @p index if a record exists.
    JSONC_RESULT(void) clear_key_after_comments(std::string_view index)  requires(JsoncAllowComments);

    /// Remove a before-key comment; see basic_object::remove_key_before_comment() for the implementation caveat.
    JSONC_RESULT(bool) remove_key_before_comment(std::string_view index, std::size_t comment_index)  requires(JsoncAllowComments);
    /// Remove the after-key comment at @p comment_index; return false if unavailable.
    JSONC_RESULT(bool) remove_key_after_comment(std::string_view index, std::size_t comment_index)  requires(JsoncAllowComments);

    /// Return the before-key comment count for @p index, or zero without a record.
    [[nodiscard]] JSONC_RESULT(std::size_t) key_before_comments_size(std::string_view index) const
        requires(JsoncAllowComments);
    /// Return the after-key comment count for @p index, or zero without a record.
    [[nodiscard]] JSONC_RESULT(std::size_t) key_after_comments_size(std::string_view index) const
        requires(JsoncAllowComments);
    /// @}

public:
    /**
     * Parse a JSON value from @p content.
     * @param allow_trailing_comma Permit trailing commas in objects and arrays.
     * @param ignore_comments Discard comments rather than preserving them.
     * @param float_keep_precision Preserve non-scientific float text when formatting changes it.
     * @return The parsed value, or a parse error according to JSONC_PARSE_RESULT configuration.
     * @note Parses one value without requiring the entire input to be consumed.
     */
    static JSONC_PARSE_RESULT(
        basic_jsonc
    ) parse(std::string_view content, bool allow_trailing_comma = false, bool ignore_comments = false, bool float_keep_precision = true);

    /// Return an empty object value.
    static basic_jsonc object() { return basic_object(); }
    /// Return an object constructed from @p val; duplicate keys retain their first value.
    static basic_jsonc object(std::initializer_list<std::pair<std::string, basic_jsonc>> val) { return basic_object(val); }
    /// Return an empty array value.
    static basic_jsonc array() { return basic_array(); }
    /// Return an array containing copies of @p val.
    static basic_jsonc array(std::initializer_list<basic_jsonc> val) { return basic_array(val); }

    /// Parse integer text @p view, using textual big-integer storage when needed; return nullopt for floats or unconsumed input.
    /// @note An empty input is represented as an empty textual big integer.
    static std::optional<basic_jsonc> from_any_int(std::string_view view) noexcept;
    /// Parse float text @p view; @p float_keep_precision can preserve text; return nullopt on non-float input.
    static std::optional<basic_jsonc> from_any_float(std::string_view view, bool float_keep_precision = false) noexcept;
    /// Parse numeric text @p view; @p float_keep_precision affects floats; return nullopt when input remains unconsumed.
    /// @note An empty input is represented as an empty textual big integer.
    static std::optional<basic_jsonc> from_any_number(std::string_view view, bool float_keep_precision = false) noexcept;

private:
    friend class basic_object;
    friend class basic_array;
    template <bool O, bool A>
    friend class basic_jsonc;
    using comments_type = std::conditional_t<JsoncAllowComments, std::vector<std::string>, std::monostate>;
    type_variant                        storage_{};
    [[no_unique_address]] comments_type before_comments_{};
    [[no_unique_address]] comments_type after_comments_{};
};

} // namespace detail

} // namespace abi_v1_4_1

} // namespace sculk::jsonc