// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "container.hpp"
#include "exception.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <variant>
#include <vector>

#if defined(_MSC_VER)
#define JSONC_DETAIL_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
#define JSONC_DETAIL_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE {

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

template <typename Allocator>
class serialization_writer;
class object_parser_access;
template <typename Allocator>
using json_comment_list_t = std::vector<allocator_string_t<Allocator>, nested_allocator_t<Allocator, allocator_string_t<Allocator>>>;
template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator = std::allocator<std::byte>>
class basic_jsonc;

template <typename T>
inline constexpr bool is_basic_jsonc_specialization = false;

template <bool Ordered, bool Comments, typename Allocator>
inline constexpr bool is_basic_jsonc_specialization<basic_jsonc<Ordered, Comments, Allocator>> = true;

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

[[nodiscard]] inline std::string_view checked_string_pointer(const char* value) {
    if (value != nullptr) { return value; }
#ifdef JSONC_NO_EXCEPTION
    std::abort();
#else
    throw type_error("cannot construct a JSON string from a null pointer");
#endif
}

/// Default-emplace alternative @p idx in @p v using the supplied index sequence; return false if out of range.
template <typename Var, std::size_t... Is>
constexpr bool emplace_variant_impl(Var& v, std::size_t idx, std::index_sequence<Is...>) {
    using emplace_func             = void (*)(Var&);
    constexpr emplace_func table[] = {+[](Var& var) { var.template emplace<Is>(); }...};
    if (idx >= sizeof...(Is)) { return false; }
    table[idx](v);
    return true;
}
/// Default-emplace alternative @p idx in @p v; return false if out of range.
template <typename Var>
constexpr bool emplace_variant(Var& v, std::size_t idx) {
    constexpr std::size_t N = std::variant_size_v<std::remove_reference_t<Var>>;
    return emplace_variant_impl(v, idx, std::make_index_sequence<N>{});
}

template <typename Visitor, typename Variant>
constexpr decltype(auto) visit_valid_storage(
    Visitor&&   visitor,
    Variant&&   storage,
    const char* operation = "cannot access JSON value: a failed mutation left the value without an active alternative"
) {
    if (storage.valueless_by_exception()) {
#ifndef JSONC_NO_EXCEPTION
        throw invalid_state(operation);
#else
        std::abort();
#endif
    }
#ifdef JSONC_NO_EXCEPTION
    (void)operation;
#endif
    return std::visit(std::forward<Visitor>(visitor), std::forward<Variant>(storage));
}

/** Owned, validated textual representation of an integer. */
template <typename Allocator = std::allocator<std::byte>>
struct allocated_big_integer {
    using allocator_type = Allocator;
    using string_type    = allocator_string_t<allocator_type>;
    /**
     * Construct the numeric value zero.
     * @return A textual big-integer wrapper representing zero.
     */
    allocated_big_integer() = default;
    explicit allocated_big_integer(const allocator_type& alloc) : text_(rebind_allocator_t<allocator_type, char>(alloc)) {}
    allocated_big_integer(const allocated_big_integer& other, const allocator_type& alloc)
    : text_(other.text_, rebind_allocator_t<allocator_type, char>(alloc)) {}
    allocated_big_integer(allocated_big_integer&& other, const allocator_type& alloc)
    : text_(std::move(other.text_), rebind_allocator_t<allocator_type, char>(alloc)) {}
    allocated_big_integer(const allocated_big_integer&) = default;
    allocated_big_integer(allocated_big_integer&&)      = default;
    allocated_big_integer& operator=(const allocated_big_integer& other) {
        if (this != &other) { text_ = other.text_; }
        return *this;
    }
    allocated_big_integer& operator=(allocated_big_integer&& other) noexcept(noexcept(text_ = std::move(other.text_))) {
        if (this != &other) { text_ = std::move(other.text_); }
        return *this;
    }
    [[nodiscard]] allocator_type get_allocator() const { return allocator_type(text_.get_allocator()); }
    /**
     * Parse a complete integer representation.
     * @param val Numeric text to validate and copy.
     * @return A wrapper when @p val is a complete JSON integer; otherwise `nullopt`.
     */
    static std::optional<allocated_big_integer> from_text(std::string_view val, const allocator_type& alloc = allocator_type{});
    /**
     * Compare the stored representations.
     * @param other Wrapper to compare with.
     * @return `true` if the strings are identical; comparison is lexical, not numeric.
     */
    bool operator==(const allocated_big_integer& other) const noexcept { return text() == other.text(); }
    /** Validated numeric text; the default-constructed wrapper represents zero. */
    [[nodiscard]] std::string_view text() const noexcept { return text_.empty() ? std::string_view{"0"} : text_; }

private:
    struct validated_text_t {};
    explicit allocated_big_integer(std::string_view val, const allocator_type& alloc, validated_text_t)
    : text_(val, rebind_allocator_t<allocator_type, char>(alloc)) {}
    string_type text_;
};
using basic_big_integer = allocated_big_integer<>;

/** Owned, validated textual representation of a floating-point number. */
template <typename Allocator = std::allocator<std::byte>>
struct allocated_high_precision_float {
    using allocator_type = Allocator;
    using string_type    = allocator_string_t<allocator_type>;
    /**
     * Construct the numeric value zero.
     * @return A textual high-precision-float wrapper representing zero.
     */
    allocated_high_precision_float() = default;
    explicit allocated_high_precision_float(const allocator_type& alloc) : text_(rebind_allocator_t<allocator_type, char>(alloc)) {}
    allocated_high_precision_float(const allocated_high_precision_float& other, const allocator_type& alloc)
    : text_(other.text_, rebind_allocator_t<allocator_type, char>(alloc)) {}
    allocated_high_precision_float(allocated_high_precision_float&& other, const allocator_type& alloc)
    : text_(std::move(other.text_), rebind_allocator_t<allocator_type, char>(alloc)) {}
    allocated_high_precision_float(const allocated_high_precision_float&) = default;
    allocated_high_precision_float(allocated_high_precision_float&&)      = default;
    allocated_high_precision_float& operator=(const allocated_high_precision_float& other) {
        if (this != &other) { text_ = other.text_; }
        return *this;
    }
    allocated_high_precision_float& operator=(allocated_high_precision_float&& other) noexcept(noexcept(text_ = std::move(other.text_))) {
        if (this != &other) { text_ = std::move(other.text_); }
        return *this;
    }
    [[nodiscard]] allocator_type get_allocator() const { return allocator_type(text_.get_allocator()); }
    /**
     * Parse a complete floating-point representation.
     * @param val Numeric text to validate and copy.
     * @return A wrapper when @p val is a complete non-integer JSON number; otherwise `nullopt`.
     */
    static std::optional<allocated_high_precision_float> from_text(std::string_view val, const allocator_type& alloc = allocator_type{});
    /**
     * Compare the stored representations.
     * @param other Wrapper to compare with.
     * @return `true` if the strings are identical; comparison is lexical, not numeric.
     */
    bool operator==(const allocated_high_precision_float& other) const noexcept { return text() == other.text(); }
    /** Validated numeric text; the default-constructed wrapper represents zero. */
    [[nodiscard]] std::string_view text() const noexcept { return text_.empty() ? std::string_view{"0"} : text_; }

private:
    struct validated_text_t {};
    explicit allocated_high_precision_float(std::string_view val, const allocator_type& alloc, validated_text_t)
    : text_(val, rebind_allocator_t<allocator_type, char>(alloc)) {}
    string_type text_;
};
using basic_high_precision_float = allocated_high_precision_float<>;

/**
 * JSON value with configurable object ordering and comment storage.
 * @tparam JsoncIsOrdered Preserve object insertion order rather than sorting keys.
 * @tparam JsoncAllowComments Store comments and enable comment APIs.
 *
 * JSONC_RESULT operations report errors by exception, std::expected, or abort,
 * depending on configuration. References and iterators borrow this value and
 * can be invalidated by destruction or mutations of their underlying storage.
 * A failed type-changing mutation may leave the value without an active
 * alternative. Use is_valueless() to check this state in any error mode, or
 * check_valid() for a structured error. Size and range queries throw
 * invalid_state in exception mode and abort in the other modes.
 *
 * Error handling:
 * - With exceptions enabled, documented error conditions throw the corresponding
 *   type_error, key_error, out_of_range, invalid_state, parse_error,
 *   or serialization_error.
 * - With JSONC_USE_EXPECTED, operations return std::unexpected containing
 *   generic_error_info, parse_error_info, or serialization_error_info according
 *   to the operation. category() identifies the error_type; parser and serializer
 *   errors additionally carry their respective error_code().
 *   JSONC_EXPECTED_NO_DETAIL_INFO removes diagnostic text, not the error-info type.
 *   Potentially failing arithmetic/string/array/object implicit conversions are
 *   unavailable; conversions between JSON configurations remain available.
 * - With JSONC_NO_EXCEPTION and without JSONC_USE_EXPECTED, parse returns an
 *   optional; type/key/range errors, failed conversion operators and
 *   serialization errors abort. Use try_dump to detect serialization errors.
 */
template <bool JsoncIsOrdered, bool JsoncAllowComments, typename Allocator>
class basic_jsonc {
public:
    using allocator_type            = Allocator;
    using string_type               = allocator_string_t<allocator_type>;
    using comment_list_type         = json_comment_list_t<allocator_type>;
    using big_integer_type          = allocated_big_integer<allocator_type>;
    using high_precision_float_type = allocated_high_precision_float<allocator_type>;

    /**
     * Object storage with the configured key-ordering policy.
     * Entry iterators expose a const key and a JSON value reference for both
     * backends. Use basic_jsonc::items() for entries through a JSON value.
     * Entries are reference proxies: copying one retains references to the
     * object. Entry iterators return proxies by value, so use auto&&
     * in range loops. Sorted objects preserve existing iterators and
     * references on insertion and invalidate only erased entries on erasure.
     * Other backends may invalidate them on insertion or erasure. Assignment,
     * clearing, and destruction may invalidate them for all backends; reacquire
     * them after mutations rather than relying on backend-specific stability.
     */
    class basic_object {
    public:
        using allocator_type = Allocator;
        using map_type       = std::conditional_t<
            JsoncIsOrdered,
            ordered_string_map<basic_jsonc, allocator_type>,
            sorted_string_map<basic_jsonc, allocator_type>>; ///< Underlying
                                                             ///< map.
        using jsonc_type             = basic_jsonc;          ///< Member value type.
        using iterator               = typename map_type::iterator;
        using const_iterator         = typename map_type::const_iterator;
        using const_entry_iterator   = typename map_type::const_iterator;
        using entry_iterator         = iterator;
        using reverse_iterator       = typename map_type::reverse_iterator;
        using const_reverse_iterator = typename map_type::const_reverse_iterator;

    public:
        /**
         * Construct an empty object.
         * @return An object with no members.
         */
        basic_object() = default;
        explicit basic_object(const allocator_type& alloc) : storage_(alloc), key_comments_(make_key_comments(alloc)) {}
        basic_object(const basic_object& other, const allocator_type& alloc)
        : storage_(other.storage_, alloc),
          key_comments_(copy_key_comments(other.key_comments_, alloc)) {}
        basic_object(basic_object&& other, const allocator_type& alloc)
        : storage_(std::move(other.storage_), alloc),
          key_comments_(move_key_comments(std::move(other.key_comments_), alloc)) {}
        basic_object(const basic_object&) = default;
        basic_object(basic_object&&)      = default;
        basic_object& operator=(const basic_object& other) {
            if (this != &other) {
                if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_copy_assignment::value) {
                    storage_      = other.storage_;
                    key_comments_ = other.key_comments_;
                } else {
                    basic_object copy(other, get_allocator());
                    storage_      = std::move(copy.storage_);
                    key_comments_ = std::move(copy.key_comments_);
                }
            }
            return *this;
        }
        basic_object& operator=(basic_object&& other) noexcept(
            std::allocator_traits<allocator_type>::propagate_on_container_move_assignment::value
            && std::is_nothrow_move_assignable_v<map_type> && std::is_nothrow_move_assignable_v<key_comments_map_type>
        ) {
            if (this != &other) {
                if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_move_assignment::value) {
                    storage_      = std::move(other.storage_);
                    key_comments_ = std::move(other.key_comments_);
                } else {
                    basic_object moved(std::move(other), get_allocator());
                    storage_      = std::move(moved.storage_);
                    key_comments_ = std::move(moved.key_comments_);
                }
            }
            return *this;
        }
        [[nodiscard]] allocator_type get_allocator() const { return storage_.get_allocator(); }
        friend void                  swap(basic_object& left, basic_object& right) {
            if (&left == &right) { return; }
            if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_swap::value) {
                left.storage_.swap(right.storage_);
                left.key_comments_.swap(right.key_comments_);
            } else {
                assert(left.get_allocator() == right.get_allocator());
                left.storage_.swap(right.storage_);
                left.key_comments_.swap(right.key_comments_);
            }
        }
        /**
         * Construct an object from an initializer list.
         * @param val Key/value pairs to copy into the object.
         * @return An object containing the first occurrence of each key; later duplicates are ignored.
         */
        basic_object(std::initializer_list<std::pair<std::string, basic_jsonc>> val);

        /**
         * Find or insert a member.
         * @param index Key to find or insert.
         * @return A mutable reference to the member value, inserting a null value when the key is absent.
         * @note The reference is borrowed; object mutations may invalidate it according to the underlying map.
         */
        [[nodiscard]] basic_jsonc& operator[](std::string_view index);
        /**
         * Find a member without insertion.
         * @param index Key to find.
         * @return A borrowed const reference to the value.
         * @throws key_error if the key is absent and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](std::string_view index) const;

        /**
         * Find a member without insertion.
         * @param index Key to find.
         * @return A mutable borrowed reference to the value.
         * @throws key_error if the key is absent and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::string_view index);
        /**
         * Find a member or insert a copy of a fallback value.
         * @param index Key to find or insert.
         * @param default_value Value copied into the object when the key is absent.
         * @return A mutable borrowed reference to the existing or inserted value.
         */
        [[nodiscard]] basic_jsonc& at(std::string_view index, const basic_jsonc& default_value);
        /**
         * Find a member without insertion.
         * @param index Key to find.
         * @return A borrowed const reference to the value.
         * @throws key_error if the key is absent and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(const basic_jsonc&) at(std::string_view index) const;

        /**
         * Test whether a key is present.
         * @param index Key to test.
         * @return `true` if the object contains the key.
         */
        [[nodiscard]] bool contains(std::string_view index) const noexcept;
        /**
         * Test whether a key is present and its value has a given type.
         * @param index Key to test.
         * @param type Required value discriminator.
         * @return `true` if the key exists and its value has @p type.
         */
        [[nodiscard]] bool contains(std::string_view index, value_type type) const noexcept;

        /**
         * Erase a member and any comments attached to its key.
         * @param index Key to erase.
         * @return `true` if a member with that key was erased; otherwise `false`.
         * @note If erasure throws, an ordered object is cleared.
         */
        bool erase(std::string_view index);

        /**
         * Test whether the object has no members.
         * @return `true` when the object is empty.
         */
        [[nodiscard]] bool empty() const noexcept;

        /**
         * Remove all members and key comments.
         * @return No value.
         */
        void clear() noexcept;

        /**
         * Get the number of members.
         * @return The number of key/value pairs.
         */
        [[nodiscard]] std::size_t size() const noexcept;

        /**
         * Reserve space for object entries.
         * @param count Minimum entry capacity to prepare.
         * @note Has no effect for sorted objects; ordered objects may invalidate iterators and references.
         */
        void reserve(std::size_t count) { storage_.reserve(count); }

        /**
         * Serialize this object.
         * @param indent Spaces per nesting level; a negative value selects compact output.
         * @param ensure_ascii Escape non-ASCII characters.
         * @param ignore_comments Omit stored comments.
         * @param multi_line_comments_format Format multiple comments as a multiline block.
         * @param sanitize_block_comments Remove block comment terminators from output; false reports an error instead.
         * @return Serialized text, or an expected result when JSONC_USE_EXPECTED is set.
         * @throws serialization_error for non-finite floating-point values, invalid UTF-8, or comments that cannot be serialized safely.
         * @note With JSONC_NO_EXCEPTION alone, serialization errors abort; use try_dump to detect them.
         * @note Allocation failures are not guaranteed to be recoverable in no-exception modes.
         */
        [[nodiscard]] JSONC_SERIALIZATION_RESULT(string_type) dump(
            int  indent                     = 4,
            bool ensure_ascii               = false,
            bool ignore_comments            = false,
            bool multi_line_comments_format = true,
            bool sanitize_block_comments    = true
        ) const;

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
        /**
         * Serialize this object, returning an empty optional on serialization errors.
         * @param indent Spaces per nesting level; a negative value selects compact output.
         * @param ensure_ascii Escape non-ASCII characters.
         * @param ignore_comments Omit stored comments.
         * @param multi_line_comments_format Format multiple comments as a multiline block.
         * @param sanitize_block_comments Remove block comment terminators from output; false reports an error instead.
         * @return Serialized text, or an empty optional for non-finite floating-point values, invalid UTF-8, or unsafe comments.
         * @note Allocation failures are not guaranteed to be recoverable.
         */
        [[nodiscard]] std::optional<string_type> try_dump(
            int  indent                     = 4,
            bool ensure_ascii               = false,
            bool ignore_comments            = false,
            bool multi_line_comments_format = true,
            bool sanitize_block_comments    = true
        ) const;
