// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/cjsonc/libjsonc.h>
#include <sculk/jsonc/libjsonc.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>
#include <string>
#include <thread>
#include <variant>

namespace {
enum class allocation_failure { none, bad_alloc, unexpected };
allocation_failure failure = allocation_failure::none;

struct unexpected_exception : std::exception {};

void* JSONC_CALL test_allocate(std::size_t size) {
    if (failure == allocation_failure::bad_alloc) { return nullptr; }
    if (failure == allocation_failure::unexpected) { throw unexpected_exception(); }
    return std::malloc(size);
}
void JSONC_CALL test_deallocate(void* pointer) { std::free(pointer); }
} // namespace

void* operator new(std::size_t size) {
    if (failure == allocation_failure::bad_alloc) { throw std::bad_alloc(); }
    if (failure == allocation_failure::unexpected) { throw unexpected_exception(); }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) { return memory; }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }              // NOLINT(readability-inconsistent-declaration-parameter-name)
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); } // NOLINT(readability-inconsistent-declaration-parameter-name)

namespace {
int check(bool condition, const char* message) {
    // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
    if (!condition) { std::fprintf(stderr, "%s\n", message); }
    return condition ? 0 : 1;
}

bool last_error_empty() { return std::strcmp(jsonc_get_last_error(), "") == 0; }

template <typename F>
int check_failure(F operation, const char* expected_error, const char* message, allocation_failure mode = allocation_failure::bad_alloc) {
    jsonc_clear_last_error();
    failure               = mode;
    const bool result     = operation();
    const bool diagnostic = std::strcmp(jsonc_get_last_error(), expected_error) == 0;
    jsonc_clear_last_error();
    const bool cleared = last_error_empty();
    failure            = allocation_failure::none;
    return check(result && diagnostic && cleared, message);
}

template <typename F>
int check_dump_cache(F dump, const char* expected) {
    int        failures = 0;
    char       buffer[512]{};
    char       short_buffer[2] = {'x', 'x'};
    const auto expected_size   = std::strlen(expected);
    size_t     written         = 0;
    jsonc_clear_dump_cache();
    jsonc_clear_last_error();
    failures                += check(dump(&written, nullptr, 0) == JSONC_STATUS_OK && written == expected_size, "size query must succeed");
    failure                  = allocation_failure::bad_alloc;
    const auto short_status  = dump(&written, short_buffer, sizeof(short_buffer));
    const bool short_ok =
        short_status == JSONC_ERROR_BUFFER_TOO_SMALL && written == expected_size && short_buffer[0] == 'x' && short_buffer[1] == 'x';
    const auto full_status  = dump(&written, buffer, sizeof(buffer));
    const bool full_ok      = full_status == JSONC_STATUS_OK && written == expected_size && std::strcmp(buffer, expected) == 0;
    failure                 = allocation_failure::none;
    failures               += check(short_ok, "cached short write must preserve the destination");
    failures               += check(full_ok, "cached retry must not allocate or serialize again");
    failures               += check_failure(
        [&] { return dump(&written, buffer, sizeof(buffer)) == JSONC_ERROR_OUT_OF_MEMORY && written == 0; },
        "out of memory",
        "complete write must release the cache"
    );

    failures += check(
        dump(&written, short_buffer, sizeof(short_buffer)) == JSONC_ERROR_BUFFER_TOO_SMALL && written == expected_size,
        "short initial write must report required size"
    );
    failure                  = allocation_failure::bad_alloc;
    const auto retry_status  = dump(&written, buffer, sizeof(buffer));
    failure                  = allocation_failure::none;
    failures                += check(
        retry_status == JSONC_STATUS_OK && written == expected_size && std::strcmp(buffer, expected) == 0,
        "short initial write must retain a reusable result"
    );

    failures += check(dump(&written, nullptr, 0) == JSONC_STATUS_OK && written == expected_size, "second size query must succeed");
    jsonc_clear_dump_cache();
    failures += check_failure(
        [&] { return dump(&written, buffer, sizeof(buffer)) == JSONC_ERROR_OUT_OF_MEMORY && written == 0; },
        "out of memory",
        "explicit cache clear must force serialization"
    );
    return failures;
}

int check_value_dump_cache(jsonc_value_t value, const char* expected) {
    char   buffer[512]{};
    char   short_buffer[2] = {'x', 'x'};
    size_t written         = 0;
    jsonc_clear_dump_cache();
    jsonc_clear_last_error();
    int failures = check(
        jsonc_value_dump(&written, value, nullptr, 0, -1, false, true, false, true) == JSONC_STATUS_OK && written == std::strlen(expected),
        "value size query must succeed"
    );
    failure                 = allocation_failure::bad_alloc;
    const int  short_status = jsonc_value_dump(&written, value, short_buffer, sizeof(short_buffer), -1, false, true, false, true);
    const bool short_ok =
        short_status == JSONC_ERROR_BUFFER_TOO_SMALL && written == std::strlen(expected) && short_buffer[0] == 'x' && short_buffer[1] == 'x';
    const int  full_status  = jsonc_value_dump(&written, value, buffer, sizeof(buffer), -1, false, true, false, true);
    const bool full_ok      = full_status == JSONC_STATUS_OK && written == std::strlen(expected) && std::strcmp(buffer, expected) == 0;
    failure                 = allocation_failure::none;
    failures               += check(short_ok && full_ok, "cached value short write must preserve buffer and permit allocation-free retry");
    failures               += check_failure(
        [&] {
            return jsonc_value_dump(&written, value, buffer, sizeof(buffer), -1, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && written == 0;
        },
        "out of memory",
        "complete value write must release the cache"
    );
    return failures;
}
} // namespace

int main() {
    failure = allocation_failure::bad_alloc;
    jsonc_clear_last_error();
    const bool diagnostic_initialized = last_error_empty();
    failure                           = allocation_failure::none;
    int failures                      = check(diagnostic_initialized, "diagnostic initialization must not allocate");
    failures += check(jsonc_set_allocator(test_allocate, test_deallocate) == JSONC_STATUS_OK, "allocator initialization must succeed");
#ifdef _MSC_VER
    {
        sculk::jsonc::ordered_jsonc value(42);
        bool                        emplace_failed = false;
        failure                                    = allocation_failure::bad_alloc;
        try {
            value.emplace(sculk::jsonc::value_type::object);
        } catch (const std::bad_alloc&) { emplace_failed = true; }
        failure   = allocation_failure::none;
        failures += check(emplace_failed && value.is_valueless(), "failed object emplacement must reproduce a valueless variant");

        bool check_threw = false;
        try {
            value.check_valid();
        } catch (const sculk::jsonc::invalid_state& error) {
            check_threw =
                error.category() == sculk::jsonc::error_type::invalid_state && std::strstr(error.what(), "no active alternative") != nullptr;
        }
        failures += check(check_threw, "check_valid must report the JSON invalid-state error");

        bool size_threw = false;
        try {
            (void)value.size();
        } catch (const sculk::jsonc::invalid_state& error) { size_threw = std::strstr(error.what(), "size") != nullptr; }
        failures += check(size_threw, "size must report the JSON invalid-state error");

        bool begin_threw = false;
        try {
            (void)value.begin();
        } catch (const sculk::jsonc::invalid_state& error) { begin_threw = std::strstr(error.what(), "begin") != nullptr; }
        failures += check(begin_threw, "begin must report the JSON invalid-state error");

        bool end_threw = false;
        try {
            (void)value.end();
        } catch (const sculk::jsonc::invalid_state& error) { end_threw = std::strstr(error.what(), "end") != nullptr; }
        failures += check(end_threw, "end must report the JSON invalid-state error");

        bool reverse_threw = false;
        try {
            (void)std::as_const(value).crend();
        } catch (const sculk::jsonc::invalid_state&) { reverse_threw = true; }
        failures += check(reverse_threw, "const reverse range must report the JSON invalid-state error");

        const auto reports_invalid_state = [](auto&& operation) {
            try {
                operation();
            } catch (const sculk::jsonc::invalid_state&) { return true; }
            return false;
        };
        failures += check(reports_invalid_state([&] { (void)value.dump(); }), "dump must report the JSON invalid-state error");
        failures += check(reports_invalid_state([&] { (void)value.as<std::int64_t>(); }), "as must report the JSON invalid-state error");
        failures += check(reports_invalid_state([&] { (void)value.clear(); }), "clear must report the JSON invalid-state error");
        value.emplace(sculk::jsonc::value_type::null);
        value.check_valid();
        failures += check(!value.is_valueless() && value.is_null(), "emplacement must restore a valid value");
    }
#endif

    const char*    long_text = "this text is deliberately longer than the small-string optimization and requires a memory allocation";
    const char*    long_json = "\"this text is deliberately longer than the small-string optimization and requires a memory allocation\"";
    jsonc_value_t  value     = nullptr;
    jsonc_object_t object    = nullptr;
    jsonc_array_t  array     = nullptr;
    (void)jsonc_parse_content(&value, long_json, false);
    (void)jsonc_create_object(&object);
    (void)jsonc_create_array(&array);
    if (value == nullptr || object == nullptr || array == nullptr) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "test setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }

    const auto original_object  = object;
    const auto original_array   = array;
    const auto original_value   = value;
    failures                   += check_failure(
        [&] { return jsonc_create_value(&value) == JSONC_ERROR_OUT_OF_MEMORY && value == original_value; },
        "out of memory",
        "value creation must preserve output on allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_value_from_object(&value, object) == JSONC_ERROR_OUT_OF_MEMORY && value == original_value; },
        "out of memory",
        "object conversion must preserve output on allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_value_from_array(&value, array) == JSONC_ERROR_OUT_OF_MEMORY && value == original_value; },
        "out of memory",
        "array conversion must preserve output on allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_value_set_string(value, long_text) == JSONC_ERROR_OUT_OF_MEMORY; },
        "out of memory",
        "value setter must report allocation failure"
    );
    const char* preserved_text  = nullptr;
    failures                   += check(
        jsonc_value_as_string(&preserved_text, value) == JSONC_STATUS_OK && std::strcmp(preserved_text, long_text) == 0,
        "failed value replacement must preserve its contents"
    );
    failures += check_failure(
        [&] { return jsonc_create_object(&object) == JSONC_ERROR_OUT_OF_MEMORY && object == original_object; },
        "out of memory",
        "object creation must report allocation failure without changing output"
    );
    failures += check_failure(
        [&] { return jsonc_create_array(&array) == JSONC_ERROR_OUT_OF_MEMORY && array == original_array; },
        "out of memory",
        "array creation must report allocation failure without changing output"
    );
    failures += check_failure(
        [&] { return jsonc_value_clone(&value, original_value) == JSONC_ERROR_OUT_OF_MEMORY && value == original_value; },
        "out of memory",
        "value clone must report allocation failure without changing output"
    );
    failures += check_failure(
        [&] { return jsonc_object_clone(&object, original_object) == JSONC_ERROR_OUT_OF_MEMORY && object == original_object; },
        "out of memory",
        "object clone must report allocation failure without changing output"
    );
    failures += check_failure(
        [&] { return jsonc_array_clone(&array, original_array) == JSONC_ERROR_OUT_OF_MEMORY && array == original_array; },
        "out of memory",
        "array clone must report allocation failure without changing output"
    );
    failures += check_failure(
        [&] { return jsonc_value_clone(&value, original_value) == JSONC_ERROR_UNKNOWN_ERROR && value == original_value; },
        "unknown error",
        "value clone must translate unexpected exceptions",
        allocation_failure::unexpected
    );
    failures += check_failure(
        [&] { return jsonc_parse_content(&value, long_json, false) == JSONC_ERROR_OUT_OF_MEMORY && value == original_value; },
        "out of memory",
        "parsing must report allocation failure without changing output"
    );
    failures += check_failure(
        [&] { return jsonc_parse_content(&value, "[1,]", false) == JSONC_ERROR_OUT_OF_MEMORY && value == original_value; },
        "out of memory",
        "constructing a parse diagnostic must report allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_create_object(&object) == JSONC_ERROR_UNKNOWN_ERROR && object == original_object; },
        "unknown error",
        "object creation must translate unexpected exceptions",
        allocation_failure::unexpected
    );
    failures += check_failure(
        [&] { return jsonc_create_array(&array) == JSONC_ERROR_UNKNOWN_ERROR && array == original_array; },
        "unknown error",
        "array creation must translate unexpected exceptions",
        allocation_failure::unexpected
    );
    failures += check_failure(
        [&] {
            return jsonc_parse_content_n_strict(&value, long_json, std::strlen(long_json), false) == JSONC_ERROR_UNKNOWN_ERROR
                && value == original_value;
        },
        "unknown error",
        "parsing must translate unexpected exceptions",
        allocation_failure::unexpected
    );
    jsonc_value_t borrowed  = value;
    failures               += check_failure(
        [&] { return jsonc_object_get_or_create(&borrowed, object, long_text) == JSONC_ERROR_OUT_OF_MEMORY && borrowed == original_value; },
        "out of memory",
        "get-or-create must preserve output on allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_object_set_value_n(object, long_text, std::strlen(long_text), value) == JSONC_ERROR_OUT_OF_MEMORY; },
        "out of memory",
        "generic value setter must report allocation failure"
    );

    char buffer[]  = "unchanged";
    failures      += check_failure(
        [&] {
            size_t length = 99;
            return jsonc_value_dump(&length, value, buffer, sizeof(buffer), -1, false, false, false, true) == JSONC_ERROR_OUT_OF_MEMORY && length == 0
                && std::strcmp(buffer, "unchanged") == 0;
        },
        "out of memory",
        "serialization failure must preserve the output buffer"
    );
    failures += check_failure(
        [&] {
            size_t length = 99;
            return jsonc_value_dump(&length, value, buffer, sizeof(buffer), -1, false, false, false, true) == JSONC_ERROR_UNKNOWN_ERROR
                && length == 0;
        },
        "unknown error",
        "unexpected exceptions must be reported without crossing the C boundary",
        allocation_failure::unexpected
    );
    failures += check_failure(
        [&] { return jsonc_value_merge_patch(value, value) == JSONC_ERROR_OUT_OF_MEMORY; },
        "out of memory",
        "merge patch snapshot allocation failure must be reported"
    );
    failures += check_failure(
        [&] { return jsonc_value_deep_merge(value, value, false) == JSONC_ERROR_OUT_OF_MEMORY; },
        "out of memory",
        "deep merge snapshot allocation failure must be reported"
    );

    failures += check_failure(
        [&] { return jsonc_value_set_comments_before(value, long_text) == JSONC_ERROR_OUT_OF_MEMORY; },
        "out of memory",
        "comment mutation must report allocation failure"
    );
    (void)jsonc_value_set_comments_before(value, long_text);
    failure                       = allocation_failure::bad_alloc;
    size_t     comments_size      = 0;
    const auto comments_status    = jsonc_value_get_comments_before(&comments_size, value, buffer, sizeof(buffer));
    const bool comments_no_error  = std::strcmp(jsonc_get_last_error(), "buffer too small") == 0;
    failure                       = allocation_failure::none;
    failures                     += check(
        comments_status == JSONC_ERROR_BUFFER_TOO_SMALL && comments_size == std::strlen(long_text) && std::strcmp(buffer, "unchanged") == 0
            && comments_no_error,
        "comment retrieval must not allocate or fail"
    );
    jsonc_clear_last_error();
    failure                       = allocation_failure::bad_alloc;
    const bool missing_queries_ok = jsonc_object_get_type(object, long_text) == JSONC_VALUE_TYPE_INVALID
                                 && !jsonc_object_value_is_any_int_type(object, long_text) && !jsonc_object_value_is_any_float_type(object, long_text)
                                 && !jsonc_object_value_is_any_number_type(object, long_text) && last_error_empty();
    failure                       = allocation_failure::none;
    failures += check(missing_queries_ok && !jsonc_object_contains(object, long_text), "missing-key queries must not insert or allocate");
    const char* missing_string  = "unchanged";
    failure                     = allocation_failure::bad_alloc;
    const int missing_status    = jsonc_object_get_string(&missing_string, object, long_text);
    failure                     = allocation_failure::none;
    failures                   += check(
        missing_status == JSONC_KEY_ERROR && std::strcmp(missing_string, "unchanged") == 0,
        "missing-key string lookup must not allocate or modify output"
    );
    failures += check_failure(
        [&] { return jsonc_array_add_string(array, long_text) == JSONC_ERROR_OUT_OF_MEMORY; },
        "out of memory",
        "array mutation must report allocation failure"
    );
    jsonc_object_iterator_t failed_iterator  = nullptr;
    failures                                += check_failure(
        [&] { return jsonc_object_iterator_begin(&failed_iterator, object) == JSONC_ERROR_OUT_OF_MEMORY && failed_iterator == nullptr; },
        "out of memory",
        "iterator creation must report allocation failure"
    );
    constexpr const char* big_integer_text = "1234567890123456789012345678901234567890";
    failures += check(jsonc_array_add_any_int(array, big_integer_text) == JSONC_STATUS_OK, "big-integer test setup must succeed");
    char   numeric_buffer[128]{};
    size_t big_int_size = 0;
    jsonc_clear_last_error();
    failure                    = allocation_failure::bad_alloc;
    const int  big_int_status  = jsonc_array_get_any_int(&big_int_size, array, numeric_buffer, sizeof(numeric_buffer), 0);
    const bool big_int_ok      = big_int_status == JSONC_STATUS_OK && big_int_size == std::strlen(big_integer_text)
                              && std::strcmp(numeric_buffer, big_integer_text) == 0 && last_error_empty();
    failure                    = allocation_failure::none;
    failures                  += check(big_int_ok, "big-integer text retrieval must not allocate");

    jsonc_array_add_signed(array, INT64_MIN);
    size_t signed_size        = 0;
    failure                   = allocation_failure::bad_alloc;
    const int  signed_status  = jsonc_array_get_any_int(&signed_size, array, numeric_buffer, sizeof(numeric_buffer), 1);
    const bool signed_ok      = signed_status == JSONC_STATUS_OK && signed_size == std::strlen("-9223372036854775808")
                             && std::strcmp(numeric_buffer, "-9223372036854775808") == 0 && last_error_empty();
    failure                   = allocation_failure::none;
    failures                 += check(signed_ok, "built-in integer text retrieval must not allocate");

    constexpr const char* high_precision_text  = "1.2345678901234567890123456789";
    jsonc_value_t         high_precision_value = nullptr;
    (void)jsonc_parse_content(&high_precision_value, "[1.2345678901234567890123456789]", false);
    if (high_precision_value == nullptr) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "high-precision float setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }
    jsonc_array_t high_precision_array = nullptr;
    if (jsonc_value_as_array(&high_precision_array, high_precision_value) != JSONC_STATUS_OK || high_precision_array == nullptr) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "high-precision array setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }
    char   high_precision_output[64]{};
    size_t high_float_size = 0;
    failure                = allocation_failure::bad_alloc;
    const int high_float_status =
        jsonc_array_get_any_float(&high_float_size, high_precision_array, high_precision_output, sizeof(high_precision_output), 0);
    const bool high_float_ok  = high_float_status == JSONC_STATUS_OK && high_float_size == std::strlen(high_precision_text)
                             && std::strcmp(high_precision_output, high_precision_text) == 0 && last_error_empty();
    failure                   = allocation_failure::none;
    failures                 += check(high_float_ok, "high-precision float text retrieval must not allocate");

    char   any_number_output[64]{};
    size_t any_number_size      = 0;
    failure                     = allocation_failure::bad_alloc;
    const int any_number_status = jsonc_array_get_any_number(&any_number_size, high_precision_array, any_number_output, sizeof(any_number_output), 0);
    const bool any_number_ok    = any_number_status == JSONC_STATUS_OK && any_number_size == std::strlen(high_precision_text)
                               && std::strcmp(any_number_output, high_precision_text) == 0 && last_error_empty();
    failure                     = allocation_failure::none;
    failures += check(any_number_ok, "any-number text retrieval must not allocate");

    jsonc_array_add_float(array, 1.25);
    char   float_output[32]{};
    size_t float_size = 0;
    jsonc_clear_last_error();
    failure                 = allocation_failure::bad_alloc;
    const int  float_status = jsonc_array_get_any_float(&float_size, array, float_output, sizeof(float_output), 2);
    const bool float_ok =
        (float_status == JSONC_STATUS_OK && float_size == std::strlen("1.25") && std::strcmp(float_output, "1.25") == 0 && last_error_empty())
        || (float_status == JSONC_ERROR_OUT_OF_MEMORY && float_size == 0 && float_output[0] == '\0'
            && std::strcmp(jsonc_get_last_error(), "out of memory") == 0);
    failure   = allocation_failure::none;
    failures += check(float_ok, "built-in float text retrieval must report allocation failure");
    jsonc_clear_last_error();
    size_t    float_retry_size    = 0;
    const int float_retry_status  = jsonc_array_get_any_float(&float_retry_size, array, float_output, sizeof(float_output), 2);
    failures                     += check(
        float_retry_status == JSONC_STATUS_OK && float_retry_size == std::strlen("1.25") && std::strcmp(float_output, "1.25") == 0
            && last_error_empty(),
        "built-in float text retrieval must succeed after allocation is restored"
    );

    (void)jsonc_value_set_comments_before(value, nullptr);
    jsonc_free_value(high_precision_value);
    failures += check_value_dump_cache(value, long_json);
    jsonc_object_set_string(object, "cache", long_text);
    const std::string expected_object  = std::string("{\"cache\":") + long_json + "}";
    failures                          += check_dump_cache(
        [&](size_t* written, char* out, size_t size) { return jsonc_object_dump(written, object, out, size, -1, false, true, false, true); },
        expected_object.c_str()
    );
    jsonc_array_clear(array);
    jsonc_array_add_string(array, long_text);
    const std::string expected_array  = std::string("[") + long_json + "]";
    failures                         += check_dump_cache(
        [&](size_t* written, char* out, size_t size) { return jsonc_array_dump(written, array, out, size, -1, false, true, false, true); },
        expected_array.c_str()
    );

    jsonc_value_t other_value = nullptr;
    (void)jsonc_parse_content(&other_value, long_json, false);
    if (other_value == nullptr) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "second variant setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }
    char   output[512]{};
    size_t dump_size = 0;
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, value, output, sizeof(output), 0, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "different formatting must invalidate the cache"
    );
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, value, output, sizeof(output), -1, true, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "different ASCII escaping must invalidate the cache"
    );
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, value, output, sizeof(output), -1, false, false, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "different comment handling must invalidate the cache"
    );
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, value, output, sizeof(output), -1, false, true, true, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "different comment formatting must invalidate the cache"
    );
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] {
            return jsonc_array_dump(&dump_size, array, output, sizeof(output), -1, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "different handles must invalidate the cache"
    );
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, value, output, sizeof(output), -1, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "failed replacement must not preserve the old cache"
    );
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, other_value, output, sizeof(output), -1, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "different handles of the same kind must invalidate the cache"
    );
    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    jsonc_free_value(other_value);
    failures += check_failure(
        [&] {
            return jsonc_value_dump(&dump_size, value, output, sizeof(output), -1, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "freeing a handle must invalidate the cache"
    );

    (void)jsonc_value_dump(&dump_size, value, nullptr, 0, -1, false, true, false, true);
    bool        other_thread_ok = false;
    std::thread reader([&] {
        char   other_output[512]{};
        size_t other_size = 0;
        other_thread_ok   = jsonc_array_dump(&other_size, array, other_output, sizeof(other_output), -1, false, true, false, true) == JSONC_STATUS_OK;
    });
    reader.join();
    failure                         = allocation_failure::bad_alloc;
    const auto thread_local_status  = jsonc_value_dump(&dump_size, value, output, sizeof(output), -1, false, true, false, true);
    failure                         = allocation_failure::none;
    failures                       += check(
        other_thread_ok && thread_local_status == JSONC_STATUS_OK && dump_size == std::strlen(long_json) && std::strcmp(output, long_json) == 0,
        "another thread's dump must not replace this thread's cache"
    );

    (void)jsonc_object_dump(&dump_size, object, nullptr, 0, -1, false, true, false, true);
    std::thread updater([&] { jsonc_object_set_bool(object, "changed", true); });
    updater.join();
    failures += check_failure(
        [&] {
            return jsonc_object_dump(&dump_size, object, output, sizeof(output), -1, false, true, false, true) == JSONC_ERROR_OUT_OF_MEMORY
                && dump_size == 0;
        },
        "out of memory",
        "mutation on another thread must invalidate the cache"
    );
    failures += check(
        jsonc_object_dump(&dump_size, object, output, sizeof(output), -1, false, true, false, true) == JSONC_STATUS_OK
            && std::strstr(output, "\"changed\":true") != nullptr,
        "serialization after cross-thread mutation must use the current value"
    );

    jsonc_object_set_string(object, "bad value", nullptr);
    jsonc_object_set_bool(object, "valid key", true);
    failures += check(std::strcmp(jsonc_get_last_error(), "value must not be NULL") == 0, "successful calls must preserve the previous diagnostic");
    bool        thread_error_ok = false;
    std::thread error_thread([&] {
        jsonc_clear_last_error();
        jsonc_array_t result = array;
        thread_error_ok      = jsonc_value_as_array(&result, value) == JSONC_TYPE_ERROR && result == array
                            && std::strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is string") == 0;
    });
    error_thread.join();
    failures += check(thread_error_ok && std::strcmp(jsonc_get_last_error(), "value must not be NULL") == 0, "diagnostics must be thread-local");
    jsonc_clear_last_error();
    failures += check(last_error_empty(), "clearing the diagnostic must succeed");
    jsonc_free_value(value);
    jsonc_free_object(object);
    jsonc_free_array(array);
    return failures == 0 ? 0 : 1;
}
