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
#include "c_allocator.hpp"
#include "sculk/cjsonc/libjsonc.h"
#include "sculk/jsonc/libjsonc.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <format>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#define JSONC_STRINGIZE_INNER(S) #S
#define JSONC_STRINGIZE(S)       JSONC_STRINGIZE_INNER(S)

// These tag types are never instantiated; handles round-trip the original object pointers.
struct jsonc_value_handle {};
struct jsonc_object_handle {};
struct jsonc_array_handle {};

namespace {
struct allocator_config {
    jsonc_allocate_fn   allocate;
    jsonc_deallocate_fn deallocate;
};

void* JSONC_CALL default_allocate(size_t size) { return std::malloc(size); }
void JSONC_CALL  default_deallocate(void* pointer) { std::free(pointer); }

constinit allocator_config                     default_allocator{default_allocate, default_deallocate};
constinit allocator_config                     configured_allocator{};
constinit std::atomic<const allocator_config*> selected_allocator{nullptr};
constinit std::atomic_flag                     allocator_lock = ATOMIC_FLAG_INIT;

struct allocator_lock_guard {
    allocator_lock_guard() noexcept {
        while (allocator_lock.test_and_set(std::memory_order_acquire)) {}
    }
    ~allocator_lock_guard() { allocator_lock.clear(std::memory_order_release); }
};

const allocator_config& current_allocator() noexcept {
    auto* config = selected_allocator.load(std::memory_order_acquire);
    if (config == nullptr) {
        allocator_lock_guard guard;
        config = selected_allocator.load(std::memory_order_relaxed);
        if (config == nullptr) {
            config = &default_allocator;
            selected_allocator.store(config, std::memory_order_release);
        }
    }
    return *config;
}

template <typename T>
struct c_allocator {
    using value_type      = T;
    using is_always_equal = std::true_type;

    c_allocator() noexcept = default;
    template <typename U>
    // NOLINTNEXTLINE(google-explicit-constructor): allocator rebinding requires implicit converting constructors.
    c_allocator(const c_allocator<U>&) noexcept {}

    [[nodiscard]] T* allocate(std::size_t count) {
        constexpr auto max = (std::numeric_limits<std::size_t>::max)();
        if (count > max / sizeof(T)) { throw std::bad_alloc(); }
        const auto  bytes  = (std::max)(count * sizeof(T), std::size_t{1});
        const auto& config = current_allocator();
        return static_cast<T*>(jsonc_c_allocator_detail::allocate(bytes, alignof(T), config.allocate, config.deallocate));
    }

    void deallocate(T* pointer, std::size_t) noexcept {
        if (pointer == nullptr) { return; }
        jsonc_c_allocator_detail::deallocate(pointer, alignof(T), current_allocator().deallocate);
    }

    template <typename U>
    bool operator==(const c_allocator<U>&) const noexcept {
        return true;
    }
};

template <typename T, typename... Args>
T* allocate_object(Args&&... args) {
    c_allocator<T> allocator;
    T*             pointer = allocator.allocate(1);
    try {
        std::construct_at(pointer, std::forward<Args>(args)...);
    } catch (...) {
        allocator.deallocate(pointer, 1);
        throw;
    }
    return pointer;
}

template <typename T>
void destroy_object(T* pointer) noexcept {
    if (pointer == nullptr) { return; }
    std::destroy_at(pointer);
    c_allocator<T>{}.deallocate(pointer, 1);
}

using json_type   = sculk::jsonc::basic_ordered_jsonc<c_allocator<std::byte>>;
using object_type = json_type::object_type;
using array_type  = json_type::array_type;
using string_type = json_type::string_type;

json_type*   as_variant(jsonc_value_t handle) noexcept { return reinterpret_cast<json_type*>(handle); }
object_type* as_object(jsonc_object_t handle) noexcept { return reinterpret_cast<object_type*>(handle); }
array_type*  as_array(jsonc_array_t handle) noexcept { return reinterpret_cast<array_type*>(handle); }

jsonc_value_t  as_handle(json_type* value) noexcept { return reinterpret_cast<jsonc_value_t>(value); }
jsonc_object_t as_handle(object_type* value) noexcept { return reinterpret_cast<jsonc_object_t>(value); }
jsonc_array_t  as_handle(array_type* value) noexcept { return reinterpret_cast<jsonc_array_t>(value); }
} // namespace

inline size_t copy_string(char* data, size_t length, std::string_view str) {
    if (data != nullptr && length != 0) {
        const size_t copied = (length - 1 < str.size()) ? length - 1 : str.size();
        if (copied != 0) { std::memcpy(data, str.data(), copied); }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): copied < length.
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
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): oversized errors were replaced above.
        mLastError[error.size()] = '\0';
    }

    void setDetailedError(std::string_view error) noexcept {
        if (error.size() < mLastError.size()) {
            setLastError(error);
            return;
        }
        constexpr auto prefix_size = std::tuple_size_v<decltype(mLastError)> - 4;
        std::memcpy(mLastError.data(), error.data(), prefix_size);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): four bytes remain in mLastError.
        std::memcpy(mLastError.data() + prefix_size, "...", 4);
    }

    [[nodiscard]] static ErrorManager& instance() noexcept {
        constinit thread_local ErrorManager manager;
        return manager;
    }
};

namespace {
bool valid_object_query(jsonc_object_t handle, const char* key) noexcept {
    if (handle != nullptr && key != nullptr) { return true; }
    ErrorManager::instance().setLastError("invalid object or key");
    return false;
}

bool valid_array_query(jsonc_array_t handle) noexcept {
    if (handle != nullptr) { return true; }
    ErrorManager::instance().setLastError("invalid array");
    return false;
}

json_type::comment_list_type split_comments(std::string_view text) {
    json_type::comment_list_type result;
    for (;;) {
        const auto end = text.find('\n');
        result.emplace_back(text.substr(0, end));
        if (end == std::string_view::npos) { break; }
        text.remove_prefix(end + 1);
    }
    return result;
}

size_t copy_comments(char* data, size_t length, const json_type::comment_list_type& comments) noexcept {
    constexpr size_t max_size = (std::numeric_limits<size_t>::max)();
    size_t           required = 0;
    for (size_t i = 0; i < comments.size(); ++i) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop bounds i.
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
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the loop bounds i.
            const auto&  comment      = comments[i];
            const size_t comment_copy = (std::min)(comment.size(), capacity - copied);
            if (comment_copy != 0) {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): comment_copy fits the remaining output capacity.
                std::memcpy(data + copied, comment.data(), comment_copy);
                copied += comment_copy;
            }
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): copied < capacity.
            if (i + 1 < comments.size() && copied < capacity) { data[copied++] = '\n'; }
        }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): copied <= capacity < length.
        data[copied] = '\0';
    }
    return required;
}

bool reject_non_finite_float(double value) {
    if (std::isfinite(value)) { return false; }
    ErrorManager::instance().setLastError("floating-point value must be finite");
    return true;
}

template <typename Result>
auto result_pointer(Result result) -> decltype(&result->get()) {
    if (!result) {
        ErrorManager::instance().setLastError(result.error().message());
        return nullptr;
    }
    return &result->get();
}

template <typename Result>
size_t copy_result(char* data, size_t length, Result result) {
    if (!result) {
        ErrorManager::instance().setLastError(result.error().message());
        return SIZE_MAX;
    }
    return copy_string(data, length, *result);
}

template <typename Integer>
size_t copy_integer(char* data, size_t length, Integer value) {
    std::array<char, 32> buffer{};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): the endpoint is one past the buffer.
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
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
    string_type formatted;
    std::format_to(std::back_inserter(formatted), "{}", value);
    return copy_string(data, length, formatted);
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
    string_type text;
};

constinit std::atomic<std::uint64_t>             dump_generation{0};
constinit thread_local std::optional<dump_entry> dump_cache;

void invalidate_dump_cache() noexcept {
    auto generation = dump_generation.load(std::memory_order_relaxed);
    // Saturation disables caching rather than allowing the generation to wrap.
    while (generation != UINT64_MAX
           && !dump_generation.compare_exchange_weak(generation, generation + 1, std::memory_order_relaxed, std::memory_order_relaxed)) {}
}

} // namespace