#endif

        /**
         * Check strings and keys for valid UTF-8.
         * @return True when all strings and object keys contain valid UTF-8.
         * @note Comments are not checked or escaped. Mutation invalidates the result.
         */
        [[nodiscard]] bool validate_ascii() const noexcept;

        /**
         * Get the key at an iteration position.
         * @param index Zero-based position; must be less than size().
         * @return A borrowed reference to the key string.
         * @pre @p index is less than size().
         * @note Linear time for sorted objects; constant time for ordered objects.
         * @note The reference may be invalidated by object mutation.
         */
        [[nodiscard]] const string_type& key_index(std::size_t index) const noexcept;

        /**
         * Get the mutable beginning of the member range.
         * @return An iterator to the first member, or end() when empty.
         * @note Mutations may invalidate iterators according to the underlying map.
         */
        [[nodiscard]] iterator begin() noexcept;
        /**
         * Get the mutable end sentinel of the member range.
         * @return An iterator one past the last member.
         */
        [[nodiscard]] iterator end() noexcept;

        /**
         * Get the const beginning of the member range.
         * @return A const iterator to the first member, or end() when empty.
         */
        [[nodiscard]] const_iterator begin() const noexcept;
        /**
         * Get the const end sentinel of the member range.
         * @return A const iterator one past the last member.
         */
        [[nodiscard]] const_iterator end() const noexcept;

        /**
         * Get the const beginning of the member range.
         * @return A const iterator to the first member, or cend() when empty.
         */
        [[nodiscard]] const_iterator cbegin() const noexcept;
        /**
         * Get the const end sentinel of the member range.
         * @return A const iterator one past the last member.
         */
        [[nodiscard]] const_iterator cend() const noexcept;

        [[nodiscard]] entry_iterator       entry_begin() noexcept;
        [[nodiscard]] entry_iterator       entry_end() noexcept;
        [[nodiscard]] const_entry_iterator entry_begin() const noexcept;
        [[nodiscard]] const_entry_iterator entry_end() const noexcept;

        /**
         * Get the mutable beginning of the reverse member range.
         * @return A reverse iterator to the last member, or rend() when empty.
         */
        [[nodiscard]] reverse_iterator rbegin() noexcept;
        /**
         * Get the mutable reverse end sentinel.
         * @return A reverse iterator one past the first member in reverse order.
         */
        [[nodiscard]] reverse_iterator rend() noexcept;

        /**
         * Get the const beginning of the reverse member range.
         * @return A const reverse iterator to the last member, or rend() when empty.
         */
        [[nodiscard]] const_reverse_iterator rbegin() const noexcept;
        /**
         * Get the const reverse end sentinel.
         * @return A const reverse iterator one past the first member in reverse order.
         */
        [[nodiscard]] const_reverse_iterator rend() const noexcept;

        /**
         * Get the const beginning of the reverse member range.
         * @return A const reverse iterator to the last member, or crend() when empty.
         */
        [[nodiscard]] const_reverse_iterator crbegin() const noexcept;
        /**
         * Get the const reverse end sentinel.
         * @return A const reverse iterator one past the first member in reverse order.
         */
        [[nodiscard]] const_reverse_iterator crend() const noexcept;

        /**
         * Merge members from another object recursively.
         * @param other Object whose members are applied to this object.
         * @param merge_list When true, arrays encountered during recursive merge are unioned; otherwise replaced.
         * @return No value.
         * @note Null is an ordinary value. The source is copied before mutation.
         */
        void deep_merge(const basic_object& other, bool merge_list = false);
        /**
         * Merge members from a JSON value.
         * @param other Value that must contain an object.
         * @param merge_list When true, arrays encountered during recursive merge are unioned; otherwise replaced.
         * @return Success, or a configured error if @p other is not an object.
         */
        JSONC_RESULT(void) deep_merge(const basic_jsonc& other, bool merge_list = false);

        /**
         * Apply an RFC 7396 object patch; null members remove keys.
         * @note Existing key comments are retained unless the key is deleted; patch key comments are not merged.
         * The patch is copied before mutation.
         */
        void merge_patch(const basic_object& patch);
        /** Apply an object patch, reporting a type error if patch is not an object. */
        JSONC_RESULT(void) merge_patch(const basic_jsonc& patch);

        /**
         * Copy key comments for matching members from another object.
         * @param other Source object; nested object comments are merged recursively.
         * @return No value.
         */
        void merge_comments(const basic_object& other)
            requires(JsoncAllowComments);
        /**
         * Move each member's after-key comments before its key and normalize nested values.
         * @return No value.
         */
        void move_comments_to_before()
            requires(JsoncAllowComments);

        /**
         * Compare object members.
         * @param other Object to compare against.
         * @return `true` if the stored key/value members are equal, regardless of insertion order; key comments are ignored.
         */
        [[nodiscard]] bool operator==(const basic_object& other) const;
        /**
         * Compare against a JSON value.
         * @param other Value to compare.
         * @return `true` if @p other holds an equal object; `false` for other JSON types.
         */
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
        /**
         * Test whether a key has before-key comments.
         * @param index Key whose comment record is queried.
         * @return `true` if the record exists and its before-comment list is nonempty.
         */
        [[nodiscard]] bool has_key_before_comments(std::string_view index) const noexcept
            requires(JsoncAllowComments);
        /**
         * Test whether a key has after-key comments.
         * @param index Key whose comment record is queried.
         * @return `true` if the record exists and its after-comment list is nonempty.
         */
        [[nodiscard]] bool has_key_after_comments(std::string_view index) const noexcept
            requires(JsoncAllowComments);

        /**
         * Access or create a key's before-comment list.
         * @param index Key whose comment list is accessed.
         * @return A mutable reference to the list, creating a record even when the key is not a member.
         * @note The reference is borrowed and may be invalidated by comment-map mutation or object destruction.
         */
        [[nodiscard]] comment_list_type& key_before_comments(std::string_view index)
            requires(JsoncAllowComments);
        /**
         * Access an existing key's before-comment list.
         * @param index Key whose comment list is accessed.
         * @return A borrowed const reference to the stored list.
         * @throws key_error if no comment record exists and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(const comment_list_type&) key_before_comments(std::string_view index) const
            requires(JsoncAllowComments);

        /**
         * Access or create a key's after-comment list.
         * @param index Key whose comment list is accessed.
         * @return A mutable reference to the list, creating a record even when the key is not a member.
         * @note The reference is borrowed and may be invalidated by comment-map mutation or object destruction.
         */
        [[nodiscard]] comment_list_type& key_after_comments(std::string_view index)
            requires(JsoncAllowComments);
        /**
         * Access an existing key's after-comment list.
         * @param index Key whose comment list is accessed.
         * @return A borrowed const reference to the stored list.
         * @throws key_error if no comment record exists and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(const comment_list_type&) key_after_comments(std::string_view index) const
            requires(JsoncAllowComments);

        /**
         * Copy a key's before-comments.
         * @param index Key whose comment list is copied.
         * @return An owned copy of the comment list.
         * @throws key_error if no comment record exists and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(comment_list_type) get_key_before_comments(std::string_view index) const
            requires(JsoncAllowComments);
        /**
         * Copy a key's after-comments.
         * @param index Key whose comment list is copied.
         * @return An owned copy of the comment list.
         * @throws key_error if no comment record exists and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(comment_list_type) get_key_after_comments(std::string_view index) const
            requires(JsoncAllowComments);

        /**
         * Copy one before-key comment.
         * @param index Key whose comment list is queried.
         * @param comment_index Zero-based comment position.
         * @return An owned copy of the selected comment.
         * @throws key_error if the comment record is absent and exceptions are enabled.
         * @throws out_of_range if @p comment_index is invalid and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(string_type) get_key_before_comment(std::string_view index, std::size_t comment_index) const
            requires(JsoncAllowComments);
        /**
         * Copy one after-key comment.
         * @param index Key whose comment list is queried.
         * @param comment_index Zero-based comment position.
         * @return An owned copy of the selected comment.
         * @throws key_error if the comment record is absent and exceptions are enabled.
         * @throws out_of_range if @p comment_index is invalid and exceptions are enabled.
         */
        [[nodiscard]] JSONC_RESULT(string_type) get_key_after_comment(std::string_view index, std::size_t comment_index) const
            requires(JsoncAllowComments);

        /**
         * Replace the before-key comments for a member.
         * @param index Member key.
         * @param comments Comment strings; empty entries at either end are discarded.
         * @return `true` if @p index is a member and its comment list was replaced; otherwise `false`.
         */
        bool set_key_before_comments(std::string_view index, const json_comment_list_t<allocator_type>& comments)
            requires(JsoncAllowComments);
        /**
         * Replace the after-key comments for a member.
         * @param index Member key.
         * @param comments Comment strings; empty entries at either end are discarded.
         * @return `true` if @p index is a member and its comment list was replaced; otherwise `false`.
         */
        bool set_key_after_comments(std::string_view index, const json_comment_list_t<allocator_type>& comments)
            requires(JsoncAllowComments);

        /**
         * Append comment lines before a member key.
         * @param index Member key.
         * @param comment Text split on newlines; leading empty lines are ignored, trailing ones remain pending.
         * @return `true` if @p index exists and comments were appended; otherwise `false`.
         */
        bool add_key_before_comment(std::string_view index, std::string_view comment)
            requires(JsoncAllowComments);
        /**
         * Append comment lines after a member key.
         * @param index Member key.
         * @param comment Text split on newlines; leading empty lines are ignored, trailing ones remain pending.
         * @return `true` if @p index exists and comments were appended; otherwise `false`.
         */
        bool add_key_after_comment(std::string_view index, std::string_view comment)
            requires(JsoncAllowComments);

        /**
         * Clear a key's before-comments.
         * @param index Key whose comment record is cleared.
         * @return No value; absence of a record is ignored.
         */
        void clear_key_before_comments(std::string_view index)
            requires(JsoncAllowComments);
        /**
         * Clear a key's after-comments.
         * @param index Key whose comment record is cleared.
         * @return No value; absence of a record is ignored.
         */
        void clear_key_after_comments(std::string_view index)
            requires(JsoncAllowComments);

        /**
         * Remove one before-key comment by position.
         * @param index Key whose comment is removed.
         * @param comment_index Zero-based comment position.
         * @return Whether the requested comment could be removed.
         * @warning The current implementation passes a before-comment iterator to after-comment erase; use with care.
         */
        bool remove_key_before_comment(std::string_view index, std::size_t comment_index)
            requires(JsoncAllowComments);
        /**
         * Remove one after-key comment by position.
         * @param index Key whose comment is removed.
         * @param comment_index Zero-based comment position.
         * @return `true` if removed; otherwise `false` when the record or indexed comment is unavailable.
         */
        bool remove_key_after_comment(std::string_view index, std::size_t comment_index)
            requires(JsoncAllowComments);

        /**
         * Get the before-key comment count.
         * @param index Key whose comments are counted.
         * @return The number of before-comments, or zero when no record exists.
         */
        [[nodiscard]] std::size_t key_before_comments_size(std::string_view index) const noexcept
            requires(JsoncAllowComments);
        /**
         * Get the after-key comment count.
         * @param index Key whose comments are counted.
         * @return The number of after-comments, or zero when no record exists.
         */
        [[nodiscard]] std::size_t key_after_comments_size(std::string_view index) const noexcept
            requires(JsoncAllowComments);
        /// @}

    private:
        struct key_comments {
            using allocator_type = Allocator;
            key_comments()
                requires std::default_initializable<allocator_type>
            : key_comments(allocator_type{}) {}
            explicit key_comments(const allocator_type& alloc)
            : before_comments_(nested_allocator_t<allocator_type, string_type>(alloc)),
              after_comments_(nested_allocator_t<allocator_type, string_type>(alloc)) {}
            key_comments(const key_comments& other, const allocator_type& alloc)
            : before_comments_(other.before_comments_, nested_allocator_t<allocator_type, string_type>(alloc)),
              after_comments_(other.after_comments_, nested_allocator_t<allocator_type, string_type>(alloc)) {}
            key_comments(key_comments&& other, const allocator_type& alloc)
            : before_comments_(std::move(other.before_comments_), nested_allocator_t<allocator_type, string_type>(alloc)),
              after_comments_(std::move(other.after_comments_), nested_allocator_t<allocator_type, string_type>(alloc)) {}
            key_comments(const key_comments&)                = default;
            key_comments(key_comments&&)                     = default;
            key_comments&     operator=(const key_comments&) = default;
            key_comments&     operator=(key_comments&&)      = default;
            comment_list_type before_comments_{};
            comment_list_type after_comments_{};
        };
        using key_comments_map_type = std::conditional_t<JsoncAllowComments, string_hash_map<key_comments, allocator_type>, std::monostate>;
        static key_comments_map_type make_key_comments(const allocator_type& alloc) {
            if constexpr (JsoncAllowComments) {
                using entry = typename key_comments_map_type::value_type;
                return key_comments_map_type(0, string_hash{}, string_equal{}, nested_allocator_t<allocator_type, entry>(alloc));
            } else {
                return {};
            }
        }
        static key_comments_map_type copy_key_comments(const key_comments_map_type& other, const allocator_type& alloc) {
            if constexpr (JsoncAllowComments) {
                using entry = typename key_comments_map_type::value_type;
                return key_comments_map_type(other, nested_allocator_t<allocator_type, entry>(alloc));
            } else {
                return {};
            }
        }
        static key_comments_map_type move_key_comments(key_comments_map_type&& other, const allocator_type& alloc) {
            if constexpr (JsoncAllowComments) {
                using entry = typename key_comments_map_type::value_type;
                return key_comments_map_type(std::move(other), nested_allocator_t<allocator_type, entry>(alloc));
            } else {
                return {};
            }
        }
        key_comments& key_comments_for(std::string_view key)
            requires(JsoncAllowComments)
        {
            const auto alloc = root_allocator<allocator_type>(key_comments_.get_allocator());
            return key_comments_.try_emplace(string_type(key, rebind_allocator_t<allocator_type, char>(alloc))).first->second;
        }
        template <bool O, bool A, typename OtherAllocator>
        friend class basic_jsonc;
        template <typename>
        friend class serialization_writer;
        friend class object_parser_access;
        map_type                                             storage_{};
        JSONC_DETAIL_NO_UNIQUE_ADDRESS key_comments_map_type key_comments_{};
    };

    /// Array storage backed by a vector; vector invalidation rules apply.
    class basic_array {
    public:
        using allocator_type         = Allocator;
        using storage_type           = std::vector<basic_jsonc, nested_allocator_t<allocator_type, basic_jsonc>>;
        using jsonc_type             = basic_jsonc;
        using iterator               = typename storage_type::iterator;
        using const_iterator         = typename storage_type::const_iterator;
        using reverse_iterator       = typename storage_type::reverse_iterator;
        using const_reverse_iterator = typename storage_type::const_reverse_iterator;

    public:
        /**
         * Construct an empty array.
         * @return An array with no elements.
         */
        basic_array() = default;
        explicit basic_array(const allocator_type& alloc) : storage_(nested_allocator_t<allocator_type, basic_jsonc>(alloc)) {}
        basic_array(const basic_array& other, const allocator_type& alloc)
        : storage_(other.storage_, nested_allocator_t<allocator_type, basic_jsonc>(alloc)) {}
        basic_array(basic_array&& other, const allocator_type& alloc)
        : storage_(std::move(other.storage_), nested_allocator_t<allocator_type, basic_jsonc>(alloc)) {}
        basic_array(const basic_array&) = default;
        basic_array(basic_array&&)      = default;
        basic_array& operator=(const basic_array& other) {
            if (this != &other) { storage_ = other.storage_; }
            return *this;
        }
        basic_array& operator=(basic_array&& other) noexcept(std::is_nothrow_move_assignable_v<storage_type>) {
            if (this != &other) { storage_ = std::move(other.storage_); }
            return *this;
        }
        [[nodiscard]] allocator_type get_allocator() const { return root_allocator<allocator_type>(storage_.get_allocator()); }
        friend void                  swap(basic_array& left, basic_array& right) {
            if (&left == &right) { return; }
            if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_swap::value) {
                left.storage_.swap(right.storage_);
            } else {
                assert(left.get_allocator() == right.get_allocator());
                left.storage_.swap(right.storage_);
            }
        }
        /**
         * Construct an array from an initializer list.
         * @param val Elements to copy into the array.
         * @return An array containing the supplied values in order.
         */
        basic_array(std::initializer_list<basic_jsonc> val);

        /**
         * Access an element without bounds checking.
         * @param index Zero-based element position.
         * @return A mutable reference to the selected element.
         * @pre @p index is less than size().
         * @note The reference may be invalidated by vector-modifying operations.
         */
        [[nodiscard]] constexpr basic_jsonc& operator[](std::size_t index) noexcept;
        /**
         * Access an element without bounds checking.
         * @param index Zero-based element position.
         * @return A const reference to the selected element.
         * @pre @p index is less than size().
         * @note The reference may be invalidated by vector-modifying operations.
         */
        [[nodiscard]] constexpr JSONC_RESULT(const basic_jsonc&) operator[](std::size_t index) const noexcept;

        /**
         * Access an element with bounds checking.
         * @param index Zero-based element position.
         * @return A mutable borrowed reference to the selected element.
         * @throws out_of_range if @p index is not less than size() and exceptions are enabled.
         */
        [[nodiscard]] constexpr JSONC_RESULT(basic_jsonc&) at(std::size_t index);
        /**
         * Access an element with bounds checking.
         * @param index Zero-based element position.
         * @return A const borrowed reference to the selected element.
         * @throws out_of_range if @p index is not less than size() and exceptions are enabled.
         */
        [[nodiscard]] constexpr JSONC_RESULT(const basic_jsonc&) at(std::size_t index) const;

        /**
         * Get the number of elements.
         * @return The current element count.
         */
        [[nodiscard]] constexpr std::size_t size() const noexcept;

        /**
         * Remove all elements.
         * @return No value.
         * @note All references, pointers, and iterators into the array are invalidated.
         */
        void clear() noexcept;

        /**
         * Test whether the array has no elements.
         * @return `true` when size() is zero.
         */
        [[nodiscard]] constexpr bool empty() const noexcept;

        /**
         * Append a copy of a value.
         * @param val Value to copy to the end of the array.
         * @return No value.
         * @note Reallocation may invalidate references and iterators into the array.
         */
        void push_back(const basic_jsonc& val);
        /**
         * Append a value by move.
         * @param val Value to move to the end of the array.
         * @return No value.
         * @note Reallocation may invalidate references and iterators into the array.
         */
        void push_back(basic_jsonc&& val);

        /**
         * Construct a value at the end of the array.
         * @param args Arguments forwarded to the value constructor.
         * @return A reference to the appended value.
         * @note Reallocation may invalidate references and iterators into the array.
         */
        template <typename... Args>
        basic_jsonc& emplace_back(Args&&... args);

        /**
         * Erase one element by position.
         * @param where Zero-based position to erase.
         * @return `true` if an element was erased, or `false` when @p where is out of range.
         * @note Erasure invalidates iterators and references at or after the erased position.
         */
        bool erase(std::size_t where);
        /**
         * Erase a half-open range of elements.
         * @param first Inclusive first position.
         * @param last Exclusive end position.
         * @return `true` if the range satisfies `first < last < size()` and is erased; otherwise `false`.
         * @note The end position must be strictly less than size(); an empty range is rejected.
         * @note Erasure invalidates iterators and references at or after @p first.
         */
        bool erase(std::size_t first, std::size_t last);

        /**
         * Access the first element.
         * @return A const borrowed reference to the first element.
         * @pre The array is not empty.
         */
        [[nodiscard]] const basic_jsonc& front() const noexcept;
        /**
         * Access the first element.
         * @return A mutable borrowed reference to the first element.
         * @pre The array is not empty.
         */
        [[nodiscard]] basic_jsonc& front() noexcept;

        /**
         * Access the last element.
         * @return A const borrowed reference to the last element.
         * @pre The array is not empty.
         */
        [[nodiscard]] const basic_jsonc& back() const noexcept;
        /**
         * Access the last element.
         * @return A mutable borrowed reference to the last element.
         * @pre The array is not empty.
         */
        [[nodiscard]] basic_jsonc& back() noexcept;

        /**
         * Erase the element at an iterator position.
         * @param where Iterator to a valid element in this array.
         * @return Iterator to the element following the erased one, or end().
         * @pre @p where is dereferenceable and belongs to this array.
         * @note Iterators and references at or after the erased position are invalidated.
         */
        iterator erase(const_iterator where);
        /**
         * Erase an iterator range.
         * @param first Iterator to the first element to erase.
         * @param last Iterator to the element following the erased range.
         * @return Iterator to the element that followed the range, or end().
         * @pre Both iterators belong to this array and [@p first, @p last) is a valid range.
         * @note Iterators and references at or after @p first are invalidated.
         */
        iterator erase(const_iterator first, const_iterator last);

        /**
         * Serialize this array.
         * @param indent Spaces per nesting level; a negative value selects compact output.
         * @param ensure_ascii Escape non-ASCII characters.
         * @param ignore_comments Omit stored comments.
         * @param multi_line_comments_format Format multiple comments as a multiline block.
         * @param sanitize_block_comments Remove block comment terminators from output; false reports an error instead.
         * @return Serialized text, or an expected result when JSONC_USE_EXPECTED is set.
         * @throws serialization_error for non-finite floating-point values, invalid UTF-8, or comments that cannot be serialized safely.
         * @note With JSONC_NO_EXCEPTION alone, serialization errors abort; use try_dump to detect them.
         * @note Allocation failures are not guaranteed to be recoverable in no-exception modes.
         */
        [[nodiscard]] JSONC_SERIALIZATION_RESULT(string_type) dump(
            int  indent                     = 4,
            bool ensure_ascii               = false,
            bool ignore_comments            = false,
            bool multi_line_comments_format = true,
            bool sanitize_block_comments    = true
        ) const;

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
        /**
         * Serialize this array, returning an empty optional on serialization errors.
         * @param indent Spaces per nesting level; a negative value selects compact output.
         * @param ensure_ascii Escape non-ASCII characters.
         * @param ignore_comments Omit stored comments.
         * @param multi_line_comments_format Format multiple comments as a multiline block.
         * @param sanitize_block_comments Remove block comment terminators from output; false reports an error instead.
         * @return Serialized text, or an empty optional for non-finite floating-point values, invalid UTF-8, or unsafe comments.
         * @note Allocation failures are not guaranteed to be recoverable.
         */
        [[nodiscard]] std::optional<string_type> try_dump(
            int  indent                     = 4,
            bool ensure_ascii               = false,
            bool ignore_comments            = false,
            bool multi_line_comments_format = true,
            bool sanitize_block_comments    = true
        ) const;
