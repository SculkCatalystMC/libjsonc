// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#ifndef JSONC_USE_EXPECTED
#define JSONC_USE_EXPECTED
#endif
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
#undef JSONC_EXPECTED_NO_DETAIL_INFO
#endif
#include "sculk/cjsonc/libjsonc.h"
#include "sculk/jsonc/libjsonc.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <new>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#define JSONC_VERSION_MAJOR 2
#define JSONC_VERSION_MINOR 0
#define JSONC_VERSION_PATCH 1

#define JSONC_STRINGIZE_INNER(S) #S
#define JSONC_STRINGIZE(S)       JSONC_STRINGIZE_INNER(S)

// These tag types are never instantiated; handles round-trip the original object pointers.
struct jsonc_variant_handle {};
struct jsonc_object_handle {};
struct jsonc_array_handle {};

namespace {
using json_type   = sculk::jsonc::ordered_jsonc;
using object_type = json_type::object_type;
using array_type  = json_type::array_type;

json_type*   as_variant(jsonc_variant_t handle) noexcept { return reinterpret_cast<json_type*>(handle); }
object_type* as_object(jsonc_object_t handle) noexcept { return reinterpret_cast<object_type*>(handle); }
array_type*  as_array(jsonc_array_t handle) noexcept { return reinterpret_cast<array_type*>(handle); }

jsonc_variant_t as_handle(json_type* value) noexcept { return reinterpret_cast<jsonc_variant_t>(value); }
jsonc_object_t  as_handle(object_type* value) noexcept { return reinterpret_cast<jsonc_object_t>(value); }
jsonc_array_t   as_handle(array_type* value) noexcept { return reinterpret_cast<jsonc_array_t>(value); }
} // namespace

inline size_t copy_string(char* data, size_t length, std::string_view str) {
    if (data != nullptr && length != 0) {
        const size_t copied = (length - 1 < str.size()) ? length - 1 : str.size();
        if (copied != 0) { std::memcpy(data, str.data(), copied); }
        data[copied] = '\0';
    }
    return str.size();
}

struct ErrorManager {
    std::array<char, 256> mLastError{};

    [[nodiscard]] const char* getLastError() const noexcept { return mLastError.data(); }

    void setLastError(std::string_view error) noexcept {
        if (error.size() >= mLastError.size()) { error = "error message exceeds buffer capacity"; }
        if (!error.empty()) { std::memcpy(mLastError.data(), error.data(), error.size()); }
        mLastError[error.size()] = '\0';
    }

    void setDetailedError(std::string_view error) noexcept {
        if (error.size() < mLastError.size()) {
            setLastError(error);
            return;
        }
        constexpr auto prefix_size = std::tuple_size_v<decltype(mLastError)> - 4;
        std::memcpy(mLastError.data(), error.data(), prefix_size);
        std::memcpy(mLastError.data() + prefix_size, "...", 4);
    }

    [[nodiscard]] static ErrorManager& instance() noexcept {
        constinit thread_local ErrorManager manager;
        return manager;
    }
};