#define JSONC_TRY try
#define JSONC_CATCH(...)                                                                                                                             \
    catch (const std::bad_alloc&) {                                                                                                                  \
        ErrorManager::instance().setLastError("out of memory");                                                                                      \
        return __VA_ARGS__;                                                                                                                          \
    }                                                                                                                                                \
    catch (...) {                                                                                                                                    \
        ErrorManager::instance().setLastError("unknown error");                                                                                      \
        return __VA_ARGS__;                                                                                                                          \
    }

#define JSONC_CATCH_STATUS                                                                                                                           \
    catch (const std::bad_alloc&) {                                                                                                                  \
        ErrorManager::instance().setLastError("out of memory");                                                                                      \
        return JSONC_ERROR_OUT_OF_MEMORY;                                                                                                            \
    }                                                                                                                                                \
    catch (...) {                                                                                                                                    \
        ErrorManager::instance().setLastError("unknown error");                                                                                      \
        return JSONC_ERROR_UNKNOWN_ERROR;                                                                                                            \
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
int parse_status(sculk::jsonc::parse_error_code code) noexcept {
    using sculk::jsonc::parse_error_code;
    switch (code) {
    case parse_error_code::expected_value:
        return JSONC_PARSE_ERROR_EXPECTED_VALUE;
    case parse_error_code::invalid_literal:
        return JSONC_PARSE_ERROR_INVALID_LITERAL;
    case parse_error_code::invalid_number:
        return JSONC_PARSE_ERROR_INVALID_NUMBER;
    case parse_error_code::trailing_input:
        return JSONC_PARSE_ERROR_TRAILING_INPUT;
    case parse_error_code::trailing_comma:
        return JSONC_PARSE_ERROR_TRAILING_COMMA;
    case parse_error_code::expected_object_key:
        return JSONC_PARSE_ERROR_EXPECTED_OBJECT_KEY;
    case parse_error_code::expected_colon:
        return JSONC_PARSE_ERROR_EXPECTED_COLON;
    case parse_error_code::expected_array_separator:
        return JSONC_PARSE_ERROR_EXPECTED_ARRAY_SEPARATOR;
    case parse_error_code::expected_object_separator:
        return JSONC_PARSE_ERROR_EXPECTED_OBJECT_SEPARATOR;
    case parse_error_code::unterminated_array:
        return JSONC_PARSE_ERROR_UNTERMINATED_ARRAY;
    case parse_error_code::unterminated_object:
        return JSONC_PARSE_ERROR_UNTERMINATED_OBJECT;
    case parse_error_code::unterminated_string:
        return JSONC_PARSE_ERROR_UNTERMINATED_STRING;
    case parse_error_code::invalid_escape:
        return JSONC_PARSE_ERROR_INVALID_ESCAPE;
    case parse_error_code::invalid_unicode_escape:
        return JSONC_PARSE_ERROR_INVALID_UNICODE_ESCAPE;
    case parse_error_code::invalid_surrogate:
        return JSONC_PARSE_ERROR_INVALID_SURROGATE;
    case parse_error_code::invalid_comment:
        return JSONC_PARSE_ERROR_INVALID_COMMENT;
    case parse_error_code::unterminated_comment:
        return JSONC_PARSE_ERROR_UNTERMINATED_COMMENT;
    case parse_error_code::comments_not_allowed:
        return JSONC_PARSE_ERROR_COMMENTS_NOT_ALLOWED;
    case parse_error_code::unexpected_end_marker:
        return JSONC_PARSE_ERROR_UNEXPECTED_END_MARKER;
    case parse_error_code::max_depth_exceeded:
        return JSONC_PARSE_ERROR_MAX_DEPTH_EXCEEDED;
    }
    return JSONC_ERROR_UNKNOWN_ERROR;
}

int parse_content_impl(std::string_view content, bool allow_trailing_comma, bool strict, jsonc_value_t* out) try {
    auto result =
        strict ? json_type::parse_full(content, allow_trailing_comma, false, true) : json_type::parse(content, allow_trailing_comma, false, true);
    if (!result) {
        ErrorManager::instance().setDetailedError(result.error().message());
        return parse_status(result.error().error_code());
    }
    auto* parsed = allocate_object<json_type>(std::move(*result));
    *out         = as_handle(parsed);
    return JSONC_STATUS_OK;
} catch (const std::bad_alloc&) {
    ErrorManager::instance().setLastError("out of memory");
    return JSONC_ERROR_OUT_OF_MEMORY;
} catch (...) {
    ErrorManager::instance().setLastError("unknown error");
    return JSONC_ERROR_UNKNOWN_ERROR;
}

int generic_status(const sculk::jsonc::basic_generic_error_info<c_allocator<std::byte>>& error) noexcept {
    ErrorManager::instance().setDetailedError(error.message());
    switch (error.category()) {
    case sculk::jsonc::error_type::type_error:
        return JSONC_TYPE_ERROR;
    case sculk::jsonc::error_type::key_error:
        return JSONC_KEY_ERROR;
    case sculk::jsonc::error_type::out_of_range:
        return JSONC_OUT_OF_RANGE;
    default:
        return JSONC_ERROR_UNKNOWN_ERROR;
    }
}

int serialization_status(const sculk::jsonc::basic_serialization_error_info<c_allocator<std::byte>>& error) noexcept {
    ErrorManager::instance().setDetailedError(error.message());
    switch (error.error_code()) {
    case sculk::jsonc::serialization_error_code::invalid_utf8:
        return JSONC_SERIALIZATION_ERROR_INVALID_UTF8;
    case sculk::jsonc::serialization_error_code::invalid_comment_marker:
        return JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_MARKER;
    case sculk::jsonc::serialization_error_code::invalid_comment_character:
        return JSONC_SERIALIZATION_ERROR_INVALID_COMMENT_CHARACTER;
    case sculk::jsonc::serialization_error_code::non_finite_number:
        return JSONC_SERIALIZATION_ERROR_NON_FINITE_NUMBER;
    }
    return JSONC_ERROR_UNKNOWN_ERROR;
}

int copy_text_status(size_t* out_length, char* data, size_t length, std::string_view text) noexcept {
    *out_length = text.size();
    if (data == nullptr || length == 0) { return JSONC_STATUS_OK; }
    if (length <= text.size()) {
        ErrorManager::instance().setLastError("buffer too small");
        return JSONC_ERROR_BUFFER_TOO_SMALL;
    }
    if (!text.empty()) { std::memcpy(data, text.data(), text.size()); }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): length exceeds text.size().
    data[text.size()] = '\0';
    return JSONC_STATUS_OK;
}

int copy_comments_status(size_t* out_length, char* data, size_t length, const json_type::comment_list_type& comments) noexcept {
    const size_t required = copy_comments(nullptr, 0, comments);
    if (required == SIZE_MAX) { return JSONC_ERROR_UNKNOWN_ERROR; }
    *out_length = required;
    if (data == nullptr || length == 0) { return JSONC_STATUS_OK; }
    if (length <= required) {
        ErrorManager::instance().setLastError("buffer too small");
        return JSONC_ERROR_BUFFER_TOO_SMALL;
    }
    (void)copy_comments(data, length, comments);
    return JSONC_STATUS_OK;
}

template <typename T>
int dump_status(
    size_t*   out_length,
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
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid output or handle");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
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
        const int status = copy_text_status(out_length, data, length, dump_cache->text);
        if (status == JSONC_STATUS_OK && data != nullptr && length != 0) { dump_cache.reset(); }
        return status;
    }
    dump_cache.reset();
    auto text = [&] {
        if constexpr (std::same_as<T, json_type>) {
            return value->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, true, sanitize_block_comments);
        } else {
            return value->dump(indent, ensure_ascii, ignore_comments, multi_line_comments_format, sanitize_block_comments);
        }
    }();
    if (!text) { return serialization_status(text.error()); }
    if (key.generation != UINT64_MAX && (data == nullptr || length == 0 || length <= text->size())) {
        dump_cache.emplace(key, std::move(*text));
        return copy_text_status(out_length, data, length, dump_cache->text);
    }
    return copy_text_status(out_length, data, length, *text);
}

template <typename T>
int get_scalar(T* out, jsonc_value_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto result = as_variant(handle)->get<T>();
    if (!result) { return generic_status(result.error()); }
    *out = *result;
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

template <typename T, typename Out, typename Convert>
int get_exact(Out* out, jsonc_value_t handle, Convert convert) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto result = as_variant(handle)->as<T>();
    if (!result) { return generic_status(result.error()); }
    *out = convert(result->get());
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

template <typename T>
int get_object_scalar(T* out, jsonc_object_t object, const char* key) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value(&value, object, key);
    return status == JSONC_STATUS_OK ? get_scalar(out, value) : status;
}