#endif

        /**
         * Check nested strings and keys for valid UTF-8.
         * @return True when all nested strings and object keys contain valid UTF-8.
         * @note Comments are not checked or escaped. Mutation invalidates the result.
         */
        [[nodiscard]] bool validate_ascii() const noexcept;

        /**
         * Get the mutable beginning of the element range.
         * @return An iterator to the first element, or end() when empty.
         */
        [[nodiscard]] iterator begin() noexcept;
        /**
         * Get the mutable end sentinel of the element range.
         * @return An iterator one past the last element.
         */
        [[nodiscard]] iterator end() noexcept;

        /**
         * Get the const beginning of the element range.
         * @return A const iterator to the first element, or end() when empty.
         */
        [[nodiscard]] const_iterator begin() const noexcept;
        /**
         * Get the const end sentinel of the element range.
         * @return A const iterator one past the last element.
         */
        [[nodiscard]] const_iterator end() const noexcept;

        /**
         * Get the const beginning of the element range.
         * @return A const iterator to the first element, or cend() when empty.
         */
        [[nodiscard]] const_iterator cbegin() const noexcept;
        /**
         * Get the const end sentinel of the element range.
         * @return A const iterator one past the last element.
         */
        [[nodiscard]] const_iterator cend() const noexcept;

        /**
         * Get the mutable beginning of the reverse element range.
         * @return A reverse iterator to the last element, or rend() when empty.
         */
        [[nodiscard]] reverse_iterator rbegin() noexcept;
        /**
         * Get the mutable reverse end sentinel.
         * @return A reverse iterator one past the first element in reverse order.
         */
        [[nodiscard]] reverse_iterator rend() noexcept;

        /**
         * Get the const beginning of the reverse element range.
         * @return A const reverse iterator to the last element, or rend() when empty.
         */
        [[nodiscard]] const_reverse_iterator rbegin() const noexcept;
        /**
         * Get the const reverse end sentinel.
         * @return A const reverse iterator one past the first element in reverse order.
         */
        [[nodiscard]] const_reverse_iterator rend() const noexcept;

        /**
         * Get the const beginning of the reverse element range.
         * @return A const reverse iterator to the last element, or crend() when empty.
         */
        [[nodiscard]] const_reverse_iterator crbegin() const noexcept;
        /**
         * Get the const reverse end sentinel.
         * @return A const reverse iterator one past the first element in reverse order.
         */
        [[nodiscard]] const_reverse_iterator crend() const noexcept;

        /**
         * Append values that are not already present.
         * @param other Source array whose values are considered in order.
         * @return No value.
         * @note Equality uses basic_jsonc value equality; comments are not considered.
         */
        void deep_merge(const basic_array& other);
        /**
         * Merge values from a JSON value.
         * @param other Value that must contain an array.
         * @return Success, or a configured error if @p other is not an array.
         */
        JSONC_RESULT(void) deep_merge(const basic_jsonc& other);

        /**
         * Copy comments for equal elements from another array.
         * @param other Source array; comments are copied to the first equal local element, when present.
         * @return No value.
         */
        void merge_comments(const basic_array& other)
            requires(JsoncAllowComments);
        /**
         * Move each element's after-comments before that element and normalize nested values.
         * @return No value.
         */
        void move_comments_to_before()
            requires(JsoncAllowComments);

        /**
         * Compare array elements in order.
         * @param other Array to compare against.
         * @return `true` if both arrays contain equal values in the same order.
         */
        [[nodiscard]] bool operator==(const basic_array& other) const;
        /**
         * Compare against a JSON value.
         * @param other Value to compare.
         * @return `true` if @p other holds an equal array; `false` for other JSON types.
         */
        [[nodiscard]] bool operator==(const basic_jsonc& other) const;

    private:
        template <bool O, bool A, typename OtherAllocator>
        friend class basic_jsonc;
        storage_type storage_{};
    };