namespace {
size_t copy_comments(char* data, size_t length, const std::vector<std::string>& comments) noexcept {
    constexpr size_t max_size = (std::numeric_limits<size_t>::max)();
    size_t           required = 0;
    for (size_t i = 0; i < comments.size(); ++i) {
        const size_t comment_size = comments[i].size();
        if (comment_size > max_size - required) {
            ErrorManager::instance().setLastError("comment text exceeds maximum size");
            return SIZE_MAX;
        }
        required += comment_size;
        if (i + 1 < comments.size()) {
            if (required == max_size) {
                ErrorManager::instance().setLastError("comment text exceeds maximum size");
                return SIZE_MAX;
            }
            ++required;
        }
    }

    if (data != nullptr && length != 0) {
        const size_t capacity = length - 1;
        size_t       copied   = 0;
        for (size_t i = 0; i < comments.size() && copied < capacity; ++i) {
            const auto&  comment      = comments[i];
            const size_t comment_copy = (std::min)(comment.size(), capacity - copied);
            if (comment_copy != 0) {
                std::memcpy(data + copied, comment.data(), comment_copy);
                copied += comment_copy;
            }
            if (i + 1 < comments.size() && copied < capacity) { data[copied++] = '\n'; }
        }
        data[copied] = '\0';
    }
    return required;
}

template <typename T>
T result_or(std::expected<T, sculk::jsonc::ErrorInfo> result, T fallback) {
    if (!result) {
        ErrorManager::instance().setLastError(result.error().message());
        return fallback;
    }
    return std::move(*result);
}

double c_float_value(const json_type& value) {
    long double converted = 0.0L;
    if (value.type() == sculk::jsonc::value_type::number_high_precision_float || value.type() == sculk::jsonc::value_type::number_big_integer) {
        const auto text =
            value.type() == sculk::jsonc::value_type::number_high_precision_float ? value.get_high_precision_float_view() : value.get_big_int_view();
        if (!text) {
            ErrorManager::instance().setLastError(text.error().message());
            return 0.0;
        }
        if (!sculk::jsonc::detail::parse_float_compat(*text, converted)) {
            ErrorManager::instance().setLastError("floating-point value is out of range for double");
            return 0.0;
        }
    } else {
        auto result = value.get<long double>();
        if (!result) {
            ErrorManager::instance().setLastError(result.error().message());
            return 0.0;
        }
        converted = *result;
    }
    constexpr auto max = static_cast<long double>((std::numeric_limits<double>::max)());
    if (std::isfinite(converted) && (converted > max || converted < -max)) {
        ErrorManager::instance().setLastError("floating-point value is out of range for double");
        return 0.0;
    }
    return static_cast<double>(converted);
}

bool reject_non_finite_float(double value) {
    if (std::isfinite(value)) { return false; }
    ErrorManager::instance().setLastError("floating-point value must be finite");
    return true;
}

template <typename T>
T* result_pointer(std::expected<std::reference_wrapper<T>, sculk::jsonc::ErrorInfo> result) {
    if (!result) {
        ErrorManager::instance().setLastError(result.error().message());
        return nullptr;
    }
    return &result->get();
}

size_t copy_result(char* data, size_t length, sculk::jsonc::detail::Result<std::string> result) {
    if (!result) {
        ErrorManager::instance().setLastError(result.error().message());
        return SIZE_MAX;
    }
    return copy_string(data, length, *result);
}

size_t copy_result(char* data, size_t length, sculk::jsonc::detail::Result<std::string_view> result) {
    if (!result) {
        ErrorManager::instance().setLastError(result.error().message());
        return SIZE_MAX;
    }
    return copy_string(data, length, *result);
}

template <typename Integer>
size_t copy_integer(char* data, size_t length, Integer value) {
    std::array<char, 32> buffer{};
    const auto           result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    if (result.ec != std::errc{}) {
        ErrorManager::instance().setLastError("numeric text formatting failed");
        return SIZE_MAX;
    }
    return copy_string(data, length, std::string_view(buffer.data(), static_cast<size_t>(result.ptr - buffer.data())));
}

size_t copy_formatted_float(char* data, size_t length, long double value) {
    std::array<char, 128> scratch{};
    const auto            result   = std::format_to_n(scratch.data(), static_cast<std::ptrdiff_t>(scratch.size()), "{}", value);
    const auto            required = static_cast<size_t>(result.size);
    if (required <= scratch.size()) { return copy_string(data, length, std::string_view(scratch.data(), required)); }
    return copy_string(data, length, std::format("{}", value));
}

size_t copy_any_integer(char* data, size_t length, const json_type& value) {
    using sculk::jsonc::value_type;
    switch (value.type()) {
    case value_type::number_big_integer: {
        return copy_result(data, length, value.get_big_int_view());
    }
    case value_type::number_integer_signed: {
        const auto* stored = result_pointer(value.as<int64_t>());
        return stored == nullptr ? SIZE_MAX : copy_integer(data, length, *stored);
    }
    case value_type::number_integer_unsigned: {
        const auto* stored = result_pointer(value.as<uint64_t>());
        return stored == nullptr ? SIZE_MAX : copy_integer(data, length, *stored);
    }
    default:
        return copy_result(data, length, value.get_any_int_string());
    }
}

size_t copy_any_float(char* data, size_t length, const json_type& value) {
    using sculk::jsonc::value_type;
    switch (value.type()) {
    case value_type::number_high_precision_float: {
        return copy_result(data, length, value.get_high_precision_float_view());
    }
    case value_type::number_floating_point: {
        const auto* stored = result_pointer(value.as<long double>());
        return stored == nullptr ? SIZE_MAX : copy_formatted_float(data, length, *stored);
    }
    default:
        return copy_result(data, length, value.get_any_float_string());
    }
}

size_t copy_any_number(char* data, size_t length, const json_type& value) {
    using sculk::jsonc::value_type;
    switch (value.type()) {
    case value_type::number_big_integer:
    case value_type::number_integer_signed:
    case value_type::number_integer_unsigned:
        return copy_any_integer(data, length, value);
    case value_type::number_high_precision_float:
    case value_type::number_floating_point:
        return copy_any_float(data, length, value);
    default:
        return copy_result(data, length, value.get_any_number_string());
    }
}

enum class dump_kind { variant, object, array };

struct dump_key {
    const void*   handle;
    dump_kind     kind;
    std::uint64_t generation;
    int           indent;
    bool          ensure_ascii;
    bool          ignore_comments;
    bool          multi_line_comments_format;
    bool          sanitize_block_comments;

    bool operator==(const dump_key&) const = default;
};

struct dump_entry {
    dump_key    key;
    std::string text;
};

constinit std::atomic<std::uint64_t>             dump_generation{0};
constinit thread_local std::optional<dump_entry> dump_cache;

void invalidate_dump_cache() noexcept {
    auto generation = dump_generation.load(std::memory_order_relaxed);
    // Saturation disables caching rather than allowing the generation to wrap.
    while (generation != UINT64_MAX
           && !dump_generation.compare_exchange_weak(generation, generation + 1, std::memory_order_relaxed, std::memory_order_relaxed)) {}
}

template <typename T>
size_t dump_to_buffer(
    const T*  value,
    dump_kind kind,
    char*     data,
    size_t    length,
    int       indent,
    bool      ensure_ascii,
    bool      ignore_comments,
    bool      multi_line_comments_format,
    bool      sanitize_block_comments
) {
    const dump_key key{
        value,
        kind,
        dump_generation.load(std::memory_order_relaxed),
        indent,
        ensure_ascii,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    };
    if (key.generation != UINT64_MAX && dump_cache && dump_cache->key == key) {
        const auto size = copy_string(data, length, dump_cache->text);
        if (data != nullptr && length > size) { dump_cache.reset(); }
        return size;
    }

    dump_cache.reset();
    auto text = [&] {
        if constexpr (std::same_as<T, json_type>) {
            return value->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, true, sanitize_block_comments);
        } else {
            return value->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, sanitize_block_comments);
        }
    }();
    if (!text) {
        ErrorManager::instance().setDetailedError(text.error().message());
        return SIZE_MAX;
    }
    if (key.generation != UINT64_MAX && (data == nullptr || length <= text->size())) {
        dump_cache.emplace(key, std::move(*text));
        return copy_string(data, length, dump_cache->text);
    }
    return copy_string(data, length, *text);
}
} // namespace

#define JSONC_TRY try
#define JSONC_CATCH(...)                                                                                                                             \
    catch (const std::bad_alloc&) {                                                                                                                  \
        ErrorManager::instance().setLastError("out of memory");                                                                                      \
        return __VA_ARGS__;                                                                                                                          \
    }                                                                                                                                                \
    catch (...) {                                                                                                                                    \
        ErrorManager::instance().setLastError("unexpected C++ exception");                                                                           \
        return __VA_ARGS__;                                                                                                                          \
    }

inline bool reject_null_text(const char* text, const char* error) {
    if (text != nullptr) { return false; }
    ErrorManager::instance().setLastError(error);
    return true;
}

inline bool reject_null_range(const char* data, size_t length, const char* error) {
    if (data != nullptr || length == 0) { return false; }
    ErrorManager::instance().setLastError(error);
    return true;
}

inline std::string_view as_byte_range(const char* data, size_t length) noexcept {
    return data == nullptr ? std::string_view{} : std::string_view(data, length);
}