template <typename T>
int get_array_scalar(T* out, jsonc_array_t array, size_t index) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, array, index);
    return status == JSONC_STATUS_OK ? get_scalar(out, value) : status;
}

template <typename T>
int set_object_scalar(jsonc_object_t object, const char* key, T&& value) JSONC_TRY {
    if (object == nullptr || key == nullptr) {
        ErrorManager::instance().setLastError("invalid object or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(key);
    invalidate_dump_cache();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    as_object(object)->operator[](key_copy) = std::forward<T>(value);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

template <typename T>
int set_value_scalar(jsonc_value_t handle, T&& value) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    json_type snapshot(std::forward<T>(value));
    invalidate_dump_cache();
    *as_variant(handle) = std::move(snapshot);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

template <typename T>
int set_array_scalar(jsonc_array_t array, size_t index, T&& value) JSONC_TRY {
    if (array == nullptr) {
        ErrorManager::instance().setLastError("invalid array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(array)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    invalidate_dump_cache();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked against array size.
    as_array(array)->operator[](index) = std::forward<T>(value);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

template <typename T>
int add_array_scalar(jsonc_array_t array, T&& value) JSONC_TRY {
    if (array == nullptr) {
        ErrorManager::instance().setLastError("invalid array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    as_array(array)->emplace_back(std::forward<T>(value));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

using number_copy_fn = size_t (*)(char*, size_t, const json_type&);

int copy_number_status(size_t* out_length, char* data, size_t length, jsonc_value_t value, number_copy_fn copy) JSONC_TRY {
    const size_t required = copy(nullptr, 0, *as_variant(value));
    if (required == SIZE_MAX) { return JSONC_TYPE_ERROR; }
    *out_length = required;
    if (data == nullptr || length == 0) { return JSONC_STATUS_OK; }
    if (length <= required) {
        ErrorManager::instance().setLastError("buffer too small");
        return JSONC_ERROR_BUFFER_TOO_SMALL;
    }
    if (copy(data, length, *as_variant(value)) == SIZE_MAX) {
        *out_length = 0;
        return JSONC_TYPE_ERROR;
    }
    return JSONC_STATUS_OK;
}
catch (const std::bad_alloc&) {
    *out_length = 0;
    ErrorManager::instance().setLastError("out of memory");
    return JSONC_ERROR_OUT_OF_MEMORY;
}
catch (...) {
    *out_length = 0;
    ErrorManager::instance().setLastError("unknown error");
    return JSONC_ERROR_UNKNOWN_ERROR;
}

int get_object_number(size_t* out_length, jsonc_object_t object, char* data, size_t length, const char* key, number_copy_fn copy) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value(&value, object, key);
    return status == JSONC_STATUS_OK ? copy_number_status(out_length, data, length, value, copy) : status;
}

int get_array_number(size_t* out_length, jsonc_array_t array, char* data, size_t length, size_t index, number_copy_fn copy) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, array, index);
    return status == JSONC_STATUS_OK ? copy_number_status(out_length, data, length, value, copy) : status;
}

template <typename Parse>
int set_value_number(jsonc_value_t handle, const char* text, Parse parse) JSONC_TRY {
    if (handle == nullptr || text == nullptr) {
        ErrorManager::instance().setLastError("invalid value or number");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto parsed = parse(text);
    if (!parsed) {
        ErrorManager::instance().setLastError("invalid numeric text");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return set_value_scalar(handle, std::move(*parsed));
}
JSONC_CATCH_STATUS

template <typename Parse>
int set_object_number(jsonc_object_t object, const char* key, const char* text, Parse parse) JSONC_TRY {
    if (object == nullptr || key == nullptr || text == nullptr) {
        ErrorManager::instance().setLastError("invalid object, key, or number");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(key);
    auto              parsed = parse(text);
    if (!parsed) {
        ErrorManager::instance().setLastError("invalid numeric text");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return set_object_scalar(object, key_copy.c_str(), std::move(*parsed));
}
JSONC_CATCH_STATUS

template <typename Parse>
int set_array_number(jsonc_array_t array, size_t index, const char* text, Parse parse) JSONC_TRY {
    if (array == nullptr || text == nullptr) {
        ErrorManager::instance().setLastError("invalid array or number");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(array)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    auto parsed = parse(text);
    if (!parsed) {
        ErrorManager::instance().setLastError("invalid numeric text");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return set_array_scalar(array, index, std::move(*parsed));
}
JSONC_CATCH_STATUS

template <typename Parse>
int add_array_number(jsonc_array_t array, const char* text, Parse parse) JSONC_TRY {
    if (array == nullptr || text == nullptr) {
        ErrorManager::instance().setLastError("invalid array or number");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto parsed = parse(text);
    if (!parsed) {
        ErrorManager::instance().setLastError("invalid numeric text");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return add_array_scalar(array, std::move(*parsed));
}
JSONC_CATCH_STATUS

int object_key_comments(
    size_t*        out_length,
    jsonc_object_t handle,
    char*          data,
    size_t         length,
    const char*    key,
    size_t         key_length,
    bool           before
) JSONC_TRY {
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid output, object, or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto*      object   = as_object(handle);
    const auto key_view = as_byte_range(key, key_length);
    if (!object->contains(key_view)) {
        ErrorManager::instance().setLastError("object key was not found");
        return JSONC_KEY_ERROR;
    }
    if (before && object->has_key_before_comments(key_view)) {
        return copy_comments_status(out_length, data, length, object->key_before_comments(key_view));
    }
    if (!before && object->has_key_after_comments(key_view)) {
        return copy_comments_status(out_length, data, length, object->key_after_comments(key_view));
    }
    return copy_text_status(out_length, data, length, "");
}
JSONC_CATCH_STATUS

int object_value_comments(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length, bool before) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value_n(&value, handle, key, key_length);
    if (status != JSONC_STATUS_OK) { return status; }
    return before ? jsonc_value_get_comments_before(out_length, value, data, length)
                  : jsonc_value_get_comments_after(out_length, value, data, length);
}

int set_object_key_comments(jsonc_object_t handle, const char* key, size_t key_length, const char* comments, bool before) JSONC_TRY {
    if (handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid object or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(as_byte_range(key, key_length));
    auto*             object = as_object(handle);
    if (!object->contains(key_copy)) {
        ErrorManager::instance().setLastError("object key was not found");
        return JSONC_KEY_ERROR;
    }
    if (comments == nullptr) {
        invalidate_dump_cache();
        if (before) {
            object->clear_key_before_comments(key_copy);
        } else {
            object->clear_key_after_comments(key_copy);
        }
    } else {
        auto split = split_comments(comments);
        invalidate_dump_cache();
        if (before) {
            object->key_before_comments(key_copy) = std::move(split);
        } else {
            object->key_after_comments(key_copy) = std::move(split);
        }
    }
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int set_object_value_comments(jsonc_object_t handle, const char* key, size_t key_length, const char* comments, bool before) JSONC_TRY {
    if (handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid object or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type                key_copy(as_byte_range(key, key_length));
    const std::optional<string_type> comment_copy = comments == nullptr ? std::nullopt : std::optional<string_type>(comments);
    jsonc_value_t                    value        = nullptr;
    const int                        status       = jsonc_object_get_or_create_n(&value, handle, key_copy.data(), key_copy.size());
    if (status != JSONC_STATUS_OK) { return status; }
    const char* text = comment_copy ? comment_copy->c_str() : nullptr;
    return before ? jsonc_value_set_comments_before(value, text) : jsonc_value_set_comments_after(value, text);
}
JSONC_CATCH_STATUS
} // namespace

struct jsonc_object_iterator_state {
    object_type* object;
    size_t       index;
};

struct jsonc_array_iterator_state {
    array_type* array;
    size_t      index;
};

extern "C" {

int JSONC_CALL jsonc_set_allocator(jsonc_allocate_fn allocate, jsonc_deallocate_fn deallocate) {
    if (allocate == nullptr || deallocate == nullptr) {
        ErrorManager::instance().setLastError("allocator callbacks must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    allocator_lock_guard guard;
    if (selected_allocator.load(std::memory_order_relaxed) != nullptr) {
        ErrorManager::instance().setLastError("allocator has already been selected");
        return JSONC_ERROR_INVALID_STATE;
    }
    configured_allocator = {allocate, deallocate};
    selected_allocator.store(&configured_allocator, std::memory_order_release);
    return JSONC_STATUS_OK;
}

const char* JSONC_CALL jsonc_get_library_version_string() {
    return "v" JSONC_STRINGIZE(JSONC_VERSION_MAJOR) "." JSONC_STRINGIZE(JSONC_VERSION_MINOR) "." JSONC_STRINGIZE(JSONC_VERSION_PATCH);
}

uint8_t JSONC_CALL jsonc_get_library_version_major() { return JSONC_VERSION_MAJOR; }
uint8_t JSONC_CALL jsonc_get_library_version_minor() { return JSONC_VERSION_MINOR; }
uint8_t JSONC_CALL jsonc_get_library_version_patch() { return JSONC_VERSION_PATCH; }

const char* JSONC_CALL jsonc_get_last_error() { return ErrorManager::instance().getLastError(); }

void JSONC_CALL jsonc_clear_last_error() { ErrorManager::instance().setLastError(""); }

size_t JSONC_CALL jsonc_get_max_parse_depth() { return sculk::jsonc::get_max_parse_depth(); }

int JSONC_CALL jsonc_set_max_parse_depth(size_t depth) {
    if (!sculk::jsonc::set_max_parse_depth(depth)) {
        ErrorManager::instance().setLastError("maximum parse depth must be positive");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return JSONC_STATUS_OK;
}

void JSONC_CALL jsonc_clear_dump_cache() { dump_cache.reset(); }

int JSONC_CALL jsonc_parse_content(jsonc_value_t* out, const char* content, bool allow_trailing_comma) {
    if (content == nullptr || out == nullptr) {
        ErrorManager::instance().setLastError(content == nullptr ? "content must not be NULL" : "out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return parse_content_impl(std::string_view(content), allow_trailing_comma, false, out);
}

int JSONC_CALL jsonc_parse_content_n(jsonc_value_t* out, const char* content, size_t length, bool allow_trailing_comma) {
    if (content == nullptr || out == nullptr) {
        ErrorManager::instance().setLastError(content == nullptr ? "content must not be NULL" : "out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return parse_content_impl(std::string_view(content, length), allow_trailing_comma, false, out);
}

int JSONC_CALL jsonc_parse_content_strict(jsonc_value_t* out, const char* content, bool allow_trailing_comma) {
    if (content == nullptr || out == nullptr) {
        ErrorManager::instance().setLastError(content == nullptr ? "content must not be NULL" : "out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return parse_content_impl(std::string_view(content), allow_trailing_comma, true, out);
}

int JSONC_CALL jsonc_parse_content_n_strict(jsonc_value_t* out, const char* content, size_t length, bool allow_trailing_comma) {
    if (content == nullptr || out == nullptr) {
        ErrorManager::instance().setLastError(content == nullptr ? "content must not be NULL" : "out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return parse_content_impl(std::string_view(content, length), allow_trailing_comma, true, out);
}

int JSONC_CALL jsonc_value_get_string_copy(size_t* out_length, jsonc_value_t handle, char* data, size_t length) JSONC_TRY {
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto result = as_variant(handle)->as<string_type>();
    if (!result) { return generic_status(result.error()); }
    return copy_text_status(out_length, data, length, result->get());
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_get_value_type(jsonc_value_t handle) {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_VALUE_TYPE_INVALID;
    }
    return static_cast<int>(as_variant(handle)->type());
}

int JSONC_CALL jsonc_value_to_bool(bool* out, jsonc_value_t handle) { return get_scalar(out, handle); }
int JSONC_CALL jsonc_value_to_signed(int64_t* out, jsonc_value_t handle) { return get_scalar(out, handle); }
int JSONC_CALL jsonc_value_to_unsigned(uint64_t* out, jsonc_value_t handle) { return get_scalar(out, handle); }
int JSONC_CALL jsonc_value_to_float(double* out, jsonc_value_t handle) { return get_scalar(out, handle); }

int JSONC_CALL jsonc_value_as_string(const char** out, jsonc_value_t handle) {
    return get_exact<string_type>(out, handle, [](auto& value) { return value.c_str(); });
}

int JSONC_CALL jsonc_value_as_big_int(const char** out, jsonc_value_t handle) {
    return get_exact<json_type::big_integer_type>(out, handle, [](auto& value) { return value.text().data(); });
}

int JSONC_CALL jsonc_value_as_high_precision_float(const char** out, jsonc_value_t handle) {
    return get_exact<json_type::high_precision_float_type>(out, handle, [](auto& value) { return value.text().data(); });
}

int JSONC_CALL jsonc_value_as_object(jsonc_object_t* out, jsonc_value_t handle) {
    return get_exact<object_type>(out, handle, [](auto& value) { return as_handle(&value); });
}

int JSONC_CALL jsonc_value_as_array(jsonc_array_t* out, jsonc_value_t handle) {
    return get_exact<array_type>(out, handle, [](auto& value) { return as_handle(&value); });
}

int JSONC_CALL jsonc_value_set_null(jsonc_value_t handle) { return set_value_scalar(handle, json_type{}); }
int JSONC_CALL jsonc_value_set_bool(jsonc_value_t handle, bool value) { return set_value_scalar(handle, value); }
int JSONC_CALL jsonc_value_set_signed(jsonc_value_t handle, int64_t value) { return set_value_scalar(handle, value); }
int JSONC_CALL jsonc_value_set_unsigned(jsonc_value_t handle, uint64_t value) { return set_value_scalar(handle, value); }
int JSONC_CALL jsonc_value_set_float(jsonc_value_t handle, double value) {
    if (reject_non_finite_float(value)) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return set_value_scalar(handle, value);
}
int JSONC_CALL jsonc_value_set_any_int(jsonc_value_t handle, const char* value) {
    return set_value_number(handle, value, [](std::string_view text) { return json_type::from_any_int(text); });
}
int JSONC_CALL jsonc_value_set_any_float(jsonc_value_t handle, const char* value) {
    return set_value_number(handle, value, [](std::string_view text) { return json_type::from_any_float(text); });
}
int JSONC_CALL jsonc_value_set_any_number(jsonc_value_t handle, const char* value) {
    return set_value_number(handle, value, [](std::string_view text) { return json_type::from_any_number(text); });
}
int JSONC_CALL jsonc_value_set_string(jsonc_value_t handle, const char* value) {
    if (reject_null_text(value, "value must not be NULL")) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return jsonc_value_set_string_n(handle, value, std::strlen(value));
}
int JSONC_CALL jsonc_value_set_string_n(jsonc_value_t handle, const char* value, size_t length) {
    if (handle == nullptr || reject_null_range(value, length, "value must not be NULL")) {
        if (handle == nullptr) { ErrorManager::instance().setLastError("invalid value"); }
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return set_value_scalar(handle, as_byte_range(value, length));
}
int JSONC_CALL jsonc_value_set_object(jsonc_value_t handle, jsonc_object_t value) {
    if (value == nullptr) {
        ErrorManager::instance().setLastError("invalid object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return set_value_scalar(handle, *as_object(value));
}
int JSONC_CALL jsonc_value_set_array(jsonc_value_t handle, jsonc_array_t value) {
    if (value == nullptr) {
        ErrorManager::instance().setLastError("invalid array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return set_value_scalar(handle, *as_array(value));
}

int JSONC_CALL jsonc_value_get_comments_before(size_t* out_length, jsonc_value_t handle, char* data, size_t length) JSONC_TRY {
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return copy_comments_status(out_length, data, length, as_variant(handle)->before_comments());
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_get_comments_after(size_t* out_length, jsonc_value_t handle, char* data, size_t length) JSONC_TRY {
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return copy_comments_status(out_length, data, length, as_variant(handle)->after_comments());
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_merge_patch(jsonc_value_t lhs, jsonc_value_t rhs) JSONC_TRY {
    if (lhs == nullptr || rhs == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    as_variant(lhs)->merge_patch(*as_variant(rhs));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_deep_merge(jsonc_value_t lhs, jsonc_value_t rhs, bool merge_list) JSONC_TRY {
    if (lhs == nullptr || rhs == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    as_variant(lhs)->deep_merge(*as_variant(rhs), merge_list);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_merge_comments(jsonc_value_t lhs, jsonc_value_t rhs) JSONC_TRY {
    if (lhs == nullptr || rhs == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    as_variant(lhs)->merge_comments(*as_variant(rhs));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_set_comments_before(jsonc_value_t handle, const char* comments) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    auto* value = as_variant(handle);
    if (comments == nullptr) {
        value->clear_before_comments();
    } else {
        value->before_comments() = split_comments(comments);
    }
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_set_comments_after(jsonc_value_t handle, const char* comments) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    auto* value = as_variant(handle);
    if (comments == nullptr) {
        value->clear_after_comments();
    } else {
        value->after_comments() = split_comments(comments);
    }
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_dump(
    size_t*       out_length,
    jsonc_value_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format,
    bool          sanitize_block_comments
) JSONC_TRY {
    return dump_status(
        out_length,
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
JSONC_CATCH_STATUS

bool JSONC_CALL jsonc_object_contains(jsonc_object_t handle, const char* key) JSONC_TRY {
    if (handle == nullptr || key == nullptr) {
        ErrorManager::instance().setLastError("invalid object or key");
        return false;
    }
    return as_object(handle)->contains(key);
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_contains_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid object");
        return false;
    }
    if (reject_null_range(key, key_length, "key must not be NULL")) { return false; }
    return as_object(handle)->contains(as_byte_range(key, key_length));
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_value_is_any_int_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    if (!valid_object_query(handle, key) || !as_object(handle)->contains(key)) { return false; }
    const auto* value = result_pointer(as_object(handle)->at(key));
    return value != nullptr && value->is_number_integer();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_value_is_any_float_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    if (!valid_object_query(handle, key) || !as_object(handle)->contains(key)) { return false; }
    const auto* value = result_pointer(as_object(handle)->at(key));
    return value != nullptr && value->is_number_float();
}
JSONC_CATCH(false)

bool JSONC_CALL jsonc_object_value_is_any_number_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    if (!valid_object_query(handle, key) || !as_object(handle)->contains(key)) { return false; }
    const auto* value = result_pointer(as_object(handle)->at(key));
    return value != nullptr && value->is_number();
}
JSONC_CATCH(false)

int JSONC_CALL jsonc_object_get_type(jsonc_object_t handle, const char* key) JSONC_TRY {
    if (!valid_object_query(handle, key) || !as_object(handle)->contains(key)) { return JSONC_VALUE_TYPE_INVALID; }
    const auto* value = result_pointer(as_object(handle)->at(key));
    return value != nullptr ? static_cast<int>(value->type()) : JSONC_VALUE_TYPE_INVALID;
}
JSONC_CATCH(JSONC_VALUE_TYPE_INVALID)

int JSONC_CALL jsonc_object_get_value_n(jsonc_value_t* out, jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    if (out == nullptr || handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid output, object, or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const auto key_view = as_byte_range(key, key_length);
    auto*      object   = as_object(handle);
    if (!object->contains(key_view)) {
        ErrorManager::instance().setLastError("object key was not found");
        return JSONC_KEY_ERROR;
    }
    auto result = object->at(key_view);
    if (!result) {
        ErrorManager::instance().setDetailedError(result.error().message());
        return JSONC_KEY_ERROR;
    }
    *out = as_handle(&result->get());
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_get_value(jsonc_value_t* out, jsonc_object_t handle, const char* key) {
    if (key == nullptr) {
        ErrorManager::instance().setLastError("key must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return jsonc_object_get_value_n(out, handle, key, std::strlen(key));
}

int JSONC_CALL jsonc_object_get_or_create_n(jsonc_value_t* out, jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    if (out == nullptr || handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid output, object, or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const auto key_view = as_byte_range(key, key_length);
    if (as_object(handle)->contains(key_view)) {
        auto result = as_object(handle)->at(key_view);
        if (!result) { return generic_status(result.error()); }
        *out = as_handle(&result->get());
        return JSONC_STATUS_OK;
    }
    const string_type key_copy(key_view);
    invalidate_dump_cache();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts the missing key.
    *out = as_handle(&as_object(handle)->operator[](key_copy));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_get_or_create(jsonc_value_t* out, jsonc_object_t handle, const char* key) {
    if (key == nullptr) {
        ErrorManager::instance().setLastError("key must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return jsonc_object_get_or_create_n(out, handle, key, std::strlen(key));
}

int JSONC_CALL jsonc_object_set_value_n(jsonc_object_t handle, const char* key, size_t key_length, jsonc_value_t value) JSONC_TRY {
    if (handle == nullptr || value == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid object, key, or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(as_byte_range(key, key_length));
    json_type         snapshot = *as_variant(value);
    invalidate_dump_cache();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    as_object(handle)->operator[](key_copy) = std::move(snapshot);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_set_value(jsonc_object_t handle, const char* key, jsonc_value_t value) {
    if (reject_null_text(key, "key must not be NULL")) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return jsonc_object_set_value_n(handle, key, std::strlen(key), value);
}

int JSONC_CALL jsonc_object_get_bool(bool* out, jsonc_object_t handle, const char* key) { return get_object_scalar(out, handle, key); }

int JSONC_CALL jsonc_object_set_bool(jsonc_object_t handle, const char* key, bool value) { return set_object_scalar(handle, key, value); }

int JSONC_CALL jsonc_object_set_null(jsonc_object_t handle, const char* key) { return set_object_scalar(handle, key, json_type{}); }

int JSONC_CALL jsonc_object_set_null_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    if (handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid object or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(as_byte_range(key, key_length));
    invalidate_dump_cache();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    as_object(handle)->operator[](key_copy) = json_type{};
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_get_signed(int64_t* out, jsonc_object_t handle, const char* key) { return get_object_scalar(out, handle, key); }

int JSONC_CALL jsonc_object_set_signed(jsonc_object_t handle, const char* key, int64_t value) { return set_object_scalar(handle, key, value); }

int JSONC_CALL jsonc_object_get_unsigned(uint64_t* out, jsonc_object_t handle, const char* key) { return get_object_scalar(out, handle, key); }

int JSONC_CALL jsonc_object_set_unsigned(jsonc_object_t handle, const char* key, uint64_t value) { return set_object_scalar(handle, key, value); }

int JSONC_CALL jsonc_object_get_any_int(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key) {
    return get_object_number(out_length, handle, data, length, key, copy_any_integer);
}
int JSONC_CALL jsonc_object_set_any_int(jsonc_object_t handle, const char* key, const char* value) {
    return set_object_number(handle, key, value, [](std::string_view text) { return json_type::from_any_int(text); });
}

int JSONC_CALL jsonc_object_get_float(double* out, jsonc_object_t handle, const char* key) { return get_object_scalar(out, handle, key); }

int JSONC_CALL jsonc_object_set_float(jsonc_object_t handle, const char* key, double value) {
    if (reject_non_finite_float(value)) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return set_object_scalar(handle, key, value);
}

int JSONC_CALL jsonc_object_get_any_float(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key) {
    return get_object_number(out_length, handle, data, length, key, copy_any_float);
}

int JSONC_CALL jsonc_object_set_any_float(jsonc_object_t handle, const char* key, const char* value) {
    return set_object_number(handle, key, value, [](std::string_view text) { return json_type::from_any_float(text); });
}

int JSONC_CALL jsonc_object_get_any_number(size_t* out_length, jsonc_object_t handle, char* data, size_t length, const char* key) {
    return get_object_number(out_length, handle, data, length, key, copy_any_number);
}

int JSONC_CALL jsonc_object_set_any_number(jsonc_object_t handle, const char* key, const char* value) {
    return set_object_number(handle, key, value, [](std::string_view text) { return json_type::from_any_number(text); });
}

int JSONC_CALL jsonc_object_get_string(const char** out, jsonc_object_t handle, const char* key) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value(&value, handle, key);
    return status == JSONC_STATUS_OK ? jsonc_value_as_string(out, value) : status;
}

int JSONC_CALL
jsonc_object_get_string_copy_n(size_t* out_length, jsonc_object_t handle, const char* key, size_t key_length, char* data, size_t length) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value_n(&value, handle, key, key_length);
    return status == JSONC_STATUS_OK ? jsonc_value_get_string_copy(out_length, value, data, length) : status;
}

int JSONC_CALL jsonc_object_set_string(jsonc_object_t handle, const char* key, const char* value) {
    if (reject_null_text(value, "value must not be NULL") || reject_null_text(key, "key must not be NULL")) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return jsonc_object_set_string_n(handle, key, std::strlen(key), value, std::strlen(value));
}

int JSONC_CALL
jsonc_object_set_string_n(jsonc_object_t handle, const char* key, size_t key_length, const char* value, size_t value_length) JSONC_TRY {
    if (handle == nullptr || reject_null_range(key, key_length, "key must not be NULL")
        || reject_null_range(value, value_length, "value must not be NULL")) {
        if (handle == nullptr) { ErrorManager::instance().setLastError("invalid object"); }
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    const string_type key_copy(as_byte_range(key, key_length));
    const string_type value_copy(as_byte_range(value, value_length));
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
    as_object(handle)->operator[](key_copy) = std::string_view(value_copy);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_get_object(jsonc_object_t* out, jsonc_object_t handle, const char* key) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value(&value, handle, key);
    return status == JSONC_STATUS_OK ? jsonc_value_as_object(out, value) : status;
}

int JSONC_CALL jsonc_object_add_new_object(jsonc_object_t* out, jsonc_object_t handle, const char* key) JSONC_TRY {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_or_create(&value, handle, key);
    if (status != JSONC_STATUS_OK) { return status; }
    invalidate_dump_cache();
    *as_variant(value) = object_type();
    return jsonc_value_as_object(out, value);
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_set_object(jsonc_object_t handle, const char* key, jsonc_object_t value) JSONC_TRY {
    if (handle == nullptr || key == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid object, key, or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(key);
    const object_type value_copy(*as_object(value));
    return set_object_scalar(handle, key_copy.c_str(), value_copy);
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_get_array(jsonc_array_t* out, jsonc_object_t handle, const char* key) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_value(&value, handle, key);
    return status == JSONC_STATUS_OK ? jsonc_value_as_array(out, value) : status;
}

int JSONC_CALL jsonc_object_add_new_array(jsonc_array_t* out, jsonc_object_t handle, const char* key) JSONC_TRY {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_object_get_or_create(&value, handle, key);
    if (status != JSONC_STATUS_OK) { return status; }
    invalidate_dump_cache();
    *as_variant(value) = array_type();
    return jsonc_value_as_array(out, value);
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_set_array(jsonc_object_t handle, const char* key, jsonc_array_t value) JSONC_TRY {
    if (handle == nullptr || key == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid object, key, or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(key);
    const array_type  value_copy(*as_array(value));
    return set_object_scalar(handle, key_copy.c_str(), value_copy);
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_get_size(size_t* out, jsonc_object_t handle) {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = as_object(handle)->size();
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_object_get_key_at_index(const char** out, jsonc_object_t handle, size_t index) {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_object(handle)->size()) {
        ErrorManager::instance().setLastError("object index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    *out = as_object(handle)->key_index(index).c_str();
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_object_get_key_at_index_copy(size_t* out_length, jsonc_object_t handle, size_t index, char* data, size_t length) JSONC_TRY {
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_object(handle)->size()) {
        ErrorManager::instance().setLastError("object index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    return copy_text_status(out_length, data, length, as_object(handle)->key_index(index));
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_iterator_begin(jsonc_object_iterator_t* out, jsonc_object_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = allocate_object<jsonc_object_iterator_state>(as_object(handle), size_t{0});
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_iterator_end(jsonc_object_iterator_t* out, jsonc_object_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* object = as_object(handle);
    *out         = allocate_object<jsonc_object_iterator_state>(object, object->size());
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

bool JSONC_CALL jsonc_object_iterator_valid(jsonc_object_iterator_t iterator) {
    if (iterator == nullptr) { return false; }
    auto* state = iterator;
    return state->object != nullptr && state->index < state->object->size();
}

int JSONC_CALL jsonc_object_iterator_next(jsonc_object_iterator_t iterator) {
    if (iterator == nullptr) {
        ErrorManager::instance().setLastError("invalid iterator");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (!jsonc_object_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("object iterator is at end");
        return JSONC_OUT_OF_RANGE;
    }
    ++iterator->index;
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_object_iterator_key(const char** out, jsonc_object_iterator_t iterator) {
    if (out == nullptr || iterator == nullptr) {
        ErrorManager::instance().setLastError("invalid output or iterator");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (!jsonc_object_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("object iterator is at end");
        return JSONC_OUT_OF_RANGE;
    }
    *out = iterator->object->key_index(iterator->index).c_str();
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_object_iterator_key_copy(size_t* out_length, jsonc_object_iterator_t iterator, char* data, size_t length) JSONC_TRY {
    if (out_length != nullptr) { *out_length = 0; }
    if (out_length == nullptr || iterator == nullptr) {
        ErrorManager::instance().setLastError("invalid output or iterator");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (!jsonc_object_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("object iterator is at end");
        return JSONC_OUT_OF_RANGE;
    }
    return copy_text_status(out_length, data, length, iterator->object->key_index(iterator->index));
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_iterator_value(jsonc_value_t* out, jsonc_object_iterator_t iterator) JSONC_TRY {
    if (out == nullptr || iterator == nullptr) {
        ErrorManager::instance().setLastError("invalid output or iterator");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (!jsonc_object_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("object iterator is at end");
        return JSONC_OUT_OF_RANGE;
    }
    auto result = iterator->object->at(iterator->object->key_index(iterator->index));
    if (!result) { return generic_status(result.error()); }
    *out = as_handle(&result->get());
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

void JSONC_CALL jsonc_object_iterator_free(jsonc_object_iterator_t iterator) { destroy_object(iterator); }

int JSONC_CALL jsonc_object_clear(jsonc_object_t handle) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    as_object(handle)->clear();
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_remove(jsonc_object_t handle, const char* key) {
    if (key == nullptr) {
        ErrorManager::instance().setLastError("key must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    return jsonc_object_remove_n(handle, key, std::strlen(key));
}

int JSONC_CALL jsonc_object_remove_n(jsonc_object_t handle, const char* key, size_t key_length) JSONC_TRY {
    if (handle == nullptr || (key == nullptr && key_length != 0)) {
        ErrorManager::instance().setLastError("invalid object or key");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    const string_type key_copy(as_byte_range(key, key_length));
    invalidate_dump_cache();
    if (!as_object(handle)->erase(key_copy)) {
        ErrorManager::instance().setLastError("object key was not found");
        return JSONC_KEY_ERROR;
    }
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_dump(
    size_t*        out_length,
    jsonc_object_t handle,
    char*          data,
    size_t         length,
    int            indent,
    bool           ensure_ascii,
    bool           ignore_comments,
    bool           multi_line_comments_format,
    bool           sanitize_block_comments
) JSONC_TRY {
    return dump_status(
        out_length,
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
JSONC_CATCH_STATUS

#define JSONC_OBJECT_GET_COMMENTS(name, helper, before)                                                                                              \
    int JSONC_CALL jsonc_object_get_##name##_n(size_t* out, jsonc_object_t handle, char* data, size_t length, const char* key, size_t key_length) {  \
        return helper(out, handle, data, length, key, key_length, before);                                                                           \
    }                                                                                                                                                \
    int JSONC_CALL jsonc_object_get_##name(size_t* out, jsonc_object_t handle, char* data, size_t length, const char* key) {                         \
        if (key == nullptr) {                                                                                                                        \
            if (out != nullptr) { *out = 0; }                                                                                                        \
            ErrorManager::instance().setLastError("key must not be NULL");                                                                           \
            return JSONC_ERROR_INVALID_ARGUMENT;                                                                                                     \
        }                                                                                                                                            \
        return helper(out, handle, data, length, key, std::strlen(key), before);                                                                     \
    }
JSONC_OBJECT_GET_COMMENTS(key_comments_before, object_key_comments, true)
JSONC_OBJECT_GET_COMMENTS(key_comments_after, object_key_comments, false)
JSONC_OBJECT_GET_COMMENTS(value_comments_before, object_value_comments, true)
JSONC_OBJECT_GET_COMMENTS(value_comments_after, object_value_comments, false)
#undef JSONC_OBJECT_GET_COMMENTS

#define JSONC_OBJECT_SET_COMMENTS(name, helper, before)                                                                                              \
    int JSONC_CALL jsonc_object_set_##name##_n(jsonc_object_t handle, const char* key, size_t key_length, const char* comments) {                    \
        return helper(handle, key, key_length, comments, before);                                                                                    \
    }                                                                                                                                                \
    int JSONC_CALL jsonc_object_set_##name(jsonc_object_t handle, const char* key, const char* comments) {                                           \
        if (key == nullptr) {                                                                                                                        \
            ErrorManager::instance().setLastError("key must not be NULL");                                                                           \
            return JSONC_ERROR_INVALID_ARGUMENT;                                                                                                     \
        }                                                                                                                                            \
        return helper(handle, key, std::strlen(key), comments, before);                                                                              \
    }
JSONC_OBJECT_SET_COMMENTS(key_comments_before, set_object_key_comments, true)
JSONC_OBJECT_SET_COMMENTS(key_comments_after, set_object_key_comments, false)
JSONC_OBJECT_SET_COMMENTS(value_comments_before, set_object_value_comments, true)
JSONC_OBJECT_SET_COMMENTS(value_comments_after, set_object_value_comments, false)
#undef JSONC_OBJECT_SET_COMMENTS

int JSONC_CALL jsonc_object_equals(bool* out, jsonc_object_t lhs, jsonc_object_t rhs) JSONC_TRY {
    if (out == nullptr || lhs == nullptr || rhs == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = (*as_object(lhs)) == (*as_object(rhs));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_get_type(jsonc_array_t handle, size_t index) {
    if (!valid_array_query(handle) || index >= as_array(handle)->size()) { return JSONC_VALUE_TYPE_INVALID; }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked against array size.
    return static_cast<int>(as_array(handle)->operator[](index).type());
}

int JSONC_CALL jsonc_array_get_value(jsonc_value_t* out, jsonc_array_t handle, size_t index) {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(handle)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked against array size.
    *out = as_handle(&as_array(handle)->operator[](index));
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_array_set_value(jsonc_array_t handle, size_t index, jsonc_value_t value) JSONC_TRY {
    if (handle == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid array or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(handle)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    json_type snapshot(*as_variant(value));
    return set_array_scalar(handle, index, std::move(snapshot));
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_add_value(jsonc_array_t handle, jsonc_value_t value) JSONC_TRY {
    if (handle == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid array or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    json_type snapshot(*as_variant(value));
    return add_array_scalar(handle, std::move(snapshot));
}
JSONC_CATCH_STATUS

bool JSONC_CALL jsonc_array_value_is_any_int_type(jsonc_array_t handle, size_t index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): short-circuit evaluation checks the index first.
    return valid_array_query(handle) && index < as_array(handle)->size() && as_array(handle)->operator[](index).is_number_integer();
}

bool JSONC_CALL jsonc_array_value_is_any_float_type(jsonc_array_t handle, size_t index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): short-circuit evaluation checks the index first.
    return valid_array_query(handle) && index < as_array(handle)->size() && as_array(handle)->operator[](index).is_number_float();
}

bool JSONC_CALL jsonc_array_value_is_any_number_type(jsonc_array_t handle, size_t index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): short-circuit evaluation checks the index first.
    return valid_array_query(handle) && index < as_array(handle)->size() && as_array(handle)->operator[](index).is_number();
}

int JSONC_CALL jsonc_array_get_bool(bool* out, jsonc_array_t handle, size_t index) { return get_array_scalar(out, handle, index); }

int JSONC_CALL jsonc_array_set_bool(jsonc_array_t handle, size_t index, bool value) { return set_array_scalar(handle, index, value); }

int JSONC_CALL jsonc_array_set_null(jsonc_array_t handle, size_t index) { return set_array_scalar(handle, index, json_type{}); }

int JSONC_CALL jsonc_array_add_bool(jsonc_array_t handle, bool value) { return add_array_scalar(handle, value); }

int JSONC_CALL jsonc_array_add_null(jsonc_array_t handle) { return add_array_scalar(handle, json_type{}); }

int JSONC_CALL jsonc_array_get_signed(int64_t* out, jsonc_array_t handle, size_t index) { return get_array_scalar(out, handle, index); }

int JSONC_CALL jsonc_array_set_signed(jsonc_array_t handle, size_t index, int64_t value) { return set_array_scalar(handle, index, value); }

int JSONC_CALL jsonc_array_add_signed(jsonc_array_t handle, int64_t value) { return add_array_scalar(handle, value); }

int JSONC_CALL jsonc_array_get_unsigned(uint64_t* out, jsonc_array_t handle, size_t index) { return get_array_scalar(out, handle, index); }

int JSONC_CALL jsonc_array_set_unsigned(jsonc_array_t handle, size_t index, uint64_t value) { return set_array_scalar(handle, index, value); }

int JSONC_CALL jsonc_array_add_unsigned(jsonc_array_t handle, uint64_t value) { return add_array_scalar(handle, value); }

int JSONC_CALL jsonc_array_get_any_int(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index) {
    return get_array_number(out_length, handle, data, length, index, copy_any_integer);
}

int JSONC_CALL jsonc_array_set_any_int(jsonc_array_t handle, size_t index, const char* value) {
    return set_array_number(handle, index, value, [](std::string_view text) { return json_type::from_any_int(text); });
}

int JSONC_CALL jsonc_array_add_any_int(jsonc_array_t handle, const char* value) {
    return add_array_number(handle, value, [](std::string_view text) { return json_type::from_any_int(text); });
}

int JSONC_CALL jsonc_array_get_float(double* out, jsonc_array_t handle, size_t index) { return get_array_scalar(out, handle, index); }

int JSONC_CALL jsonc_array_set_float(jsonc_array_t handle, size_t index, double value) {
    if (reject_non_finite_float(value)) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return set_array_scalar(handle, index, value);
}

int JSONC_CALL jsonc_array_add_float(jsonc_array_t handle, double value) {
    if (reject_non_finite_float(value)) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return add_array_scalar(handle, value);
}

int JSONC_CALL jsonc_array_get_any_float(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index) {
    return get_array_number(out_length, handle, data, length, index, copy_any_float);
}

int JSONC_CALL jsonc_array_set_any_float(jsonc_array_t handle, size_t index, const char* value) {
    return set_array_number(handle, index, value, [](std::string_view text) { return json_type::from_any_float(text); });
}

int JSONC_CALL jsonc_array_add_any_float(jsonc_array_t handle, const char* value) {
    return add_array_number(handle, value, [](std::string_view text) { return json_type::from_any_float(text); });
}

int JSONC_CALL jsonc_array_get_any_number(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index) {
    return get_array_number(out_length, handle, data, length, index, copy_any_number);
}

int JSONC_CALL jsonc_array_set_any_number(jsonc_array_t handle, size_t index, const char* value) {
    return set_array_number(handle, index, value, [](std::string_view text) { return json_type::from_any_number(text); });
}

int JSONC_CALL jsonc_array_add_any_number(jsonc_array_t handle, const char* value) {
    return add_array_number(handle, value, [](std::string_view text) { return json_type::from_any_number(text); });
}

int JSONC_CALL jsonc_array_get_string(const char** out, jsonc_array_t handle, size_t index) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_as_string(out, value) : status;
}

int JSONC_CALL jsonc_array_get_string_copy(size_t* out_length, jsonc_array_t handle, size_t index, char* data, size_t length) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_get_string_copy(out_length, value, data, length) : status;
}

int JSONC_CALL jsonc_array_set_string(jsonc_array_t handle, size_t index, const char* value) {
    if (reject_null_text(value, "value must not be NULL")) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return jsonc_array_set_string_n(handle, index, value, std::strlen(value));
}

int JSONC_CALL jsonc_array_set_string_n(jsonc_array_t handle, size_t index, const char* value, size_t value_length) JSONC_TRY {
    if (handle == nullptr || reject_null_range(value, value_length, "value must not be NULL")) {
        if (handle == nullptr) { ErrorManager::instance().setLastError("invalid array"); }
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(handle)->size()) {
        ErrorManager::instance().setLastError("array index out of range");
        return JSONC_OUT_OF_RANGE;
    }
    invalidate_dump_cache();
    const string_type value_copy(as_byte_range(value, value_length));
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): index was checked against array size.
    as_array(handle)->operator[](index) = std::string_view(value_copy);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_add_string(jsonc_array_t handle, const char* value) {
    if (reject_null_text(value, "value must not be NULL")) { return JSONC_ERROR_INVALID_ARGUMENT; }
    return jsonc_array_add_string_n(handle, value, std::strlen(value));
}

int JSONC_CALL jsonc_array_add_string_n(jsonc_array_t handle, const char* value, size_t value_length) JSONC_TRY {
    if (handle == nullptr || reject_null_range(value, value_length, "value must not be NULL")) {
        if (handle == nullptr) { ErrorManager::instance().setLastError("invalid array"); }
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    const string_type value_copy(as_byte_range(value, value_length));
    as_array(handle)->push_back(std::string_view(value_copy));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_get_object(jsonc_object_t* out, jsonc_array_t handle, size_t index) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_as_object(out, value) : status;
}
int JSONC_CALL jsonc_array_add_new_object(jsonc_object_t* out, jsonc_array_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    auto& arr = *as_array(handle);
    arr.push_back(object_type());
    return jsonc_value_as_object(out, as_handle(&arr.back()));
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_set_object(jsonc_array_t handle, size_t index, jsonc_object_t value) JSONC_TRY {
    if (handle == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid array or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(handle)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    const object_type value_copy(*as_object(value));
    return set_array_scalar(handle, index, value_copy);
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_get_array(jsonc_array_t* out, jsonc_array_t handle, size_t index) {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_as_array(out, value) : status;
}

int JSONC_CALL jsonc_array_add_new_array(jsonc_array_t* out, jsonc_array_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    auto& arr = *as_array(handle);
    arr.push_back(array_type());
    return jsonc_value_as_array(out, as_handle(&arr.back()));
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_set_array(jsonc_array_t handle, size_t index, jsonc_array_t value) JSONC_TRY {
    if (handle == nullptr || value == nullptr) {
        ErrorManager::instance().setLastError("invalid array or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(handle)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    const array_type value_copy(*as_array(value));
    return set_array_scalar(handle, index, value_copy);
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_get_size(size_t* out, jsonc_array_t handle) {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = as_array(handle)->size();
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_array_iterator_begin(jsonc_array_iterator_t* out, jsonc_array_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = allocate_object<jsonc_array_iterator_state>(as_array(handle), size_t{0});
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_iterator_end(jsonc_array_iterator_t* out, jsonc_array_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* array = as_array(handle);
    *out        = allocate_object<jsonc_array_iterator_state>(array, array->size());
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

bool JSONC_CALL jsonc_array_iterator_valid(jsonc_array_iterator_t iterator) {
    if (iterator == nullptr) { return false; }
    auto* state = iterator;
    return state->array != nullptr && state->index < state->array->size();
}

int JSONC_CALL jsonc_array_iterator_next(jsonc_array_iterator_t iterator) {
    if (iterator == nullptr) {
        ErrorManager::instance().setLastError("invalid iterator");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (!jsonc_array_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("array iterator is at end");
        return JSONC_OUT_OF_RANGE;
    }
    ++iterator->index;
    return JSONC_STATUS_OK;
}

int JSONC_CALL jsonc_array_iterator_value(jsonc_value_t* out, jsonc_array_iterator_t iterator) {
    if (out == nullptr || iterator == nullptr) {
        ErrorManager::instance().setLastError("invalid output or iterator");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (!jsonc_array_iterator_valid(iterator)) {
        ErrorManager::instance().setLastError("array iterator is at end");
        return JSONC_OUT_OF_RANGE;
    }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): iterator validity checks index against array size.
    *out = as_handle(&iterator->array->operator[](iterator->index));
    return JSONC_STATUS_OK;
}

void JSONC_CALL jsonc_array_iterator_free(jsonc_array_iterator_t iterator) { destroy_object(iterator); }

int JSONC_CALL jsonc_array_clear(jsonc_array_t handle) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    invalidate_dump_cache();
    as_array(handle)->clear();
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_remove(jsonc_array_t handle, size_t index) JSONC_TRY {
    if (handle == nullptr) {
        ErrorManager::instance().setLastError("invalid array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    if (index >= as_array(handle)->size()) {
        ErrorManager::instance().setLastError("array index is out of range");
        return JSONC_OUT_OF_RANGE;
    }
    invalidate_dump_cache();
    as_array(handle)->erase(index);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_dump(
    size_t*       out_length,
    jsonc_array_t handle,
    char*         data,
    size_t        length,
    int           indent,
    bool          ensure_ascii,
    bool          ignore_comments,
    bool          multi_line_comments_format,
    bool          sanitize_block_comments
) JSONC_TRY {
    return dump_status(
        out_length,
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
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_get_comments_before(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_get_comments_before(out_length, value, data, length) : status;
}

int JSONC_CALL jsonc_array_get_comments_after(size_t* out_length, jsonc_array_t handle, char* data, size_t length, size_t index) {
    if (out_length == nullptr) {
        ErrorManager::instance().setLastError("out_length must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out_length          = 0;
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_get_comments_after(out_length, value, data, length) : status;
}

int JSONC_CALL jsonc_array_set_comments_before(jsonc_array_t handle, size_t index, const char* comments) {
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_set_comments_before(value, comments) : status;
}

int JSONC_CALL jsonc_array_set_comments_after(jsonc_array_t handle, size_t index, const char* comments) {
    jsonc_value_t value  = nullptr;
    const int     status = jsonc_array_get_value(&value, handle, index);
    return status == JSONC_STATUS_OK ? jsonc_value_set_comments_after(value, comments) : status;
}

int JSONC_CALL jsonc_array_equals(bool* out, jsonc_array_t lhs, jsonc_array_t rhs) JSONC_TRY {
    if (out == nullptr || lhs == nullptr || rhs == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = (*as_array(lhs)) == (*as_array(rhs));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_clone(jsonc_value_t* out, jsonc_value_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or value");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* copy = allocate_object<json_type>(*as_variant(handle));
    *out       = as_handle(copy);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_object_clone(jsonc_object_t* out, jsonc_object_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* copy = allocate_object<object_type>(*as_object(handle));
    *out       = as_handle(copy);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_array_clone(jsonc_array_t* out, jsonc_array_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* copy = allocate_object<array_type>(*as_array(handle));
    *out       = as_handle(copy);
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_create_value(jsonc_value_t* out) JSONC_TRY {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = as_handle(allocate_object<json_type>());
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_from_object(jsonc_value_t* out, jsonc_object_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or object");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = as_handle(allocate_object<json_type>(*as_object(handle)));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_value_from_array(jsonc_value_t* out, jsonc_array_t handle) JSONC_TRY {
    if (out == nullptr || handle == nullptr) {
        ErrorManager::instance().setLastError("invalid output or array");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    *out = as_handle(allocate_object<json_type>(*as_array(handle)));
    return JSONC_STATUS_OK;
}
JSONC_CATCH_STATUS

int JSONC_CALL jsonc_create_object(jsonc_object_t* out) try {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* object = allocate_object<object_type>();
    *out         = as_handle(object);
    return JSONC_STATUS_OK;
} catch (const std::bad_alloc&) {
    ErrorManager::instance().setLastError("out of memory");
    return JSONC_ERROR_OUT_OF_MEMORY;
} catch (...) {
    ErrorManager::instance().setLastError("unknown error");
    return JSONC_ERROR_UNKNOWN_ERROR;
}

int JSONC_CALL jsonc_create_array(jsonc_array_t* out) try {
    if (out == nullptr) {
        ErrorManager::instance().setLastError("out must not be NULL");
        return JSONC_ERROR_INVALID_ARGUMENT;
    }
    auto* array = allocate_object<array_type>();
    *out        = as_handle(array);
    return JSONC_STATUS_OK;
} catch (const std::bad_alloc&) {
    ErrorManager::instance().setLastError("out of memory");
    return JSONC_ERROR_OUT_OF_MEMORY;
} catch (...) {
    ErrorManager::instance().setLastError("unknown error");
    return JSONC_ERROR_UNKNOWN_ERROR;
}

void JSONC_CALL jsonc_free_object(jsonc_object_t handle) {
    invalidate_dump_cache();
    destroy_object(as_object(handle));
}
void JSONC_CALL jsonc_free_array(jsonc_array_t handle) {
    invalidate_dump_cache();
    destroy_object(as_array(handle));
}
void JSONC_CALL jsonc_free_value(jsonc_value_t handle) {
    invalidate_dump_cache();
    destroy_object(as_variant(handle));
}
}