public:
    /// Variant containing the internal representation selected by value_type.
    using type_variant = std::variant<
        std::monostate,
        bool,
        std::int64_t,
        std::uint64_t,
        long double,
        string_type,
        basic_object,
        basic_array,
        big_integer_type,
        high_precision_float_type>;

    /// Object representation for this value configuration.
    using object_type = basic_object;
    /// Array representation for this value configuration.
    using array_type = basic_array;

public:
    /**
     * Iterator over values of a JSON value.
     * Object and array values are traversed in their configured order; a
     * non-null scalar is a one-element range and null is an empty range.
     * Dereferencing this iterator yields a reference to the current JSON value.
     * This is distinct from basic_object's key/value entry iterators.
     */
    template <bool IteratorIsConst, bool IteratorReverse>
    class basic_iterator {
    public:
        using reference = std::conditional_t<IteratorIsConst, const basic_jsonc, basic_jsonc>&; ///< Referenced value type.
        using pointer   = std::add_pointer_t<reference>;                                        ///< Pointer to value.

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
        [[nodiscard]] static basic_iterator make_begin(auto& var) {
            basic_iterator result{};
            visit_valid_storage(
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
                        result.iterator_.template emplace<0>(
                            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): scalar/null end sentinel is one past this value.
                            std::addressof(var) + 1
                        );
                    } else {
                        result.iterator_.template emplace<0>(std::addressof(var));
                    }
                },
                var.storage_,
                "cannot begin JSON value range: a failed mutation left the value without an active alternative"
            );
            return result;
        }

        /// Build the end iterator for @p var, in reverse order when Reserve is true.
        template <bool Reserve>
        [[nodiscard]] static basic_iterator make_end(auto& var) {
            basic_iterator result{};
            visit_valid_storage(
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
                        result.iterator_.template emplace<0>(
                            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): scalar end sentinel is one past this value.
                            std::addressof(var) + 1
                        );
                    }
                },
                var.storage_,
                "cannot end JSON value range: a failed mutation left the value without an active alternative"
            );
            return result;
        }

    public:
        /**
         * Access the current value.
         * @return A mutable or const reference, according to IteratorIsConst.
         * @pre This iterator is dereferenceable and is not equal to its range's end.
         * @note For object traversal, the internal map iterator is adapted to reference the mapped JSON value; items()
         * exposes the underlying map-entry iterator instead.
         */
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

        /**
         * Access the current value through a pointer.
         * @return A pointer to the value referenced by operator*().
         * @pre This iterator is dereferenceable and is not equal to its range's end.
         */
        [[nodiscard]] pointer operator->() const noexcept { return std::addressof(**this); }

        /**
         * Advance to the next value.
         * @return A reference to this iterator after advancement.
         * @pre The iterator is not the end iterator.
         */
        basic_iterator& operator++() noexcept {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): scalar iterators advance from the value to its one-past sentinel.
            std::visit([](auto& val) { ++val; }, iterator_);
            return *this;
        }

        /**
         * Advance to the next value.
         * @return A copy of the iterator's position before advancement.
         * @pre The iterator is not the end iterator.
         */
        basic_iterator operator++(int) noexcept {
            basic_iterator tmp = *this;
            ++*this;
            return tmp;
        }

        /**
         * Retreat to the previous value.
         * @return A reference to this iterator after retreat.
         * @pre The iterator is decrementable within its range.
         */
        basic_iterator& operator--() noexcept {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the decrementable scalar position is the one-past sentinel.
            std::visit([](auto& val) { --val; }, iterator_);
            return *this;
        }

        /**
         * Retreat to the previous value.
         * @return A copy of the iterator's position before retreat.
         * @pre The iterator is decrementable within its range.
         */
        basic_iterator operator--(int) noexcept {
            basic_iterator tmp = *this;
            --*this;
            return tmp;
        }

        /**
         * Compare iterator positions.
         * @param r Iterator to compare with.
         * @return `true` when both iterators hold equal underlying positions.
         */
        [[nodiscard]] bool operator==(basic_iterator const& r) const noexcept { return this->iterator_ == r.iterator_; }
    };

    /**
     * Borrowed mutable range of object entries returned by items().
     * The range exposes const keys and mutable JSON values regardless of backend.
     * The referenced object must outlive this proxy.
     */
    class iterator_proxy {
    public:
        using iterator = typename basic_object::iterator;
        [[nodiscard]] iterator begin() noexcept { return self_.begin(); }
        [[nodiscard]] iterator end() noexcept { return self_.end(); }

    private:
        friend class basic_jsonc;
        basic_object& self_;
        /**
         * Borrow an object for an entry range.
         * @param self Object whose underlying map is exposed.
         * @return A proxy referring to @p self.
         * @note The object must outlive the proxy and its iterators.
         */
        explicit iterator_proxy(basic_object& self) : self_(self) {}
    };

    /**
     * Borrowed const range of object entries returned by items().
     * The range exposes const keys and const JSON values regardless of backend.
     * The object must outlive this proxy.
     */
    class const_iterator_proxy {
    public:
        using iterator = typename basic_object::const_iterator;
        [[nodiscard]] iterator begin() const noexcept { return self_.begin(); }
        [[nodiscard]] iterator end() const noexcept { return self_.end(); }

    private:
        friend class basic_jsonc;
        const basic_object& self_;
        /**
         * Borrow an object for a const entry range.
         * @param self Object whose underlying map is exposed.
         * @return A proxy referring to @p self.
         * @note The object must outlive the proxy and its iterators.
         */
        explicit const_iterator_proxy(const basic_object& self) : self_(self) {}
    };

public:
    using iterator               = basic_iterator<false, false>; ///< Mutable value iterator.
    using const_iterator         = basic_iterator<true, false>;  ///< Const value iterator.
    using reverse_iterator       = basic_iterator<false, true>;  ///< Mutable reverse value iterator.
    using const_reverse_iterator = basic_iterator<true, true>;   ///< Const reverse value iterator.