namespace {
jsonc_variant_t parse_content_impl(std::string_view content, bool allow_trailing_comma) JSONC_TRY {
    auto result = json_type::parse(content, allow_trailing_comma, false, true);
    if (result) {
        auto* parsed = new (std::nothrow) json_type(std::move(*result));
        if (parsed == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
        return as_handle(parsed);
    }
    ErrorManager::instance().setDetailedError(result.error().message());
    return nullptr;
}
JSONC_CATCH(nullptr)

jsonc_variant_t parse_content_strict_impl(std::string_view content, bool allow_trailing_comma) JSONC_TRY {
    auto remaining = content;
    auto result    = sculk::jsonc::detail::parse_basic_jsonc<true, true, false>(
        remaining,
        allow_trailing_comma,
        false,
        true,
        0,
        {remaining, sculk::jsonc::get_max_parse_depth()}
    );
    if (!result) {
        ErrorManager::instance().setDetailedError(result.error().message());
        return nullptr;
    }
    if (!remaining.empty()) {
        ErrorManager::instance().setLastError("trailing input after JSONC value");
        return nullptr;
    }
    auto* parsed = new (std::nothrow) json_type(std::move(*result));
    if (parsed == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return as_handle(parsed);
}
JSONC_CATCH(nullptr)
} // namespace

struct jsonc_object_iterator_state {
    sculk::jsonc::ordered_jsonc::object_type* object;
    size_t                                    index;
};

struct jsonc_array_iterator_state {
    sculk::jsonc::ordered_jsonc::array_type* array;
    size_t                                   index;
};

extern "C" {

const char* JSONC_CALL jsonc_get_library_version_string(void) {
    return "v" JSONC_STRINGIZE(JSONC_VERSION_MAJOR) "." JSONC_STRINGIZE(JSONC_VERSION_MINOR) "." JSONC_STRINGIZE(JSONC_VERSION_PATCH);
}

uint8_t JSONC_CALL jsonc_get_library_version_major(void) { return JSONC_VERSION_MAJOR; }
uint8_t JSONC_CALL jsonc_get_library_version_minor(void) { return JSONC_VERSION_MINOR; }
uint8_t JSONC_CALL jsonc_get_library_version_patch(void) { return JSONC_VERSION_PATCH; }

const char* JSONC_CALL jsonc_get_last_error(void) { return ErrorManager::instance().getLastError(); }

void JSONC_CALL jsonc_clear_last_error(void) { ErrorManager::instance().setLastError(""); }

size_t JSONC_CALL jsonc_get_max_parse_depth(void) { return sculk::jsonc::get_max_parse_depth(); }

bool JSONC_CALL jsonc_set_max_parse_depth(size_t depth) {
    if (!sculk::jsonc::set_max_parse_depth(depth)) {
        ErrorManager::instance().setLastError("maximum parse depth must be positive");
        return false;
    }
    return true;
}

void JSONC_CALL jsonc_clear_dump_cache(void) { dump_cache.reset(); }

jsonc_variant_t JSONC_CALL jsonc_parse_content(const char* content, bool allow_trailing_comma) JSONC_TRY {
    if (content == nullptr) {
        ErrorManager::instance().setLastError("content must not be NULL");
        return nullptr;
    }
    return parse_content_impl(std::string_view(content), allow_trailing_comma);
}
JSONC_CATCH(nullptr)

jsonc_variant_t JSONC_CALL jsonc_parse_content_n(const char* content, size_t length, bool allow_trailing_comma) {
    if (content == nullptr) {
        ErrorManager::instance().setLastError("content must not be NULL");
        return nullptr;
    }
    return parse_content_impl(std::string_view(content, length), allow_trailing_comma);
}

jsonc_variant_t JSONC_CALL jsonc_parse_content_strict(const char* content, bool allow_trailing_comma) JSONC_TRY {
    if (content == nullptr) {
        ErrorManager::instance().setLastError("content must not be NULL");
        return nullptr;
    }
    return parse_content_strict_impl(std::string_view(content), allow_trailing_comma);
}
JSONC_CATCH(nullptr)

jsonc_variant_t JSONC_CALL jsonc_parse_content_n_strict(const char* content, size_t length, bool allow_trailing_comma) JSONC_TRY {
    if (content == nullptr) {
        ErrorManager::instance().setLastError("content must not be NULL");
        return nullptr;
    }
    return parse_content_strict_impl(std::string_view(content, length), allow_trailing_comma);
}
JSONC_CATCH(nullptr)

size_t JSONC_CALL jsonc_variant_get_string_copy(jsonc_variant_t handle, char* data, size_t length) JSONC_TRY {
    auto* value = result_pointer(as_variant(handle)->as<std::string>());
    return value == nullptr ? SIZE_MAX : copy_string(data, length, *value);
}
JSONC_CATCH(SIZE_MAX)

int JSONC_CALL jsonc_get_variant_type(jsonc_variant_t handle) { return static_cast<int>(as_variant(handle)->type()); }

bool JSONC_CALL jsonc_variant_to_bool(jsonc_variant_t handle) JSONC_TRY { return result_or(as_variant(handle)->get<bool>(), false); }
JSONC_CATCH(false)

int64_t JSONC_CALL jsonc_variant_to_signed(jsonc_variant_t handle) JSONC_TRY { return result_or(as_variant(handle)->get<int64_t>(), int64_t{}); }
JSONC_CATCH(0)

uint64_t JSONC_CALL jsonc_variant_to_unsigned(jsonc_variant_t handle) JSONC_TRY { return result_or(as_variant(handle)->get<uint64_t>(), uint64_t{}); }
JSONC_CATCH(0)

double JSONC_CALL jsonc_variant_to_float(jsonc_variant_t handle) JSONC_TRY { return c_float_value(*as_variant(handle)); }
JSONC_CATCH(0)

const char* JSONC_CALL jsonc_variant_as_string(jsonc_variant_t handle) JSONC_TRY {
    auto* value = result_pointer(as_variant(handle)->as<std::string>());
    return value ? value->c_str() : nullptr;
}
JSONC_CATCH(nullptr)

const char* JSONC_CALL jsonc_variant_as_big_int(jsonc_variant_t handle) JSONC_TRY {
    auto* value = result_pointer(as_variant(handle)->as<sculk::jsonc::detail::basic_big_integer>());
    return value ? value->text().data() : nullptr;
}
JSONC_CATCH(nullptr)

const char* JSONC_CALL jsonc_variant_as_high_precision_float(jsonc_variant_t handle) JSONC_TRY {
    auto* value = result_pointer(as_variant(handle)->as<sculk::jsonc::detail::basic_high_precision_float>());
    return value ? value->text().data() : nullptr;
}
JSONC_CATCH(nullptr)

jsonc_object_t JSONC_CALL jsonc_variant_as_object(jsonc_variant_t handle) JSONC_TRY {
    return as_handle(result_pointer(as_variant(handle)->as<object_type>()));
}
JSONC_CATCH(nullptr)

jsonc_array_t JSONC_CALL jsonc_variant_as_array(jsonc_variant_t handle) JSONC_TRY {
    return as_handle(result_pointer(as_variant(handle)->as<array_type>()));
}
JSONC_CATCH(nullptr)

size_t JSONC_CALL jsonc_variant_get_comments_before(jsonc_variant_t handle, char* data, size_t length) JSONC_TRY {
    return copy_comments(data, length, as_variant(handle)->before_comments());
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_variant_get_comments_after(jsonc_variant_t handle, char* data, size_t length) JSONC_TRY {
    return copy_comments(data, length, as_variant(handle)->after_comments());
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_variant_merge_patch(jsonc_variant_t lhs, jsonc_variant_t rhs) JSONC_TRY {
    invalidate_dump_cache();
    as_variant(lhs)->merge_patch(*as_variant(rhs));
    return true;
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_variant_deep_merge(jsonc_variant_t lhs, jsonc_variant_t rhs, bool merge_list) JSONC_TRY {
    invalidate_dump_cache();
    as_variant(lhs)->deep_merge(*as_variant(rhs), merge_list);
    return true;
}
JSONC_CATCH(false)

void JSONC_CALL jsonc_variant_merge_comments(jsonc_variant_t lhs, jsonc_variant_t rhs) JSONC_TRY {
    invalidate_dump_cache();
    as_variant(lhs)->merge_comments(*as_variant(rhs));
}
JSONC_CATCH()

void JSONC_CALL jsonc_variant_set_comments_before(jsonc_variant_t handle, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto* value = as_variant(handle);
    if (comments == nullptr) {
        value->clear_before_comments();
    } else {
        value->before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_variant_set_comments_after(jsonc_variant_t handle, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto* value = as_variant(handle);
    if (comments == nullptr) {
        value->clear_after_comments();
    } else {
        value->after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_variant_dump(
    jsonc_variant_t handle,
    char*           data,
    size_t          length,
    int             indent,
    bool            ensure_ascii,
    bool            ignore_comments,
    bool            multi_line_comments_format,
    bool            sanitize_block_comments
) JSONC_TRY {
    return dump_to_buffer(
        as_variant(handle),
        dump_kind::variant,
        data,
        length,
        indent,
        ensure_ascii,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_object_contains(jsonc_object_t handle, const char* key) { return as_object(handle)->contains(key); }

bool JSONC_CALL jsonc_object_contains_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    if (reject_null_range(key, key_length, "key must not be NULL")) { return false; }
    return as_object(handle)->contains(as_byte_range(key, key_length));
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_value_is_any_int_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return as_object(handle)->operator[](key).is_number_integer();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_value_is_any_float_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return as_object(handle)->operator[](key).is_number_float();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_value_is_any_number_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return as_object(handle)->operator[](key).is_number();
}
JSONC_CATCH(false)

int JSONC_CALL jsonc_object_get_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return static_cast<int>(as_object(handle)->operator[](key).type());
}
JSONC_CATCH(JSONC_VALUE_TYPE_INVALID)

jsonc_variant_t JSONC_CALL jsonc_object_get_variant_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return nullptr; }
    return as_handle(&as_object(handle)->operator[](as_byte_range(key, key_length)));
}
JSONC_CATCH(nullptr)

void JSONC_CALL jsonc_object_set_variant_n(jsonc_object_t handle, const char* key, size_t key_length, jsonc_variant_t value) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return; }
    as_object(handle)->operator[](as_byte_range(key, key_length)) = *as_variant(value);
}
JSONC_CATCH()

bool JSONC_CALL jsonc_object_get_bool(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return result_or(as_object(handle)->operator[](key).get<bool>(), false);
}
JSONC_CATCH(false)

void JSONC_CALL jsonc_object_set_bool(jsonc_object_t handle, const char* key, bool value) JSONC_TRY {
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = value;
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_null(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = json_type{};
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_null_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return; }
    as_object(handle)->operator[](as_byte_range(key, key_length)) = json_type{};
}
JSONC_CATCH()

int64_t JSONC_CALL jsonc_object_get_signed(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return result_or(as_object(handle)->operator[](key).get<int64_t>(), int64_t{});
}
JSONC_CATCH(0)

void JSONC_CALL jsonc_object_set_signed(jsonc_object_t handle, const char* key, int64_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = value;
}
JSONC_CATCH()

uint64_t JSONC_CALL jsonc_object_get_unsigned(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return result_or(as_object(handle)->operator[](key).get<uint64_t>(), uint64_t{});
}
JSONC_CATCH(0)

void JSONC_CALL jsonc_object_set_unsigned(jsonc_object_t handle, const char* key, uint64_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = value;
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_object_get_any_int(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return copy_any_integer(data, length, as_object(handle)->operator[](key));
}
JSONC_CATCH(SIZE_MAX)
bool JSONC_CALL jsonc_object_set_any_int(jsonc_object_t handle, const char* key, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_int(value);
    if (val) {
        as_object(handle)->operator[](key) = *val;
    } else {
        ErrorManager::instance().setLastError("value is not a valid integer");
    }
    return val.has_value();
}
JSONC_CATCH(false)

double JSONC_CALL jsonc_object_get_float(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return c_float_value(as_object(handle)->operator[](key));
}
JSONC_CATCH(0)

void JSONC_CALL jsonc_object_set_float(jsonc_object_t handle, const char* key, double value) JSONC_TRY {
    if (reject_non_finite_float(value)) { return; }
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = value;
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_object_get_any_float(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return copy_any_float(data, length, as_object(handle)->operator[](key));
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_object_set_any_float(jsonc_object_t handle, const char* key, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_float(value);
    if (val) {
        as_object(handle)->operator[](key) = *val;
    } else {
        ErrorManager::instance().setLastError("value is not a valid floating-point number");
    }
    return val.has_value();
}
JSONC_CATCH(false)

size_t JSONC_CALL jsonc_object_get_any_number(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return copy_any_number(data, length, as_object(handle)->operator[](key));
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_object_set_any_number(jsonc_object_t handle, const char* key, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_number(value);
    if (val) {
        as_object(handle)->operator[](key) = *val;
    } else {
        ErrorManager::instance().setLastError("value is not a valid number");
    }
    return val.has_value();
}
JSONC_CATCH(false)

const char* JSONC_CALL jsonc_object_get_string(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    auto* value = result_pointer(as_object(handle)->operator[](key).as<std::string>());
    return value ? value->c_str() : nullptr;
}
JSONC_CATCH(nullptr)

size_t JSONC_CALL jsonc_object_get_string_copy_n(jsonc_object_t handle, const char* key, size_t key_length, char* data, size_t length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return SIZE_MAX; }
    auto* value = result_pointer(as_object(handle)->operator[](as_byte_range(key, key_length)).as<std::string>());
    return value == nullptr ? SIZE_MAX : copy_string(data, length, *value);
}
JSONC_CATCH(SIZE_MAX)

void JSONC_CALL jsonc_object_set_string(jsonc_object_t handle, const char* key, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_text(value, "value must not be NULL")) { return; }
    as_object(handle)->operator[](key) = std::string_view(value);
}
JSONC_CATCH()

void JSONC_CALL
jsonc_object_set_string_n(jsonc_object_t handle, const char* key, size_t key_length, const char* value, size_t value_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL") || reject_null_range(value, value_length, "value must not be NULL")) { return; }
    as_object(handle)->operator[](as_byte_range(key, key_length)) = as_byte_range(value, value_length);
}
JSONC_CATCH()

jsonc_object_t JSONC_CALL jsonc_object_get_object(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return as_handle(result_pointer(as_object(handle)->operator[](key).as<object_type>()));
}
JSONC_CATCH(nullptr)

jsonc_object_t JSONC_CALL jsonc_object_add_new_object(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    auto& res = as_object(handle)->operator[](key) = sculk::jsonc::ordered_jsonc::object_type();
    return as_handle(result_pointer(res.as<object_type>()));
}
JSONC_CATCH(nullptr)

void JSONC_CALL jsonc_object_set_object(jsonc_object_t handle, const char* key, jsonc_object_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = *as_object(value);
}
JSONC_CATCH()

jsonc_array_t JSONC_CALL jsonc_object_get_array(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return as_handle(result_pointer(as_object(handle)->operator[](key).as<array_type>()));
}
JSONC_CATCH(nullptr)

jsonc_array_t JSONC_CALL jsonc_object_add_new_array(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    auto& res = as_object(handle)->operator[](key) = sculk::jsonc::ordered_jsonc::array_type();
    return as_handle(result_pointer(res.as<array_type>()));
}
JSONC_CATCH(nullptr)

void JSONC_CALL jsonc_object_set_array(jsonc_object_t handle, const char* key, jsonc_array_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_object(handle)->operator[](key) = *as_array(value);
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_object_get_size(jsonc_object_t handle) { return as_object(handle)->size(); }

const char* JSONC_CALL jsonc_object_get_key_at_index(jsonc_object_t handle, size_t index) { return as_object(handle)->key_index(index).c_str(); }

size_t JSONC_CALL jsonc_object_get_key_at_index_copy(jsonc_object_t handle, size_t index, char* data, size_t length) JSONC_TRY {
    return copy_string(data, length, as_object(handle)->key_index(index));
}
JSONC_CATCH(SIZE_MAX)

jsonc_object_iterator_t JSONC_CALL jsonc_object_iterator_begin(jsonc_object_t handle) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("object handle must not be NULL");
        return nullptr;
    }
    auto* iterator = new (std::nothrow) jsonc_object_iterator_state{as_object(handle), 0};
    if (iterator == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return iterator;
}
JSONC_CATCH(nullptr)

jsonc_object_iterator_t JSONC_CALL jsonc_object_iterator_end(jsonc_object_t handle) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("object handle must not be NULL");
        return nullptr;
    }
    auto* object   = as_object(handle);
    auto* iterator = new (std::nothrow) jsonc_object_iterator_state{object, object->size()};
    if (iterator == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return iterator;
}
JSONC_CATCH(nullptr)

bool JSONC_CALL jsonc_object_iterator_valid(jsonc_object_iterator_t iterator) {
    if (iterator == nullptr) { return false; }
    auto* state = iterator;
    return state->object != nullptr && state->index < state->object->size();
}

void JSONC_CALL jsonc_object_iterator_next(jsonc_object_iterator_t iterator) {
    if (iterator == nullptr) { return; }
    auto* state = iterator;
    if (state->index < state->object->size()) { ++state->index; }
}

const char* JSONC_CALL jsonc_object_iterator_key(jsonc_object_iterator_t iterator) {
    if (!jsonc_object_iterator_valid(iterator)) { return nullptr; }
    auto* state = iterator;
    return state->object->key_index(state->index).c_str();
}

size_t JSONC_CALL jsonc_object_iterator_key_copy(jsonc_object_iterator_t iterator, char* data, size_t length) JSONC_TRY {
    if (!jsonc_object_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("object iterator is not valid");
        return SIZE_MAX;
    }
    auto* state = iterator;
    return copy_string(data, length, state->object->key_index(state->index));
}
JSONC_CATCH(SIZE_MAX)

jsonc_variant_t JSONC_CALL jsonc_object_iterator_value(jsonc_object_iterator_t iterator) {
    if (!jsonc_object_iterator_valid(iterator)) { return nullptr; }
    auto* state = iterator;
    return as_handle(&state->object->operator[](state->object->key_index(state->index)));
}

void JSONC_CALL jsonc_object_iterator_free(jsonc_object_iterator_t iterator) { delete iterator; }

void JSONC_CALL jsonc_object_clear(jsonc_object_t handle) {
    invalidate_dump_cache();
    as_object(handle)->clear();
}

bool JSONC_CALL jsonc_object_remove(jsonc_object_t handle, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    return as_object(handle)->erase(key);
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_remove_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return false; }
    return as_object(handle)->erase(as_byte_range(key, key_length));
}
JSONC_CATCH(false)

size_t JSONC_CALL jsonc_object_dump(
    jsonc_object_t handle,
    char*          data,
    size_t         length,
    int            indent,
    bool           ensure_ascii,
    bool           ignore_comments,
    bool           multi_line_comments_format,
    bool           sanitize_block_comments
) JSONC_TRY {
    return dump_to_buffer(
        as_object(handle),
        dump_kind::object,
        data,
        length,
        indent,
        ensure_ascii,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_object_get_key_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    if (as_object(handle)->has_key_before_comments(key)) { return copy_comments(data, length, as_object(handle)->key_before_comments(key)); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL
jsonc_object_get_key_comments_before_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length) JSONC_TRY {
    if (reject_null_range(key, key_length, "key must not be NULL")) { return SIZE_MAX; }
    const auto key_view = as_byte_range(key, key_length);
    if (as_object(handle)->has_key_before_comments(key_view)) {
        return copy_comments(data, length, as_object(handle)->key_before_comments(key_view));
    }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_object_get_key_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    if (as_object(handle)->has_key_after_comments(key)) { return copy_comments(data, length, as_object(handle)->key_after_comments(key)); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL
jsonc_object_get_key_comments_after_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length) JSONC_TRY {
    if (reject_null_range(key, key_length, "key must not be NULL")) { return SIZE_MAX; }
    const auto key_view = as_byte_range(key, key_length);
    if (as_object(handle)->has_key_after_comments(key_view)) { return copy_comments(data, length, as_object(handle)->key_after_comments(key_view)); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_object_get_value_comments_before(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    auto& value = as_object(handle)->operator[](key);
    if (value.has_before_comments()) { return copy_comments(data, length, value.before_comments()); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL
jsonc_object_get_value_comments_before_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return SIZE_MAX; }
    auto& value = as_object(handle)->operator[](as_byte_range(key, key_length));
    if (value.has_before_comments()) { return copy_comments(data, length, value.before_comments()); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_object_get_value_comments_after(jsonc_object_t handle, char* data, size_t length, const char* key) JSONC_TRY {
    invalidate_dump_cache();
    auto& value = as_object(handle)->operator[](key);
    if (value.has_after_comments()) { return copy_comments(data, length, value.after_comments()); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL
jsonc_object_get_value_comments_after_n(jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return SIZE_MAX; }
    auto& value = as_object(handle)->operator[](as_byte_range(key, key_length));
    if (value.has_after_comments()) { return copy_comments(data, length, value.after_comments()); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

void JSONC_CALL jsonc_object_set_key_comments_before(jsonc_object_t handle, const char* key, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto* object = as_object(handle);
    if (comments == nullptr) {
        object->clear_key_before_comments(key);
    } else {
        object->key_before_comments(key) = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_key_comments_before_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return; }
    auto*      object   = as_object(handle);
    const auto key_view = as_byte_range(key, key_length);
    if (comments == nullptr) {
        object->clear_key_before_comments(key_view);
    } else {
        object->key_before_comments(key_view) = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_key_comments_after(jsonc_object_t handle, const char* key, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto* object = as_object(handle);
    if (comments == nullptr) {
        object->clear_key_after_comments(key);
    } else {
        object->key_after_comments(key) = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_key_comments_after_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return; }
    auto*      object   = as_object(handle);
    const auto key_view = as_byte_range(key, key_length);
    if (comments == nullptr) {
        object->clear_key_after_comments(key_view);
    } else {
        object->key_after_comments(key_view) = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_value_comments_before(jsonc_object_t handle, const char* key, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto& value = as_object(handle)->operator[](key);
    if (comments == nullptr) {
        value.clear_before_comments();
    } else {
        value.before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_value_comments_before_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return; }
    auto& value = as_object(handle)->operator[](as_byte_range(key, key_length));
    if (comments == nullptr) {
        value.clear_before_comments();
    } else {
        value.before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_value_comments_after(jsonc_object_t handle, const char* key, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto& value = as_object(handle)->operator[](key);
    if (comments == nullptr) {
        value.clear_after_comments();
    } else {
        value.after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_object_set_value_comments_after_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(key, key_length, "key must not be NULL")) { return; }
    auto& value = as_object(handle)->operator[](as_byte_range(key, key_length));
    if (comments == nullptr) {
        value.clear_after_comments();
    } else {
        value.after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

bool JSONC_CALL jsonc_object_equals(jsonc_object_t lhs, jsonc_object_t rhs) JSONC_TRY { return (*as_object(lhs)) == (*as_object(rhs)); }
JSONC_CATCH(false)

int JSONC_CALL jsonc_array_get_type(jsonc_array_t handle, size_t index) { return static_cast<int>(as_array(handle)->operator[](index).type()); }

jsonc_variant_t JSONC_CALL jsonc_array_get_variant(jsonc_array_t handle, size_t index) JSONC_TRY {
    return as_handle(&as_array(handle)->operator[](index));
}
JSONC_CATCH(nullptr)

bool JSONC_CALL jsonc_array_value_is_any_int_type(jsonc_array_t handle, size_t index) {
    return as_array(handle)->operator[](index).is_number_integer();
}

bool JSONC_CALL jsonc_array_value_is_any_float_type(jsonc_array_t handle, size_t index) {
    return as_array(handle)->operator[](index).is_number_float();
}

bool JSONC_CALL jsonc_array_value_is_any_number_type(jsonc_array_t handle, size_t index) { return as_array(handle)->operator[](index).is_number(); }

bool JSONC_CALL jsonc_array_get_bool(jsonc_array_t handle, size_t index) JSONC_TRY {
    return result_or(as_array(handle)->operator[](index).get<bool>(), false);
}
JSONC_CATCH(false)

void JSONC_CALL jsonc_array_set_bool(jsonc_array_t handle, size_t index, bool value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = value;
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_set_null(jsonc_array_t handle, size_t index) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = json_type{};
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_bool(jsonc_array_t handle, bool value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->push_back(value);
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_null(jsonc_array_t handle) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->push_back(json_type{});
}
JSONC_CATCH()

int64_t JSONC_CALL jsonc_array_get_signed(jsonc_array_t handle, size_t index) JSONC_TRY {
    return result_or(as_array(handle)->operator[](index).get<int64_t>(), int64_t{});
}
JSONC_CATCH(0)

void JSONC_CALL jsonc_array_set_signed(jsonc_array_t handle, size_t index, int64_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = value;
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_signed(jsonc_array_t handle, int64_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->push_back(value);
}
JSONC_CATCH()

uint64_t JSONC_CALL jsonc_array_get_unsigned(jsonc_array_t handle, size_t index) JSONC_TRY {
    return result_or(as_array(handle)->operator[](index).get<uint64_t>(), uint64_t{});
}
JSONC_CATCH(0)

void JSONC_CALL jsonc_array_set_unsigned(jsonc_array_t handle, size_t index, uint64_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = value;
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_unsigned(jsonc_array_t handle, uint64_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->push_back(value);
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_array_get_any_int(jsonc_array_t handle, char* data, size_t length, size_t index) JSONC_TRY {
    return copy_any_integer(data, length, as_array(handle)->operator[](index));
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_array_set_any_int(jsonc_array_t handle, size_t index, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_int(value);
    if (val) {
        as_array(handle)->operator[](index) = *val;
    } else {
        ErrorManager::instance().setLastError("value is not a valid integer");
    }
    return val.has_value();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_array_add_any_int(jsonc_array_t handle, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_int(value);
    if (val) {
        as_array(handle)->push_back(*val);
    } else {
        ErrorManager::instance().setLastError("value is not a valid integer");
    }
    return val.has_value();
}
JSONC_CATCH(false)

double JSONC_CALL jsonc_array_get_float(jsonc_array_t handle, size_t index) JSONC_TRY { return c_float_value(as_array(handle)->operator[](index)); }
JSONC_CATCH(0)

void JSONC_CALL jsonc_array_set_float(jsonc_array_t handle, size_t index, double value) JSONC_TRY {
    if (reject_non_finite_float(value)) { return; }
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = value;
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_float(jsonc_array_t handle, double value) JSONC_TRY {
    if (reject_non_finite_float(value)) { return; }
    invalidate_dump_cache();
    as_array(handle)->push_back(value);
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_array_get_any_float(jsonc_array_t handle, char* data, size_t length, size_t index) JSONC_TRY {
    return copy_any_float(data, length, as_array(handle)->operator[](index));
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_array_set_any_float(jsonc_array_t handle, size_t index, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_float(value);
    if (val) {
        as_array(handle)->operator[](index) = *val;
    } else {
        ErrorManager::instance().setLastError("value is not a valid floating-point number");
    }
    return val.has_value();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_array_add_any_float(jsonc_array_t handle, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_float(value);
    if (val) {
        as_array(handle)->push_back(*val);
    } else {
        ErrorManager::instance().setLastError("value is not a valid floating-point number");
    }
    return val.has_value();
}
JSONC_CATCH(false)

size_t JSONC_CALL jsonc_array_get_any_number(jsonc_array_t handle, char* data, size_t length, size_t index) JSONC_TRY {
    return copy_any_number(data, length, as_array(handle)->operator[](index));
}
JSONC_CATCH(SIZE_MAX)

bool JSONC_CALL jsonc_array_set_any_number(jsonc_array_t handle, size_t index, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_number(value);
    if (val) {
        as_array(handle)->operator[](index) = *val;
    } else {
        ErrorManager::instance().setLastError("value is not a valid number");
    }
    return val.has_value();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_array_add_any_number(jsonc_array_t handle, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (value == nullptr) {
        ErrorManager::instance().setLastError("value must not be NULL");
        return false;
    }
    auto val = sculk::jsonc::ordered_jsonc::from_any_number(value);
    if (val) {
        as_array(handle)->push_back(*val);
    } else {
        ErrorManager::instance().setLastError("value is not a valid number");
    }
    return val.has_value();
}
JSONC_CATCH(false)

const char* JSONC_CALL jsonc_array_get_string(jsonc_array_t handle, size_t index) JSONC_TRY {
    auto* value = result_pointer(as_array(handle)->operator[](index).as<std::string>());
    return value ? value->c_str() : nullptr;
}
JSONC_CATCH(nullptr)

size_t JSONC_CALL jsonc_array_get_string_copy(jsonc_array_t handle, size_t index, char* data, size_t length) JSONC_TRY {
    auto* value = result_pointer(as_array(handle)->operator[](index).as<std::string>());
    return value == nullptr ? SIZE_MAX : copy_string(data, length, *value);
}
JSONC_CATCH(SIZE_MAX)

void JSONC_CALL jsonc_array_set_string(jsonc_array_t handle, size_t index, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_text(value, "value must not be NULL")) { return; }
    as_array(handle)->operator[](index) = std::string_view(value);
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_set_string_n(jsonc_array_t handle, size_t index, const char* value, size_t value_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(value, value_length, "value must not be NULL")) { return; }
    as_array(handle)->operator[](index) = as_byte_range(value, value_length);
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_string(jsonc_array_t handle, const char* value) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_text(value, "value must not be NULL")) { return; }
    as_array(handle)->push_back(std::string_view(value));
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_add_string_n(jsonc_array_t handle, const char* value, size_t value_length) JSONC_TRY {
    invalidate_dump_cache();
    if (reject_null_range(value, value_length, "value must not be NULL")) { return; }
    as_array(handle)->push_back(as_byte_range(value, value_length));
}
JSONC_CATCH()

jsonc_object_t JSONC_CALL jsonc_array_get_object(jsonc_array_t handle, size_t index) JSONC_TRY {
    return as_handle(result_pointer(as_array(handle)->operator[](index).as<object_type>()));
}
JSONC_CATCH(nullptr)
jsonc_object_t JSONC_CALL jsonc_array_add_new_object(jsonc_array_t handle) JSONC_TRY {
    invalidate_dump_cache();
    auto& arr = *as_array(handle);
    arr.push_back(sculk::jsonc::ordered_jsonc::object_type());
    return as_handle(result_pointer(arr.back().as<object_type>()));
}
JSONC_CATCH(nullptr)

void JSONC_CALL jsonc_array_set_object(jsonc_array_t handle, size_t index, jsonc_object_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = *as_object(value);
}
JSONC_CATCH()

jsonc_array_t JSONC_CALL jsonc_array_get_array(jsonc_array_t handle, size_t index) JSONC_TRY {
    return as_handle(result_pointer(as_array(handle)->operator[](index).as<array_type>()));
}
JSONC_CATCH(nullptr)

jsonc_array_t JSONC_CALL jsonc_array_add_new_array(jsonc_array_t handle) JSONC_TRY {
    invalidate_dump_cache();
    auto& arr = *as_array(handle);
    arr.push_back(sculk::jsonc::ordered_jsonc::array_type());
    return as_handle(result_pointer(arr.back().as<array_type>()));
}
JSONC_CATCH(nullptr)

void JSONC_CALL jsonc_array_set_array(jsonc_array_t handle, size_t index, jsonc_array_t value) JSONC_TRY {
    invalidate_dump_cache();
    as_array(handle)->operator[](index) = *as_array(value);
}
JSONC_CATCH()

size_t JSONC_CALL jsonc_array_get_size(jsonc_array_t handle) { return as_array(handle)->size(); }

jsonc_array_iterator_t JSONC_CALL jsonc_array_iterator_begin(jsonc_array_t handle) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("array handle must not be NULL");
        return nullptr;
    }
    auto* iterator = new (std::nothrow) jsonc_array_iterator_state{as_array(handle), 0};
    if (iterator == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return iterator;
}
JSONC_CATCH(nullptr)

jsonc_array_iterator_t JSONC_CALL jsonc_array_iterator_end(jsonc_array_t handle) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("array handle must not be NULL");
        return nullptr;
    }
    auto* array    = as_array(handle);
    auto* iterator = new (std::nothrow) jsonc_array_iterator_state{array, array->size()};
    if (iterator == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return iterator;
}
JSONC_CATCH(nullptr)

bool JSONC_CALL jsonc_array_iterator_valid(jsonc_array_iterator_t iterator) {
    if (iterator == nullptr) { return false; }
    auto* state = iterator;
    return state->array != nullptr && state->index < state->array->size();
}

void JSONC_CALL jsonc_array_iterator_next(jsonc_array_iterator_t iterator) {
    if (iterator == nullptr) { return; }
    auto* state = iterator;
    if (state->index < state->array->size()) { ++state->index; }
}

jsonc_variant_t JSONC_CALL jsonc_array_iterator_value(jsonc_array_iterator_t iterator) {
    if (!jsonc_array_iterator_valid(iterator)) { return nullptr; }
    auto* state = iterator;
    return as_handle(&state->array->operator[](state->index));
}

void JSONC_CALL jsonc_array_iterator_free(jsonc_array_iterator_t iterator) { delete iterator; }

void JSONC_CALL jsonc_array_clear(jsonc_array_t handle) {
    invalidate_dump_cache();
    return as_array(handle)->clear();
}

bool JSONC_CALL jsonc_array_remove(jsonc_array_t handle, size_t index) JSONC_TRY {
    invalidate_dump_cache();
    return as_array(handle)->erase(index);
}
JSONC_CATCH(false)

size_t JSONC_CALL jsonc_array_dump(
    jsonc_array_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format,
    bool          sanitize_block_comments
) JSONC_TRY {
    return dump_to_buffer(
        as_array(handle),
        dump_kind::array,
        data,
        length,
        indent,
        ensure_ascii,
        ignore_comments,
        multi_line_comments_format,
        sanitize_block_comments
    );
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_array_get_comments_before(jsonc_array_t handle, char* data, size_t length, size_t index) JSONC_TRY {
    auto& value = as_array(handle)->operator[](index);
    if (value.has_before_comments()) { return copy_comments(data, length, value.before_comments()); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

size_t JSONC_CALL jsonc_array_get_comments_after(jsonc_array_t handle, char* data, size_t length, size_t index) JSONC_TRY {
    auto& value = as_array(handle)->operator[](index);
    if (value.has_after_comments()) { return copy_comments(data, length, value.after_comments()); }
    return copy_string(data, length, "");
}
JSONC_CATCH(SIZE_MAX)

void JSONC_CALL jsonc_array_set_comments_before(jsonc_array_t handle, size_t index, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto& value = as_array(handle)->operator[](index);
    if (comments == nullptr) {
        value.clear_before_comments();
    } else {
        value.before_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

void JSONC_CALL jsonc_array_set_comments_after(jsonc_array_t handle, size_t index, const char* comments) JSONC_TRY {
    invalidate_dump_cache();
    auto& value = as_array(handle)->operator[](index);
    if (comments == nullptr) {
        value.clear_after_comments();
    } else {
        value.after_comments() = sculk::jsonc::detail::split_comments(comments);
    }
}
JSONC_CATCH()

bool JSONC_CALL jsonc_array_equals(jsonc_array_t lhs, jsonc_array_t rhs) JSONC_TRY { return (*as_array(lhs)) == (*as_array(rhs)); }
JSONC_CATCH(false)

jsonc_object_t JSONC_CALL jsonc_create_object(void) JSONC_TRY {
    auto* object = new (std::nothrow) sculk::jsonc::ordered_jsonc::object_type();
    if (object == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return as_handle(object);
}
JSONC_CATCH(nullptr)

jsonc_array_t JSONC_CALL jsonc_create_array(void) JSONC_TRY {
    auto* array = new (std::nothrow) sculk::jsonc::ordered_jsonc::array_type();
    if (array == nullptr) { ErrorManager::instance().setLastError("out of memory"); }
    return as_handle(array);
}
JSONC_CATCH(nullptr)

void JSONC_CALL jsonc_free_object(jsonc_object_t handle) {
    invalidate_dump_cache();
    delete as_object(handle);
}
void JSONC_CALL jsonc_free_array(jsonc_array_t handle) {
    invalidate_dump_cache();
    delete as_array(handle);
}
void JSONC_CALL jsonc_free_type_variant(jsonc_variant_t handle) {
    invalidate_dump_cache();
    delete as_variant(handle);
}
}