public:
    // Implicit conversions are part of the JSON value API.
    // NOLINTBEGIN(google-explicit-constructor)
    /**
     * Construct a null value.
     * @return A value whose discriminator is value_type::null.
     */
    [[nodiscard]] basic_jsonc() noexcept = default;
    explicit basic_jsonc(const allocator_type& alloc)
    : allocator_(alloc),
      before_comments_(make_comments(alloc)),
      after_comments_(make_comments(alloc)) {}
    basic_jsonc(const basic_jsonc& other)
    : basic_jsonc(other, std::allocator_traits<allocator_type>::select_on_container_copy_construction(other.allocator_)) {}
    basic_jsonc(basic_jsonc&&) = default;
    basic_jsonc(const basic_jsonc& other, const allocator_type& alloc)
    : allocator_(alloc),
      before_comments_(copy_comments(other.before_comments_, alloc)),
      after_comments_(copy_comments(other.after_comments_, alloc)) {
        copy_storage(other.storage_, alloc);
    }
    basic_jsonc(basic_jsonc&& other, const allocator_type& alloc)
    : allocator_(alloc),
      before_comments_(move_comments(std::move(other.before_comments_), alloc)),
      after_comments_(move_comments(std::move(other.after_comments_), alloc)) {
        move_storage(std::move(other.storage_), alloc);
    }
    basic_jsonc& operator=(const basic_jsonc& other) {
        if (this != &other) {
            if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_copy_assignment::value) {
                storage_         = other.storage_;
                before_comments_ = other.before_comments_;
                after_comments_  = other.after_comments_;
                allocator_       = other.allocator_;
            } else {
                basic_jsonc copy(other, allocator_);
                storage_         = std::move(copy.storage_);
                before_comments_ = std::move(copy.before_comments_);
                after_comments_  = std::move(copy.after_comments_);
            }
        }
        return *this;
    }
    basic_jsonc& operator=(basic_jsonc&& other) noexcept(
        std::allocator_traits<allocator_type>::propagate_on_container_move_assignment::value && std::is_nothrow_move_assignable_v<type_variant>
        && std::is_nothrow_move_assignable_v<comments_type> && std::is_nothrow_move_assignable_v<allocator_type>
    ) {
        if (this != &other) {
            if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_move_assignment::value) {
                storage_         = std::move(other.storage_);
                before_comments_ = std::move(other.before_comments_);
                after_comments_  = std::move(other.after_comments_);
                allocator_       = std::move(other.allocator_);
            } else {
                basic_jsonc moved(std::move(other), allocator_);
                storage_         = std::move(moved.storage_);
                before_comments_ = std::move(moved.before_comments_);
                after_comments_  = std::move(moved.after_comments_);
            }
        }
        return *this;
    }
    template <typename T>
        requires(std::is_arithmetic_v<std::remove_cvref_t<T>> || std::is_convertible_v<T, std::string_view>)
    basic_jsonc& operator=(T&& value) {
        if constexpr (std::is_convertible_v<T, std::string_view>) {
            if constexpr (std::is_convertible_v<T, const char*>) {
                return *this = basic_jsonc(static_cast<const char*>(std::forward<T>(value)), allocator_);
            } else {
                return *this = basic_jsonc(std::string_view(std::forward<T>(value)), allocator_);
            }
        } else {
            return *this = basic_jsonc(std::forward<T>(value), allocator_);
        }
    }
    [[nodiscard]] allocator_type get_allocator() const { return allocator_; }
    friend void                  swap(basic_jsonc& left, basic_jsonc& right) {
        if (&left == &right) { return; }
        if constexpr (std::allocator_traits<allocator_type>::propagate_on_container_swap::value) {
            using std::swap;
            swap(left.allocator_, right.allocator_);
            left.storage_.swap(right.storage_);
            swap(left.before_comments_, right.before_comments_);
            swap(left.after_comments_, right.after_comments_);
        } else {
            assert(left.allocator_ == right.allocator_);
            left.storage_.swap(right.storage_);
            std::swap(left.before_comments_, right.before_comments_);
            std::swap(left.after_comments_, right.after_comments_);
        }
    }

    /**
     * Construct the default value for a discriminator.
     * @param type Alternative to default-construct.
     * @return The selected default value, or null when @p type is not a valid alternative discriminator.
     */
    [[nodiscard]] basic_jsonc(value_type type) { emplace(type); }
    basic_jsonc(value_type type, const allocator_type& alloc) : basic_jsonc(alloc) { emplace(type); }

    /**
     * Construct a null value.
     * @return A null JSON value.
     */
    [[nodiscard]] constexpr basic_jsonc(std::nullptr_t) noexcept : storage_(std::monostate()) {};
    basic_jsonc(std::nullptr_t, const allocator_type& alloc) : basic_jsonc(alloc) {}

    /**
     * Construct a boolean value.
     * @param val Boolean to store.
     * @return A JSON boolean containing @p val.
     */
    [[nodiscard]] constexpr basic_jsonc(bool val) noexcept : storage_(val) {};
    basic_jsonc(bool val, const allocator_type& alloc) : basic_jsonc(alloc) { storage_ = val; }

    /**
     * Construct a signed integer value.
     * @tparam T Signed integral source type.
     * @param val Integer value converted to std::int64_t.
     * @return A JSON signed-integer value.
     */
    template <std::signed_integral T>
    [[nodiscard]] constexpr basic_jsonc(T val) noexcept : storage_(static_cast<std::int64_t>(val)) {}
    template <std::signed_integral T>
    basic_jsonc(T val, const allocator_type& alloc) : basic_jsonc(alloc) {
        storage_ = static_cast<std::int64_t>(val);
    }

    /**
     * Construct an unsigned integer value.
     * @tparam T Unsigned integral source type other than bool.
     * @param val Integer value converted to std::uint64_t.
     * @return A JSON unsigned-integer value.
     */
    template <std::unsigned_integral T>
        requires(!std::same_as<T, bool>)
    [[nodiscard]] constexpr basic_jsonc(T val) noexcept : storage_(static_cast<std::uint64_t>(val)) {}
    template <std::unsigned_integral T>
        requires(!std::same_as<T, bool>)
    basic_jsonc(T val, const allocator_type& alloc) : basic_jsonc(alloc) {
        storage_ = static_cast<std::uint64_t>(val);
    }

    /**
     * Construct a string by copying a view into owned storage.
     * @param val Text to copy; it need not be null-terminated.
     * @return A JSON string containing the viewed characters.
     */
    [[nodiscard]] basic_jsonc(std::string_view val) : basic_jsonc(val, allocator_type{}) {}
    basic_jsonc(std::string_view val, const allocator_type& alloc) : basic_jsonc(alloc) {
        storage_.template emplace<string_type>(val, rebind_allocator_t<allocator_type, char>(alloc));
    }
    /**
     * Construct a string from a NUL-terminated pointer.
     * @param val Non-null NUL-terminated string.
     * @throws type_error if @p val is null and exception mode is enabled.
     * @note A null pointer aborts in JSONC_NO_EXCEPTION and JSONC_USE_EXPECTED modes.
     */
    [[nodiscard]] basic_jsonc(const char* val) : basic_jsonc(checked_string_pointer(val)) {}
    basic_jsonc(const char* val, const allocator_type& alloc) : basic_jsonc(checked_string_pointer(val), alloc) {}
    /**
     * Construct a string by copying its contents into owned storage.
     * @param val String to copy.
     * @return A JSON string containing @p val.
     */
    [[nodiscard]] basic_jsonc(const std::string& val) : basic_jsonc(std::string_view(val)) {}
    basic_jsonc(const std::string& val, const allocator_type& alloc) : basic_jsonc(std::string_view(val), alloc) {}

    /**
     * Construct a floating-point value from double without decimal rounding.
     * @param val Value to convert to long double.
     * @return A JSON normal floating-point value.
     */
    [[nodiscard]] constexpr basic_jsonc(double val) noexcept : storage_(static_cast<long double>(val)) {};
    basic_jsonc(double val, const allocator_type& alloc) : basic_jsonc(alloc) { storage_ = static_cast<long double>(val); }
    /**
     * Construct a floating-point value rounded to six decimal places.
     * @param val Value rounded using round(val * 1e6) / 1e6 before conversion.
     * @return A JSON normal floating-point value.
     */
    [[nodiscard]] constexpr basic_jsonc(float val) noexcept : storage_(static_cast<long double>(std::round(val * 1e6) / 1e6)) {};
    basic_jsonc(float val, const allocator_type& alloc) : basic_jsonc(alloc) { storage_ = static_cast<long double>(std::round(val * 1e6) / 1e6); }
    /**
     * Construct a floating-point value.
     * @param val Value to store.
     * @return A JSON normal floating-point value.
     */
    [[nodiscard]] constexpr basic_jsonc(long double val) noexcept : storage_(val) {};
    basic_jsonc(long double val, const allocator_type& alloc) : basic_jsonc(alloc) { storage_ = val; }

    /**
     * Construct an owned string from a character array.
     * @tparam N Array extent, including its terminating character when present.
     * @param val Character array; the final character is excluded from the stored text.
     * @return A JSON string containing the first N-1 characters.
     * @note The overload assumes the final array character is a terminator.
     */
    template <std::size_t N>
    [[nodiscard]] basic_jsonc(char const (&val)[N]) : basic_jsonc(std::string_view{val, N - 1}) {}

    /**
     * Construct from an object representation.
     * @param val Object to copy, including its configured member storage and comments.
     * @return A JSON object value.
     */
    [[nodiscard]] basic_jsonc(const basic_object& val) : basic_jsonc(val, allocator_type{}) {}
    basic_jsonc(const basic_object& val, const allocator_type& alloc) : basic_jsonc(alloc) { storage_.template emplace<basic_object>(val, alloc); }
    /**
     * Construct from an array representation.
     * @param val Array to copy, including its elements and comments.
     * @return A JSON array value.
     */
    [[nodiscard]] basic_jsonc(const basic_array& val) : basic_jsonc(val, allocator_type{}) {}
    basic_jsonc(const basic_array& val, const allocator_type& alloc) : basic_jsonc(alloc) { storage_.template emplace<basic_array>(val, alloc); }
    /**
     * Construct from a textual big-integer representation.
     * @param val Representation to copy; its syntax is not validated.
     * @return A JSON textual big-integer value.
     */
    [[nodiscard]] basic_jsonc(const big_integer_type& val) : basic_jsonc(val, allocator_type{}) {}
    basic_jsonc(const big_integer_type& val, const allocator_type& alloc) : basic_jsonc(alloc) {
        storage_.template emplace<big_integer_type>(val, alloc);
    }
    /**
     * Construct from a textual high-precision floating-point representation.
     * @param val Representation to copy; its syntax is not validated.
     * @return A JSON textual high-precision floating-point value.
     */
    [[nodiscard]] basic_jsonc(const high_precision_float_type& val) : basic_jsonc(val, allocator_type{}) {}
    basic_jsonc(const high_precision_float_type& val, const allocator_type& alloc) : basic_jsonc(alloc) {
        storage_.template emplace<high_precision_float_type>(val, alloc);
    }

    /**
     * Construct an object from key/value pairs.
     * @param val Pairs to copy into the object.
     * @return A JSON object containing the first occurrence of each key; later duplicates are ignored.
     */
    [[nodiscard]] constexpr basic_jsonc(std::initializer_list<std::pair<std::string, basic_jsonc>> val)
    : storage_(std::in_place_type<basic_object>, val) {}

    /**
     * Copy a value from another ordering/comment configuration.
     * @tparam IsOrdered Source object ordering configuration.
     * @tparam AllowComments Source comment-storage configuration.
     * @param other Source value; nested objects and arrays are converted to this specialization's configuration.
     * @return A converted copy, preserving value data and comments supported by this configuration.
     */
    template <bool IsOrdered, bool AllowComments, typename OtherAllocator>
    [[nodiscard]] basic_jsonc(const basic_jsonc<IsOrdered, AllowComments, OtherAllocator>& other) : basic_jsonc(other, allocator_type{}) {}
    template <bool IsOrdered, bool AllowComments, typename OtherAllocator>
    basic_jsonc(const basic_jsonc<IsOrdered, AllowComments, OtherAllocator>& other, const allocator_type& alloc) : basic_jsonc(alloc) {
        copy_converted(other);
    }

    /**
     * Move-construct from another ordering/comment configuration.
     * @tparam IsOrdered Source object ordering configuration.
     * @tparam AllowComments Source comment-storage configuration.
     * @param other Source value to convert and move from.
     * @return A value converted to this specialization's configuration.
     */
    template <bool IsOrdered, bool AllowComments, typename OtherAllocator>
    [[nodiscard]] basic_jsonc(basic_jsonc<IsOrdered, AllowComments, OtherAllocator>&& other) : basic_jsonc(other, allocator_type{}) {}
    template <bool IsOrdered, bool AllowComments, typename OtherAllocator>
    basic_jsonc(basic_jsonc<IsOrdered, AllowComments, OtherAllocator>&& other, const allocator_type& alloc)
    : basic_jsonc(static_cast<const basic_jsonc<IsOrdered, AllowComments, OtherAllocator>&>(other), alloc) {}
    // NOLINTEND(google-explicit-constructor)

    /**
     * Copy-assign from another ordering/comment configuration.
     * @tparam IsOrdered Source object ordering configuration.
     * @tparam AllowComments Source comment-storage configuration.
     * @param other Source value to convert and copy.
     * @return A reference to this value after assignment.
     */
    template <bool IsOrdered, bool AllowComments, typename OtherAllocator>
    basic_jsonc& operator=(const basic_jsonc<IsOrdered, AllowComments, OtherAllocator>& other) {
        basic_jsonc copy(other, allocator_);
        return *this = std::move(copy);
    }

    /**
     * Move-assign from another ordering/comment configuration.
     * @tparam IsOrdered Source object ordering configuration.
     * @tparam AllowComments Source comment-storage configuration.
     * @param other Source value to convert and move from.
     * @return A reference to this value after assignment.
     */
    template <bool IsOrdered, bool AllowComments, typename OtherAllocator>
    basic_jsonc& operator=(basic_jsonc<IsOrdered, AllowComments, OtherAllocator>&& other) {
        return *this = static_cast<const basic_jsonc<IsOrdered, AllowComments, OtherAllocator>&>(other);
    }

    /**
     * Replace the stored value with a default-constructed alternative.
     * @param type Discriminator of the alternative to construct.
     * @return No value.
     * @note An invalid discriminator leaves the current value unchanged.
     */
    void emplace(value_type type) {
        switch (type) {
        case value_type::null:
            storage_.template emplace<std::monostate>();
            break;
        case value_type::boolean:
            storage_.template emplace<bool>();
            break;
        case value_type::number_integer_signed:
            storage_.template emplace<std::int64_t>();
            break;
        case value_type::number_integer_unsigned:
            storage_.template emplace<std::uint64_t>();
            break;
        case value_type::number_floating_point:
            storage_.template emplace<long double>();
            break;
        case value_type::string:
            storage_.template emplace<string_type>(rebind_allocator_t<allocator_type, char>(allocator_));
            break;
        case value_type::object:
            storage_.template emplace<basic_object>(allocator_);
            break;
        case value_type::array:
            storage_.template emplace<basic_array>(allocator_);
            break;
        case value_type::number_big_integer:
            storage_.template emplace<big_integer_type>(allocator_);
            break;
        case value_type::number_high_precision_float:
            storage_.template emplace<high_precision_float_type>(allocator_);
            break;
        default:
            break;
        }
    }

    /**
     * Get the active value discriminator.
     * @return The value_type corresponding to the stored variant alternative.
     */
    [[nodiscard]] constexpr value_type type() const noexcept;
    /**
     * Get a descriptive name for the active type.
     * @return A view of static storage naming the current type; no value-owned lifetime is involved.
     */
    [[nodiscard]] constexpr std::string_view type_name() const noexcept;

    /**
     * Test whether this value has a specific discriminator.
     * @param value_type Discriminator to compare against.
     * @return `true` when the active type equals @p value_type.
     */
    [[nodiscard]] constexpr bool hold(value_type value_type) const noexcept;

    /**
     * Test whether this value is null.
     * @return `true` when the active alternative is null.
     */
    [[nodiscard]] constexpr bool is_null() const noexcept;
    /**
     * Test whether this value is boolean.
     * @return `true` when the active alternative is boolean.
     */
    [[nodiscard]] constexpr bool is_boolean() const noexcept;
    /**
     * Test whether this value is a signed built-in integer.
     * @return `true` only for the signed 64-bit integer alternative.
     */
    [[nodiscard]] constexpr bool is_number_signed() const noexcept;
    /**
     * Test whether this value is an unsigned built-in integer.
     * @return `true` only for the unsigned 64-bit integer alternative.
     */
    [[nodiscard]] constexpr bool is_number_unsigned() const noexcept;
    /**
     * Test whether this value is a built-in integer.
     * @return `true` for either the signed or unsigned 64-bit integer alternative.
     */
    [[nodiscard]] constexpr bool is_number_normal_integer() const noexcept;
    /**
     * Test whether this value stores a textual big integer.
     * @return `true` only for the textual big-integer alternative.
     */
    [[nodiscard]] constexpr bool is_number_big_inteager() const noexcept;
    /**
     * Test whether this value is any integer representation.
     * @return `true` for signed, unsigned, or textual big-integer alternatives.
     */
    [[nodiscard]] constexpr bool is_number_integer() const noexcept;
    /**
     * Test whether this value is a built-in floating-point value.
     * @return `true` only for the long double alternative.
     */
    [[nodiscard]] constexpr bool is_number_normal_float() const noexcept;
    /**
     * Test whether this value stores a textual high-precision float.
     * @return `true` only for the textual high-precision-float alternative.
     */
    [[nodiscard]] constexpr bool is_number_high_precision_float() const noexcept;
    /**
     * Test whether this value is either floating-point representation.
     * @return `true` for long double or textual high-precision-float storage.
     */
    [[nodiscard]] constexpr bool is_number_float() const noexcept;
    /**
     * Test whether this value is a built-in numeric representation.
     * @return `true` for signed integer, unsigned integer, or long double storage.
     */
    [[nodiscard]] constexpr bool is_normal_number() const noexcept;
    /**
     * Test whether this value uses textual numeric storage.
     * @return `true` for textual big-integer or textual high-precision-float storage.
     */
    [[nodiscard]] constexpr bool is_high_precision_number() const noexcept;
    /**
     * Test whether this value is numeric.
     * @return `true` for any integer or floating-point representation.
     */
    [[nodiscard]] constexpr bool is_number() const noexcept;
    /**
     * Test whether this value is a string.
     * @return `true` when the active alternative is string.
     */
    [[nodiscard]] constexpr bool is_string() const noexcept;
    /**
     * Test whether this value is an object.
     * @return `true` when the active alternative is object.
     */
    [[nodiscard]] constexpr bool is_object() const noexcept;
    /**
     * Test whether this value is an array.
     * @return `true` when the active alternative is array.
     */
    [[nodiscard]] constexpr bool is_array() const noexcept;
    /**
     * Test whether this value is primitive under this library's classification.
     * @return `true` for null, string, or any numeric representation; booleans are excluded.
     */
    [[nodiscard]] constexpr bool is_primitive() const noexcept;
    /**
     * Test whether this value is structured.
     * @return `true` for object or array values.
     */
    [[nodiscard]] constexpr bool is_structured() const noexcept;

    /**
     * Test whether a failed mutation left this value without an active alternative.
     * @return True if the value has no active alternative.
     */
    [[nodiscard]] constexpr bool is_valueless() const noexcept { return storage_.valueless_by_exception(); }

    /**
     * Check whether this value has an active alternative.
     * @return An empty successful result in expected mode.
     * @throws invalid_state in exception mode when the value is valueless.
     * @note In expected mode, a valueless value reports error_type::invalid_state.
     * In pure no-exception mode it aborts; use is_valueless() for a non-terminating check.
     */
#ifdef JSONC_USE_EXPECTED
    [[nodiscard]]
#endif
    JSONC_RESULT(void) check_valid() const {
        if (is_valueless()) {
            JSONC_DETAIL_THROW_EXCEPTION(invalid_state, "JSON value has no active alternative after a failed mutation", get_allocator());
        }
#ifdef JSONC_USE_EXPECTED
        return JSONC_DETAIL_MAKE_VOID_RESULT();
#endif
    }

    /**
     * Get the value's range size.
     * @return Object member count or array element count; zero for null and one for any other scalar.
     * @throws invalid_state in exception mode if a failed mutation left the value without an active alternative.
     * @note In expected and no-exception modes, a valueless value aborts; check is_valueless() first.
     */
    [[nodiscard]] constexpr std::size_t size() const;

    /**
     * Serialize this value.
     * @param indent Spaces per level; negative selects compact output.
     * @param ensure_ascii Escape non-ASCII characters.
     * @param ignore_comments Omit stored comments.
     * @param multi_line_comments_format Format multiple comments as a multiline block.
     * @param global_comments Include this value's own before/after comments.
     * @param sanitize_block_comments Remove block comment terminators from output; false reports an error instead.
     * @return Serialized text, or an expected result when JSONC_USE_EXPECTED is set.
     * @throws serialization_error for non-finite floating-point values, invalid UTF-8, or comments that cannot be serialized safely.
     * @note With JSONC_NO_EXCEPTION alone, serialization errors abort; use try_dump to detect them.
     * @note Allocation failures are not guaranteed to be recoverable in no-exception modes.
     */
    [[nodiscard]] JSONC_SERIALIZATION_RESULT(string_type) dump(
        int  indent                     = 4,
        bool ensure_ascii               = false,
        bool ignore_comments            = false,
        bool multi_line_comments_format = true,
        bool global_comments            = true,
        bool sanitize_block_comments    = true
    ) const;

#if defined(JSONC_NO_EXCEPTION) && !defined(JSONC_USE_EXPECTED)
    /**
     * Serialize this value, returning an empty optional on serialization errors.
     * @param indent Spaces per level; negative selects compact output.
     * @param ensure_ascii Escape non-ASCII characters.
     * @param ignore_comments Omit stored comments.
     * @param multi_line_comments_format Format multiple comments as a multiline block.
     * @param global_comments Include this value's own before/after comments.
     * @param sanitize_block_comments Remove block comment terminators from output; false reports an error instead.
     * @return Serialized text, or an empty optional for non-finite floating-point values, invalid UTF-8, or unsafe comments.
     * @note Allocation failures are not guaranteed to be recoverable.
     */
    [[nodiscard]] std::optional<string_type> try_dump(
        int  indent                     = 4,
        bool ensure_ascii               = false,
        bool ignore_comments            = false,
        bool multi_line_comments_format = true,
        bool global_comments            = true,
        bool sanitize_block_comments    = true
    ) const;
#endif

    /**
     * Check whether all strings and object keys contain valid UTF-8.
     * @return True when no string or object key contains invalid UTF-8.
     * @note Comments are not checked or escaped. Mutation invalidates the result.
     */
    [[nodiscard]] bool validate_ascii() const noexcept;

    /**
     * Access the stored value as its exact internal type.
     * @tparam T Requested internal alternative type.
     * @return A mutable reference to the stored object.
     * @throws type_error when exceptions are enabled and the active alternative is not exactly T.
     * @note T must be an internal type_variant alternative; any other T causes a compile-time assertion.
     * @note The reference is borrowed and may be invalidated when this value is reassigned or emplaced.
     */
    template <typename T>
    [[nodiscard]] JSONC_RESULT(T&) as();

    /**
     * Access the stored value as its exact internal type.
     * @tparam T Requested internal alternative type.
     * @return A const reference to the stored object.
     * @throws type_error when exceptions are enabled and the active alternative is not exactly T.
     * @note T must be an internal type_variant alternative; any other T causes a compile-time assertion.
     * @note The reference is borrowed and may be invalidated when this value is reassigned or emplaced.
     */
    template <typename T>
    [[nodiscard]] JSONC_RESULT(const T&) as() const;

    // Implicit conversions are part of the JSON value API.
    // NOLINTBEGIN(google-explicit-constructor)
    /**
     * Convert a compatible stored value to an arithmetic type.
     * @tparam T Arithmetic result type.
     * @return A converted number or boolean. Numeric zero is false and any finite nonzero number is true.
     * Textual numbers are checked exactly, without first rounding through a lower-precision floating type.
     * @note Range checks precede conversion and integer truncation toward zero. Negative numbers cannot convert
     * to unsigned integers. Floating-point rounding and underflow to zero are allowed, but finite values outside
     * the destination floating-point range are rejected. Same-type floating conversion preserves NaN and infinity.
     * @throws type_error when exceptions are enabled and the active alternative cannot be converted to T.
     * @throws out_of_range for an out-of-range number or non-finite conversion other than same-type floating.
     * @note JSONC_USE_EXPECTED returns conversion failures as unexpected; JSONC_NO_EXCEPTION alone aborts.
     */
    template <typename T>
        requires std::is_arithmetic_v<T>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /**
     * Copy a stored string using this value's allocator.
     * @tparam T Must be this JSON type's string_type.
     * @return An owned string using this value's allocator.
     * @throws type_error when exceptions are enabled and this value is not a string.
     * @note With JSONC_USE_EXPECTED, a type mismatch is returned as unexpected with generic_error_info
     * whose category() is error_type::type_error; with JSONC_NO_EXCEPTION
     * and no expected mode, it aborts.
     */
    template <typename T>
    [[nodiscard]] JSONC_RESULT(T) get() const
        requires std::same_as<T, string_type>;

    /**
     * Construct an array-like container from this array's elements.
     * @tparam T Range type accepted by is_array_like.
     * @return A T constructed from this value's array iterators.
     * @throws type_error when exceptions are enabled and this value is not an array.
     * @note In JSONC_USE_EXPECTED mode, elements are converted with get<value_type>(), propagating
     * their generic_error_info; JSON values are copied directly. Compatible range-only types retain
     * their original iterator construction.
     * A type mismatch is returned as unexpected with generic_error_info
     * whose category() is error_type::type_error; with
     * JSONC_NO_EXCEPTION and no expected mode, it aborts.
     */
    template <is_array_like T>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /**
     * Construct an object-like container from this object's members.
     * @tparam T Range type accepted by is_object_like.
     * @return A T constructed from this value's object iterators.
     * @throws type_error when exceptions are enabled and this value is not an object.
     * @note In JSONC_USE_EXPECTED mode, mapped values are converted with get<mapped_type>(), propagating
     * their generic_error_info; JSON values are copied directly. Compatible range-only types retain
     * their original iterator construction.
     * A type mismatch is returned as unexpected with generic_error_info
     * whose category() is error_type::type_error; with
     * JSONC_NO_EXCEPTION and no expected mode, it aborts.
     */
    template <is_object_like T>
    [[nodiscard]] JSONC_RESULT(T) get() const;

    /**
     * Get the textual big-integer representation.
     * @return A view of the stored integer text.
     * @throws type_error when exceptions are enabled unless this value stores a big integer.
     * @note The view is invalidated when this value is modified or destroyed.
     */
    [[nodiscard]] JSONC_RESULT(std::string_view) get_big_int_view() const;
    /**
     * Get an owned string containing integer text for any integer representation.
     * @return The stored big-integer text or a formatted built-in integer.
     * @throws type_error when exceptions are enabled if this value is not an integer.
     */
    [[nodiscard]] JSONC_RESULT(string_type) get_any_int_string() const;

    /**
     * Get the textual high-precision floating-point representation.
     * @return A view of the stored float text.
     * @throws type_error when exceptions are enabled unless this value stores a high-precision float.
     * @note The view is invalidated when this value is modified or destroyed.
     */
    [[nodiscard]] JSONC_RESULT(std::string_view) get_high_precision_float_view() const;
    /**
     * Get an owned string containing any floating-point representation.
     * @return The stored high-precision float text or a formatted long double.
     * @throws type_error when exceptions are enabled if this value is not a float.
     */
    [[nodiscard]] JSONC_RESULT(string_type) get_any_float_string() const;

    /**
     * Get an owned string containing any numeric representation.
     * @return The stored textual representation or a formatted built-in number.
     * @throws type_error when exceptions are enabled if this value is not numeric.
     */
    [[nodiscard]] JSONC_RESULT(string_type) get_any_number_string() const;

    /**
     * Find or insert an object member.
     * @param index Key to find or insert.
     * @return A mutable borrowed reference to the member value.
     * @throws type_error when exceptions are enabled if the value is neither null nor an object.
     * @note A null value is converted to an empty object before insertion. The reference may be invalidated by mutation.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) operator[](std::string_view index);
    /**
     * Find an object member without insertion.
     * @param index Key to find.
     * @return A const borrowed reference to the member value.
     * @throws type_error if the value is not an object and exceptions are enabled.
     * @throws out_of_range if the key is absent and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](std::string_view index) const;

    /**
     * Find or insert a member using a character-array key.
     * @tparam N Extent of the character array, including its presumed terminator.
     * @param index Key whose final array character is excluded from lookup.
     * @return A mutable borrowed reference to the member value.
     * @throws type_error when exceptions are enabled if the value is neither null nor an object.
     */
    template <std::size_t N>
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) operator[](char const (&index)[N]) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this forwards to object-key lookup, not array indexing.
        return operator[](std::string_view{index, N - 1});
    }
    /**
     * Find a member using a character-array key without insertion.
     * @tparam N Extent of the character array, including its presumed terminator.
     * @param index Key whose final array character is excluded from lookup.
     * @return A const borrowed reference to the member value.
     * @throws type_error if the value is not an object and exceptions are enabled.
     * @throws out_of_range if the key is absent and exceptions are enabled.
     */
    template <std::size_t N>
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](char const (&index)[N]) const {
        return operator[](std::string_view{index, N - 1});
    }

    /**
     * Access an array element without bounds checking.
     * @param index Zero-based element position.
     * @return A mutable borrowed reference to the element.
     * @pre This value is an array and @p index is less than its size.
     * @throws type_error when exceptions are enabled if this value is not an array.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) operator[](std::size_t index);
    /**
     * Access an array element without bounds checking.
     * @param index Zero-based element position.
     * @return A const borrowed reference to the element.
     * @pre This value is an array and @p index is less than its size.
     * @throws type_error when exceptions are enabled if this value is not an array.
     */
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) operator[](std::size_t index) const;

    /**
     * Access an object member without insertion.
     * @param index Key to find.
     * @return A mutable borrowed reference to the member value.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if the key is absent and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::string_view index);
    /**
     * Access an object member or insert a fallback copy.
     * @param index Key to find or insert.
     * @param default_value Value copied into the object if the key is absent.
     * @return A mutable borrowed reference to the existing or inserted value.
     * @throws type_error when exceptions are enabled unless this value is an object.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::string_view index, const basic_jsonc& default_value);
    /**
     * Access an object member without insertion.
     * @param index Key to find.
     * @return A const borrowed reference to the member value.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if the key is absent and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) at(std::string_view index) const;

    /**
     * Access an array element with bounds checking.
     * @param index Zero-based element position.
     * @return A mutable borrowed reference to the element.
     * @throws type_error if this value is not an array and exceptions are enabled.
     * @throws out_of_range if @p index is invalid and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) at(std::size_t index);
    /**
     * Access an array element with bounds checking.
     * @param index Zero-based element position.
     * @return A const borrowed reference to the element.
     * @throws type_error if this value is not an array and exceptions are enabled.
     * @throws out_of_range if @p index is invalid and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) at(std::size_t index) const;

    /**
     * Test whether an object key exists.
     * @param index Key to test.
     * @return `true` if the key exists.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    [[nodiscard]] JSONC_RESULT(bool) contains(std::string_view index) const;
    /**
     * Test whether an object key exists with a given value type.
     * @param index Key to test.
     * @param type Required discriminator.
     * @return `true` if the key exists and its value has @p type.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    [[nodiscard]] JSONC_RESULT(bool) contains(std::string_view index, value_type type) const;

    /**
     * Remove every member or element from a structured value.
     * @return Success when this value is an object or array.
     * @throws type_error when exceptions are enabled for other JSON types.
     */
    JSONC_RESULT(void) clear();

    /**
     * Test whether a structured value is empty.
     * @return Whether this object or array has no entries.
     * @throws type_error when exceptions are enabled for other JSON types.
     */
    [[nodiscard]] JSONC_RESULT(bool) empty() const;

    /**
     * Erase an object member by key.
     * @param index Key to erase.
     * @return `true` if a member was erased; otherwise `false`.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(bool) erase(std::string_view index);
    /**
     * Erase an array element by position.
     * @param where Zero-based position to erase.
     * @return `true` if an element was erased; otherwise `false` for an invalid position.
     * @throws type_error when exceptions are enabled if this value is not an array.
     */
    JSONC_RESULT(bool) erase(std::size_t where);
    /**
     * Erase a half-open range of array elements.
     * @param first Inclusive first position.
     * @param last Exclusive end position.
     * @return `true` if `first < last < size()` and the range was erased; otherwise `false`.
     * @throws type_error when exceptions are enabled if this value is not an array.
     * @note The implementation rejects empty ranges and requires @p last to be strictly less than size().
     */
    JSONC_RESULT(bool) erase(std::size_t first, std::size_t last);

    /**
     * Append a copy of a value to an array.
     * @param val Value to append.
     * @return Success after appending the value.
     * @throws type_error when exceptions are enabled unless this value is null or an array.
     * @note A null value is converted to an empty array before insertion.
     */
    JSONC_RESULT(void) push_back(const basic_jsonc& val);
    /**
     * Append a value to an array by move.
     * @param val Value to move into the array.
     * @return Success after appending the value.
     * @throws type_error when exceptions are enabled unless this value is null or an array.
     * @note A null value is converted to an empty array before insertion.
     */
    JSONC_RESULT(void) push_back(basic_jsonc&& val);

    /**
     * Access the first array element.
     * @return A const borrowed reference to the first element.
     * @throws type_error when exceptions are enabled if this value is not an array.
     * @pre This value is a nonempty array.
     */
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) front() const;
    /**
     * Access the first array element.
     * @return A mutable borrowed reference to the first element.
     * @throws type_error when exceptions are enabled if this value is not an array.
     * @pre This value is a nonempty array.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) front();

    /**
     * Access the last array element.
     * @return A const borrowed reference to the last element.
     * @throws type_error when exceptions are enabled if this value is not an array.
     * @pre This value is a nonempty array.
     */
    [[nodiscard]] JSONC_RESULT(const basic_jsonc&) back() const;
    /**
     * Access the last array element.
     * @return A mutable borrowed reference to the last element.
     * @throws type_error when exceptions are enabled if this value is not an array.
     * @pre This value is a nonempty array.
     */
    [[nodiscard]] JSONC_RESULT(basic_jsonc&) back();

    /**
     * Get a borrowed range exposing this object's underlying map iterators.
     * @return A proxy whose begin()/end() are basic_object::iterator values.
     * @throws type_error when exceptions are enabled if this value is not an object.
     * @note The proxy and its iterators borrow this value. Mutations may invalidate iterators.
     * Entry keys are const; entry values are mutable references in either backend.
     */
    [[nodiscard]] JSONC_RESULT(iterator_proxy) items() {
        if (auto* storage = std::get_if<basic_object>(&storage_)) { return iterator_proxy(*storage); }
        JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
    }

    /**
     * Get a borrowed const range exposing this object's underlying map iterators.
     * @return A proxy whose begin()/end() are basic_object::const_iterator values.
     * @throws type_error when exceptions are enabled if this value is not an object.
     * @note The proxy and its iterators borrow this value; entry keys and values are const in either backend.
     */
    [[nodiscard]] JSONC_RESULT(const_iterator_proxy) items() const {
        if (auto* storage = std::get_if<basic_object>(&storage_)) { return const_iterator_proxy(*storage); }
        JSONC_DETAIL_TYPE_ERROR(diagnostic_format(get_allocator(), "Type must be an object, but is {}", type_name()));
    }

    /**
     * Get the mutable beginning of this value's range.
     * @return An iterator to the first value, or end() for null or an empty container.
     * @note A non-null scalar is represented as a one-element range. The iterator borrows this value and can be
     * invalidated by storage mutation.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] iterator begin();
    /**
     * Get the mutable end sentinel of this value's range.
     * @return An iterator one past the last value (or the sole scalar position).
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] iterator end();

    /**
     * Get the const beginning of this value's range.
     * @return A const iterator to the first value, or end() for null or an empty container.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_iterator begin() const;
    /**
     * Get the const end sentinel of this value's range.
     * @return A const iterator one past the last value.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_iterator end() const;

    /**
     * Get the const beginning of this value's range.
     * @return A const iterator to the first value, or cend() for null or an empty container.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_iterator cbegin() const;
    /**
     * Get the const end sentinel of this value's range.
     * @return A const iterator one past the last value.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_iterator cend() const;

    /**
     * Get the mutable beginning of the reverse value range.
     * @return A reverse iterator to the last value, or rend() for null or an empty container.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] reverse_iterator rbegin();
    /**
     * Get the mutable reverse end sentinel.
     * @return A reverse iterator one past the first value in reverse traversal.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] reverse_iterator rend();

    /**
     * Get the const beginning of the reverse value range.
     * @return A const reverse iterator to the last value, or rend() for null or an empty container.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_reverse_iterator rbegin() const;
    /**
     * Get the const reverse end sentinel.
     * @return A const reverse iterator one past the first value in reverse traversal.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_reverse_iterator rend() const;

    /**
     * Get the const beginning of the reverse value range.
     * @return A const reverse iterator to the last value, or crend() for null or an empty container.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_reverse_iterator crbegin() const;
    /**
     * Get the const reverse end sentinel.
     * @return A const reverse iterator one past the first value in reverse traversal.
     * @throws invalid_state in exception mode if the value is valueless; other error modes abort.
     */
    [[nodiscard]] const_reverse_iterator crend() const;

    /**
     * Recursively merge values, retaining null members as values.
     * @param other Value to merge.
     * @param merge_list If true and both values are arrays, append unique elements; otherwise arrays are replaced.
     * @return No value; if object/array merge conditions do not apply, this value is replaced by @p other.
     * @note Object and key comments on recursively merged targets are retained; replacement copies source comments.
     * Source object/key comments are not merged into existing objects. Source is copied before mutation.
     */
    void deep_merge(const basic_jsonc& other, bool merge_list = false);
    /**
     * Apply an RFC 7396 JSON Merge Patch.
     * @param patch Object members are applied recursively; null members delete keys.
     * Non-object patches replace the entire value, including arrays and null.
     * @note Object patches preserve existing object and key comments; patch key and
     * object comments are not merged. Replaced values carry the patch's comments.
     * The patch is copied before mutation, including when it aliases this value.
     */
    void merge_patch(const basic_jsonc& patch);
    /**
     * Copy comments from another value and merge nested comments.
     * @param other Source value. Matching object/array contents have their comments merged recursively.
     * @return No value. If both values are not matching structured types, only the top-level comments are copied.
     */
    void merge_comments(const basic_jsonc& other)
        requires(JsoncAllowComments);
    /**
     * Move this value's after-comments before it and normalize nested comments.
     * @return No value.
     */
    void move_comments_to_before()
        requires(JsoncAllowComments);

    /**
     * Compare JSON values.
     * @param other Value to compare with.
     * @return `true` when the stored variant values are equal; comments are not part of equality.
     */
    [[nodiscard]] constexpr bool operator==(const basic_jsonc& other) const;

#ifndef JSONC_USE_EXPECTED
    /**
     * Convert a compatible stored value to an arithmetic type.
     * @tparam T Arithmetic destination type.
     * @return The converted value, using the same range-before-conversion rules as get<T>().
     * @throws type_error when exceptions are enabled and the stored value cannot be converted to T.
     * @throws out_of_range for a numeric conversion rejected by get<T>().
     * @note Unavailable in JSONC_USE_EXPECTED mode; JSONC_NO_EXCEPTION alone aborts on failure.
     */
    template <typename T>
        requires std::is_arithmetic_v<T>
    [[nodiscard]] constexpr operator T() const;

    /**
     * Copy a stored string using this value's allocator.
     * @return An owned string using this value's allocator.
     * @throws type_error when exceptions are enabled and the stored value is not a string.
     * @note Unavailable in JSONC_USE_EXPECTED mode; JSONC_NO_EXCEPTION alone aborts on failure.
     */
    [[nodiscard]] constexpr operator string_type() const;

    /**
     * Construct an array-like destination from this array's elements.
     * @tparam T Array-like destination type.
     * @return A T initialized from this value's array range.
     * @throws type_error when exceptions are enabled and this value is not an array.
     * @note Unavailable in JSONC_USE_EXPECTED mode; JSONC_NO_EXCEPTION alone aborts on failure.
     */
    template <is_array_like T>
        requires(!is_basic_jsonc_specialization<T>)
    [[nodiscard]] constexpr operator T() const;

    /**
     * Construct an object-like destination from this object's members.
     * @tparam T Object-like destination type.
     * @return A T initialized from this value's object range.
     * @throws type_error when exceptions are enabled and this value is not an object.
     * @note Unavailable in JSONC_USE_EXPECTED mode; JSONC_NO_EXCEPTION alone aborts on failure.
     */
    template <is_object_like T>
        requires(!is_basic_jsonc_specialization<T>)
    [[nodiscard]] constexpr operator T() const;
#endif // JSONC_USE_EXPECTED

    /**
     * Convert to another JSON configuration. Implicit conversions use the
     * converting constructors; explicit operator calls remain available.
     * @return A copy converted to the destination configuration.
     */
    template <bool IsOrdered, bool AllowComments>
    [[nodiscard]] explicit constexpr operator basic_jsonc<IsOrdered, AllowComments>() const;
    // NOLINTEND(google-explicit-constructor)

    /**
     * @name Value comments
     * These functions are available only when comments are enabled. References
     * borrow this value; adding comments splits text on newlines. Interior empty
     * lines are retained. Trailing empty lines added incrementally remain in
     * the list so a later addition can make them interior; serialization omits them.
     * @{
     */
    /**
     * Test whether this value has before-comments.
     * @return `true` when the before-comment list is nonempty.
     */
    [[nodiscard]] constexpr bool has_before_comments() const noexcept
        requires(JsoncAllowComments);
    /**
     * Test whether this value has after-comments.
     * @return `true` when the after-comment list is nonempty.
     */
    [[nodiscard]] constexpr bool has_after_comments() const noexcept
        requires(JsoncAllowComments);

    /**
     * Access the before-comment list.
     * @return A mutable reference to the stored comments.
     * @note The reference is borrowed and valid only while this value remains alive; vector mutations may invalidate its
     * element references and iterators.
     */
    [[nodiscard]] comment_list_type& before_comments() noexcept
        requires(JsoncAllowComments);
    /**
     * Access the before-comment list.
     * @return A const reference to the stored comments.
     * @note The reference is borrowed and valid only while this value remains alive.
     */
    [[nodiscard]] const comment_list_type& before_comments() const noexcept
        requires(JsoncAllowComments);

    /**
     * Access the after-comment list.
     * @return A mutable reference to the stored comments.
     * @note The reference is borrowed and valid only while this value remains alive; vector mutations may invalidate its
     * element references and iterators.
     */
    [[nodiscard]] comment_list_type& after_comments() noexcept
        requires(JsoncAllowComments);
    /**
     * Access the after-comment list.
     * @return A const reference to the stored comments.
     * @note The reference is borrowed and valid only while this value remains alive.
     */
    [[nodiscard]] const comment_list_type& after_comments() const noexcept
        requires(JsoncAllowComments);

    /**
     * Copy the before-comment list.
     * @return An owned vector containing the stored before-comments.
     */
    [[nodiscard]] comment_list_type get_before_comments() const
        requires(JsoncAllowComments);
    /**
     * Copy the after-comment list.
     * @return An owned vector containing the stored after-comments.
     */
    [[nodiscard]] comment_list_type get_after_comments() const
        requires(JsoncAllowComments);

    /**
     * Replace the before-comment list.
     * @param comments Comment strings; empty entries at either end are discarded.
     * @return No value.
     */
    void set_before_comments(const json_comment_list_t<allocator_type>& comments)
        requires(JsoncAllowComments);
    /**
     * Replace the after-comment list.
     * @param comments Comment strings; empty entries at either end are discarded.
     * @return No value.
     */
    void set_after_comments(const json_comment_list_t<allocator_type>& comments)
        requires(JsoncAllowComments);

    /**
     * Append lines from a text block to the before-comments.
     * @param comment Text split on newlines; leading empty lines are ignored, trailing ones remain pending.
     * @return No value.
     */
    void add_before_comment(std::string_view comment)
        requires(JsoncAllowComments);
    /**
     * Append lines from a text block to the after-comments.
     * @param comment Text split on newlines; leading empty lines are ignored, trailing ones remain pending.
     * @return No value.
     */
    void add_after_comment(std::string_view comment)
        requires(JsoncAllowComments);

    /**
     * Remove all before-comments.
     * @return No value.
     */
    void clear_before_comments()
        requires(JsoncAllowComments);
    /**
     * Remove all after-comments.
     * @return No value.
     */
    void clear_after_comments()
        requires(JsoncAllowComments);

    /**
     * Remove one before-comment by position.
     * @param comment_index Zero-based comment position.
     * @return `true` if a comment was removed; otherwise `false` when out of range.
     */
    bool remove_before_comment(std::size_t comment_index)
        requires(JsoncAllowComments);
    /**
     * Remove one after-comment by position.
     * @param comment_index Zero-based comment position.
     * @return `true` if a comment was removed; otherwise `false` when out of range.
     */
    bool remove_after_comment(std::size_t comment_index)
        requires(JsoncAllowComments);

    /**
     * Get the before-comment count.
     * @return The number of stored before-comments.
     */
    [[nodiscard]] constexpr std::size_t before_comments_size() const noexcept
        requires(JsoncAllowComments);
    /**
     * Get the after-comment count.
     * @return The number of stored after-comments.
     */
    [[nodiscard]] constexpr std::size_t after_comments_size() const noexcept
        requires(JsoncAllowComments);
    /// @}

    /**
     * @name Object key comments
     * Forward to basic_object's key-comment operations. The value must be an
     * object; otherwise a type error is reported. References borrow its storage.
     * @{
     */
    /**
     * Test whether an object's key has before-key comments.
     * @param index Key whose comments are queried.
     * @return `true` if the key-comment record exists and has before-comments.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    [[nodiscard]] JSONC_RESULT(bool) has_key_before_comments(std::string_view index) const
        requires(JsoncAllowComments);
    /**
     * Test whether an object's key has after-key comments.
     * @param index Key whose comments are queried.
     * @return `true` if the key-comment record exists and has after-comments.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    [[nodiscard]] JSONC_RESULT(bool) has_key_after_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /**
     * Access or create an object's before-key comment list.
     * @param index Key whose comment list is accessed.
     * @return A mutable borrowed reference to the list; a record is created if absent, even if the key is not a member.
     * @throws type_error when exceptions are enabled if this value is not an object.
     * @note The reference is invalidated if its comment record is erased or this object is destroyed.
     */
    [[nodiscard]] JSONC_RESULT(comment_list_type&) key_before_comments(std::string_view index)
        requires(JsoncAllowComments);
    /**
     * Access an existing object's before-key comment list.
     * @param index Key whose comment list is accessed.
     * @return A borrowed const reference to the list.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if no comment record exists and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(const comment_list_type&) key_before_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /**
     * Access or create an object's after-key comment list.
     * @param index Key whose comment list is accessed.
     * @return A mutable borrowed reference to the list; a record is created if absent, even if the key is not a member.
     * @throws type_error when exceptions are enabled if this value is not an object.
     * @note The reference is invalidated if its comment record is erased or this object is destroyed.
     */
    [[nodiscard]] JSONC_RESULT(comment_list_type&) key_after_comments(std::string_view index)
        requires(JsoncAllowComments);
    /**
     * Access an existing object's after-key comment list.
     * @param index Key whose comment list is accessed.
     * @return A borrowed const reference to the list.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if no comment record exists and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(const comment_list_type&) key_after_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /**
     * Copy an object's before-key comments.
     * @param index Key whose comments are copied.
     * @return An owned vector containing the stored comments.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if no comment record exists and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(comment_list_type) get_key_before_comments(std::string_view index) const
        requires(JsoncAllowComments);
    /**
     * Copy an object's after-key comments.
     * @param index Key whose comments are copied.
     * @return An owned vector containing the stored comments.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if no comment record exists and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(comment_list_type) get_key_after_comments(std::string_view index) const
        requires(JsoncAllowComments);

    /**
     * Copy one before-key comment.
     * @param index Key whose comment is copied.
     * @param comment_index Zero-based comment position.
     * @return An owned copy of the selected comment.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if the comment record is absent and exceptions are enabled.
     * @throws out_of_range if @p comment_index is invalid and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(string_type) get_key_before_comment(std::string_view index, std::size_t comment_index) const
        requires(JsoncAllowComments);
    /**
     * Copy one after-key comment.
     * @param index Key whose comment is copied.
     * @param comment_index Zero-based comment position.
     * @return An owned copy of the selected comment.
     * @throws type_error if this value is not an object and exceptions are enabled.
     * @throws key_error if the comment record is absent and exceptions are enabled.
     * @throws out_of_range if @p comment_index is invalid and exceptions are enabled.
     */
    [[nodiscard]] JSONC_RESULT(string_type) get_key_after_comment(std::string_view index, std::size_t comment_index) const
        requires(JsoncAllowComments);

    /**
     * Replace an object's before-key comments for a member.
     * @param index Member key.
     * @param comments Comment strings copied unchanged.
     * @return `true` if the member exists and the list was replaced; otherwise `false`.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(bool) set_key_before_comments(std::string_view index, const json_comment_list_t<allocator_type>& comments)
        requires(JsoncAllowComments);
    /**
     * Replace an object's after-key comments for a member.
     * @param index Member key.
     * @param comments Comment strings copied unchanged.
     * @return `true` if the member exists and the list was replaced; otherwise `false`.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(bool) set_key_after_comments(std::string_view index, const json_comment_list_t<allocator_type>& comments)
        requires(JsoncAllowComments);

    /**
     * Append before-key comments to an object member.
     * @param index Member key.
     * @param comment Text split on newlines; empty lines are skipped.
     * @return `true` if the member exists and the lines were appended; otherwise `false`.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(bool) add_key_before_comment(std::string_view index, std::string_view comment)  requires(JsoncAllowComments);
    /**
     * Append after-key comments to an object member.
     * @param index Member key.
     * @param comment Text split on newlines; empty lines are skipped.
     * @return `true` if the member exists and the lines were appended; otherwise `false`.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(bool) add_key_after_comment(std::string_view index, std::string_view comment)  requires(JsoncAllowComments);
    /**
     * Clear an object's before-key comments.
     * @param index Key whose comment list is cleared.
     * @return Success; a missing comment record is ignored.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(void) clear_key_before_comments(std::string_view index)  requires(JsoncAllowComments);
    /**
     * Clear an object's after-key comments.
     * @param index Key whose comment list is cleared.
     * @return Success; a missing comment record is ignored.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(void) clear_key_after_comments(std::string_view index)  requires(JsoncAllowComments);

    /**
     * Remove one before-key comment.
     * @param index Key whose comment is removed.
     * @param comment_index Zero-based comment position.
     * @return Whether the requested comment could be removed.
     * @throws type_error when exceptions are enabled if this value is not an object.
     * @warning See basic_object::remove_key_before_comment() for the current implementation caveat.
     */
    JSONC_RESULT(bool) remove_key_before_comment(std::string_view index, std::size_t comment_index)  requires(JsoncAllowComments);
    /**
     * Remove one after-key comment.
     * @param index Key whose comment is removed.
     * @param comment_index Zero-based comment position.
     * @return `true` if removed; otherwise `false` when the record or comment is unavailable.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    JSONC_RESULT(bool) remove_key_after_comment(std::string_view index, std::size_t comment_index)  requires(JsoncAllowComments);

    /**
     * Get an object's before-key comment count.
     * @param index Key whose comments are counted.
     * @return Number of comments, or zero when no record exists.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    [[nodiscard]] JSONC_RESULT(std::size_t) key_before_comments_size(std::string_view index) const
        requires(JsoncAllowComments);
    /**
     * Get an object's after-key comment count.
     * @param index Key whose comments are counted.
     * @return Number of comments, or zero when no record exists.
     * @throws type_error when exceptions are enabled if this value is not an object.
     */
    [[nodiscard]] JSONC_RESULT(std::size_t) key_after_comments_size(std::string_view index) const
        requires(JsoncAllowComments);
    /// @}

public:
    /**
     * Parse a JSON value from @p content.
     * @param content Input text from which to parse one value.
     * @param allow_trailing_comma Permit trailing commas in objects and arrays.
     * @param ignore_comments Discard comments rather than preserving them.
     * @param float_keep_precision Preserve float text when conversion and formatting change its decimal value.
     * @return The parsed value, an expected result, or an optional according to the error mode.
     * @throws parse_error when exceptions are enabled and parsing fails.
     * @note Parses one value without requiring the entire input to be consumed.
     * @note Detailed parse errors include a zero-based byte offset and one-based line and byte column in the original input.
     * @note The runtime maximum nesting depth is snapshotted at the start of each parse; it is initially JSONC_MAX_PARSE_DEPTH (default 128).
     * @note With JSONC_USE_EXPECTED, parse failures return unexpected with parse_error_info, whose category()
     * is error_type::parse_error and whose error_code() identifies the parse_error_code.
     * With JSONC_NO_EXCEPTION alone, parse failures return std::nullopt.
     */
    static JSONC_PARSE_RESULT(basic_jsonc) parse(
        std::string_view      content,
        bool                  allow_trailing_comma = false,
        bool                  ignore_comments      = false,
        bool                  float_keep_precision = true,
        const allocator_type& alloc                = allocator_type{}
    );

    /**
     * Parse a JSON value and require the complete input to be consumed.
     * @param content Complete input text.
     * @param allow_trailing_comma Permit trailing commas in objects and arrays.
     * @param ignore_comments Discard comments rather than preserving them.
     * @param float_keep_precision Preserve float text when conversion and formatting change its decimal value.
     * @return The parsed value, an expected result, or an optional according to the error mode.
     * @throws parse_error when exceptions are enabled and parsing fails or input remains.
     * @note With JSONC_USE_EXPECTED, failures return unexpected with parse_error_info, whose category()
     * is error_type::parse_error and whose error_code() identifies the parse_error_code.
     * With JSONC_NO_EXCEPTION alone, failures return std::nullopt.
     * @note The runtime maximum nesting depth is snapshotted at the start of each parse.
     * @note Detailed errors use the same original-input byte, line, and column conventions as parse.
     */
    static JSONC_PARSE_RESULT(basic_jsonc) parse_full(
        std::string_view      content,
        bool                  allow_trailing_comma = false,
        bool                  ignore_comments      = false,
        bool                  float_keep_precision = true,
        const allocator_type& alloc                = allocator_type{}
    );

    /**
     * Check a complete input using the parser and the same options as parse.
     * @return True if parsing succeeds and no input remains.
     * @note This constructs and discards a value; it is not a strict JSON standards validator.
     * @note Parse failures return false in every error mode; unrelated exceptions still propagate when exceptions are enabled.
     * @note Allocation failures are not guaranteed to be recoverable in no-exception modes.
     * @note Uses the same runtime depth limit as parse_full.
     */
    [[nodiscard]] static bool validate(
        std::string_view      content,
        bool                  allow_trailing_comma = false,
        bool                  ignore_comments      = false,
        bool                  float_keep_precision = true,
        const allocator_type& alloc                = allocator_type{}
    );

    /**
     * Create an empty object value.
     * @return A JSON value containing an empty object using this specialization's ordering/comment configuration.
     */
    static basic_jsonc object(const allocator_type& alloc = allocator_type{}) { return basic_jsonc(value_type::object, alloc); }
    /**
     * Create an object value from key/value pairs.
     * @param val Pairs copied into the object.
     * @return A JSON object containing the first occurrence of each key; later duplicates are ignored.
     */
    static basic_jsonc object(std::initializer_list<std::pair<std::string, basic_jsonc>> val, const allocator_type& alloc = allocator_type{}) {
        basic_jsonc result(value_type::object, alloc);
        auto&       object = std::get<basic_object>(result.storage_);
        for (const auto& [key, value] : val) { object.storage_.try_emplace(key, value); }
        return result;
    }
    /**
     * Create an empty array value.
     * @return A JSON value containing an empty array.
     */
    static basic_jsonc array(const allocator_type& alloc = allocator_type{}) { return basic_jsonc(value_type::array, alloc); }
    /**
     * Create an array value from an initializer list.
     * @param val Elements copied into the array in order.
     * @return A JSON array containing copies of @p val.
     */
    static basic_jsonc array(std::initializer_list<basic_jsonc> val, const allocator_type& alloc = allocator_type{}) {
        basic_jsonc result(value_type::array, alloc);
        auto&       array = std::get<basic_array>(result.storage_);
        for (const auto& value : val) { array.push_back(value); }
        return result;
    }

    /**
     * Parse integer text into a built-in or textual integer representation.
     * @param view Numeric text to parse; input must be fully consumed as an integer.
     * @return A signed/unsigned built-in integer when representable, or a textual big integer otherwise; `nullopt` for
     * empty input, non-integers, or unconsumed input.
     */
    static std::optional<basic_jsonc> from_any_int(std::string_view view, const allocator_type& alloc = allocator_type{});
    /**
     * Parse floating-point text into a normal or textual high-precision representation.
     * @param view Numeric text to parse; input must be fully consumed as a non-integer number.
     * @param float_keep_precision Preserve float text when conversion and formatting change its decimal value.
     * @return A long double or textual high-precision float, or `nullopt` for integer input, non-float input, or
     * unconsumed text.
     */
    static std::optional<basic_jsonc>
    from_any_float(std::string_view view, bool float_keep_precision = false, const allocator_type& alloc = allocator_type{});
    /**
     * Parse integer or floating-point text into the corresponding numeric representation.
     * @param view Numeric text to parse; the entire input must be consumed.
     * @param float_keep_precision Preserve float text when conversion and formatting change its decimal value.
     * @return A built-in integer/float when representable or textual high-precision representation otherwise; `nullopt`
     * for empty input, when text remains unconsumed, or when it cannot be parsed as a number.
     */
    static std::optional<basic_jsonc>
    from_any_number(std::string_view view, bool float_keep_precision = false, const allocator_type& alloc = allocator_type{});

private:
    void deep_merge_impl(const basic_jsonc& other, bool merge_list);
    void merge_patch_impl(const basic_jsonc& patch);
    friend class basic_object;
    friend class basic_array;
    template <typename>
    friend class serialization_writer;
    template <bool O, bool A, typename OtherAllocator>
    friend class basic_jsonc;
    template <typename SourceObject>
    static void transfer_key_comments(basic_object& destination, SourceObject&& source) {
        for (auto& [key, comments] : source.key_comments_) {
            auto& target = destination.key_comments_for(key);
            if constexpr (std::is_lvalue_reference_v<SourceObject>) {
                target.before_comments_ = comments.before_comments_;
                target.after_comments_  = comments.after_comments_;
            } else {
                target.before_comments_ = std::move(comments.before_comments_);
                target.after_comments_  = std::move(comments.after_comments_);
            }
        }
    }
    using comments_type = std::conditional_t<JsoncAllowComments, comment_list_type, std::monostate>;
    static comments_type make_comments(const allocator_type& alloc) {
        if constexpr (JsoncAllowComments) {
            return comments_type(nested_allocator_t<allocator_type, string_type>(alloc));
        } else {
            return {};
        }
    }
    static comments_type copy_comments(const comments_type& comments, const allocator_type& alloc) {
        if constexpr (JsoncAllowComments) {
            return comments_type(comments, nested_allocator_t<allocator_type, string_type>(alloc));
        } else {
            return {};
        }
    }
    static comments_type move_comments(comments_type&& comments, const allocator_type& alloc) {
        if constexpr (JsoncAllowComments) {
            return comments_type(std::move(comments), nested_allocator_t<allocator_type, string_type>(alloc));
        } else {
            return {};
        }
    }
    template <bool O, bool C, typename OtherAllocator>
    void copy_converted(const basic_jsonc<O, C, OtherAllocator>& other) {
        using source_type = basic_jsonc<O, C, OtherAllocator>;
        visit_valid_storage(
            [this](const auto& value) {
                using T = std::remove_cvref_t<decltype(value)>;
                if constexpr (std::same_as<T, typename source_type::object_type>) {
                    emplace(value_type::object);
                    auto& object = std::get<basic_object>(storage_);
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): map subscript inserts or finds a key.
                    for (const auto& [key, child] : value.storage_) { object[key] = basic_jsonc(child, allocator_); }
                    if constexpr (JsoncAllowComments && C) {
                        for (const auto& [key, comments] : value.key_comments_) {
                            auto& target = object.key_comments_for(key);
                            for (const auto& line : comments.before_comments_) { target.before_comments_.emplace_back(line.data(), line.size()); }
                            for (const auto& line : comments.after_comments_) { target.after_comments_.emplace_back(line.data(), line.size()); }
                        }
                    }
                } else if constexpr (std::same_as<T, typename source_type::array_type>) {
                    emplace(value_type::array);
                    auto& array = std::get<basic_array>(storage_);
                    array.storage_.reserve(value.size());
                    for (const auto& child : value.storage_) { array.push_back(basic_jsonc(child, allocator_)); }
                } else if constexpr (std::same_as<T, typename source_type::string_type>) {
                    storage_.template emplace<string_type>(std::string_view(value), rebind_allocator_t<allocator_type, char>(allocator_));
                } else if constexpr (std::same_as<T, typename source_type::big_integer_type>) {
                    auto number = big_integer_type::from_text(value.text(), allocator_);
                    if (!number) { std::abort(); }
                    storage_.template emplace<big_integer_type>(std::move(*number), allocator_);
                } else if constexpr (std::same_as<T, typename source_type::high_precision_float_type>) {
                    auto number = high_precision_float_type::from_text(value.text(), allocator_);
                    if (!number) { std::abort(); }
                    storage_.template emplace<high_precision_float_type>(std::move(*number), allocator_);
                } else {
                    storage_.template emplace<T>(value);
                }
            },
            other.storage_
        );
        if constexpr (JsoncAllowComments && C) {
            for (const auto& line : other.before_comments_) { before_comments_.emplace_back(line.data(), line.size()); }
            for (const auto& line : other.after_comments_) { after_comments_.emplace_back(line.data(), line.size()); }
        }
    }
    void copy_storage(const type_variant& source, const allocator_type& alloc) {
        visit_valid_storage(
            [this, &alloc](const auto& value) {
                using T = std::remove_cvref_t<decltype(value)>;
                if constexpr (
                    std::same_as<T, basic_object> || std::same_as<T, basic_array> || std::same_as<T, big_integer_type>
                    || std::same_as<T, high_precision_float_type>
                ) {
                    storage_.template emplace<T>(value, alloc);
                } else if constexpr (std::same_as<T, string_type>) {
                    storage_.template emplace<T>(value, rebind_allocator_t<allocator_type, char>(alloc));
                } else {
                    storage_.template emplace<T>(value);
                }
            },
            source
        );
    }
    void move_storage(type_variant&& source, const allocator_type& alloc) {
        visit_valid_storage(
            [this, &alloc](auto&& value) {
                using T = std::remove_cvref_t<decltype(value)>;
                if constexpr (
                    std::same_as<T, basic_object> || std::same_as<T, basic_array> || std::same_as<T, big_integer_type>
                    || std::same_as<T, high_precision_float_type>
                ) {
                    storage_.template emplace<T>(std::forward<decltype(value)>(value), alloc);
                } else if constexpr (std::same_as<T, string_type>) {
                    storage_.template emplace<T>(std::forward<decltype(value)>(value), rebind_allocator_t<allocator_type, char>(alloc));
                } else {
                    storage_.template emplace<T>(std::forward<decltype(value)>(value));
                }
            },
            std::move(source)
        );
    }

    type_variant                                  storage_{};
    JSONC_DETAIL_NO_UNIQUE_ADDRESS allocator_type allocator_{};
    JSONC_DETAIL_NO_UNIQUE_ADDRESS comments_type  before_comments_{};
    JSONC_DETAIL_NO_UNIQUE_ADDRESS comments_type  after_comments_{};
};

} // namespace detail

} // namespace sculk::jsonc::inline JSONC_DETAIL_ABI_NAMESPACE

#undef JSONC_DETAIL_NO_UNIQUE_ADDRESS