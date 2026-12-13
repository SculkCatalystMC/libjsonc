// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/cjsonc/libjsonc.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>
#include <thread>

namespace {
enum class allocation_failure { none, bad_alloc, unexpected };
allocation_failure failure = allocation_failure::none;

struct unexpected_exception : std::exception {};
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
    if (!condition) { std::fprintf(stderr, "%s\n", message); }
    return condition ? 0 : 1;
}

template <typename F>
int check_failure(F operation, const char* expected_error, const char* message, allocation_failure mode = allocation_failure::bad_alloc) {
    jsonc_clear_last_error();
    failure               = mode;
    const bool result     = operation();
    const bool diagnostic = std::strcmp(jsonc_get_last_error(), expected_error) == 0;
    jsonc_clear_last_error();
    const bool cleared = jsonc_get_last_error()[0] == '\0';
    failure            = allocation_failure::none;
    return check(result && diagnostic && cleared, message);
}

template <typename F>
int check_dump_cache(F dump, const char* expected) {
    int        failures = 0;
    char       buffer[512]{};
    char       short_buffer[2]{};
    const auto expected_size = std::strlen(expected);
    jsonc_clear_dump_cache();
    jsonc_clear_last_error();
    failures                  += check(dump(nullptr, 0) == expected_size, "size query must succeed");
    failure                    = allocation_failure::bad_alloc;
    const auto truncated_size  = dump(short_buffer, sizeof(short_buffer));
    const auto full_size       = dump(buffer, sizeof(buffer));
    const bool no_error        = jsonc_get_last_error()[0] == '\0';
    failure                    = allocation_failure::none;
    failures +=
        check(truncated_size == expected_size && short_buffer[0] == expected[0] && short_buffer[1] == '\0', "cached short write must truncate");
    failures +=
        check(full_size == expected_size && std::strcmp(buffer, expected) == 0 && no_error, "cached retry must not allocate or serialize again");
    failures += check_failure([&] { return dump(buffer, sizeof(buffer)) == SIZE_MAX; }, "out of memory", "complete write must release the cache");

    failures              += check(dump(short_buffer, sizeof(short_buffer)) == expected_size, "short initial write must succeed");
    failure                = allocation_failure::bad_alloc;
    const auto retry_size  = dump(buffer, sizeof(buffer));
    failure                = allocation_failure::none;
    failures += check(retry_size == expected_size && std::strcmp(buffer, expected) == 0, "short initial write must retain a reusable result");

    failures += check(dump(nullptr, 0) == expected_size, "second size query must succeed");
    jsonc_clear_dump_cache();
    failures +=
        check_failure([&] { return dump(buffer, sizeof(buffer)) == SIZE_MAX; }, "out of memory", "explicit cache clear must force serialization");
    return failures;
}
} // namespace

int main() {
    failure = allocation_failure::bad_alloc;
    jsonc_clear_last_error();
    const bool diagnostic_initialized = jsonc_get_last_error()[0] == '\0';
    failure                           = allocation_failure::none;
    int failures                      = check(diagnostic_initialized, "diagnostic initialization must not allocate");

    const char*     long_text = "this text is deliberately longer than the small-string optimization and requires a memory allocation";
    const char*     long_json = "\"this text is deliberately longer than the small-string optimization and requires a memory allocation\"";
    jsonc_variant_t value     = jsonc_parse_content(long_json, false);
    jsonc_object_t  object    = jsonc_create_object();
    jsonc_array_t   array     = jsonc_create_array();
    if (value == nullptr || object == nullptr || array == nullptr) {
        std::fprintf(stderr, "test setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }

    failures += check_failure([&] { return jsonc_create_object() == nullptr; }, "out of memory", "object creation must report allocation failure");
    failures += check_failure([&] { return jsonc_create_array() == nullptr; }, "out of memory", "array creation must report allocation failure");
    failures +=
        check_failure([&] { return jsonc_parse_content(long_json, false) == nullptr; }, "out of memory", "parsing must report allocation failure");
    failures += check_failure(
        [&] { return jsonc_parse_content("[1,]", false) == nullptr; },
        "out of memory",
        "constructing a parse diagnostic must report allocation failure"
    );

    char buffer[]  = "unchanged";
    failures      += check_failure(
        [&] {
            return jsonc_variant_dump(value, buffer, sizeof(buffer), -1, false, false, false, true) == SIZE_MAX
                && std::strcmp(buffer, "unchanged") == 0;
        },
        "out of memory",
        "serialization failure must preserve the output buffer"
    );
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, buffer, sizeof(buffer), -1, false, false, false, true) == SIZE_MAX; },
        "unexpected C++ exception",
        "unexpected exceptions must be reported without crossing the C boundary",
        allocation_failure::unexpected
    );
    failures += check_failure(
        [&] { return !jsonc_variant_merge_patch(value, value); },
        "out of memory",
        "merge patch snapshot allocation failure must be reported"
    );
    failures += check_failure(
        [&] { return !jsonc_variant_deep_merge(value, value, false); },
        "out of memory",
        "deep merge snapshot allocation failure must be reported"
    );

    failures += check_failure(
        [&] {
            jsonc_variant_set_comments_before(value, long_text);
            return true;
        },
        "out of memory",
        "comment mutation must report allocation failure"
    );
    jsonc_variant_set_comments_before(value, long_text);
    failure                       = allocation_failure::bad_alloc;
    const auto comments_size      = jsonc_variant_get_comments_before(value, buffer, sizeof(buffer));
    const bool comments_no_error  = jsonc_get_last_error()[0] == '\0';
    failure                       = allocation_failure::none;
    failures                     += check(
        comments_size == std::strlen(long_text) && std::strncmp(buffer, long_text, sizeof(buffer) - 1) == 0 && buffer[sizeof(buffer) - 1] == '\0'
            && comments_no_error,
        "comment retrieval must not allocate or fail"
    );
    failures += check_failure(
        [&] { return jsonc_object_get_type(object, long_text) == JSONC_VALUE_TYPE_INVALID; },
        "out of memory",
        "missing-key lookup must report allocation failure"
    );
    failures += check_failure(
        [&] { return !jsonc_object_value_is_any_int_type(object, long_text); },
        "out of memory",
        "missing-key predicate must report allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_object_get_string(object, long_text) == nullptr; },
        "out of memory",
        "missing-key string lookup must report allocation failure"
    );
    failures += check_failure(
        [&] {
            jsonc_array_add_string(array, long_text);
            return true;
        },
        "out of memory",
        "array mutation must report allocation failure"
    );
    failures += check_failure(
        [&] { return jsonc_object_iterator_begin(object) == nullptr; },
        "out of memory",
        "iterator creation must report allocation failure"
    );
    constexpr const char* big_integer_text  = "1234567890123456789012345678901234567890";
    failures                               += check(jsonc_array_add_any_int(array, big_integer_text), "big-integer test setup must succeed");
    failure                                 = allocation_failure::bad_alloc;
    const auto big_int_size                 = jsonc_array_get_any_int(array, buffer, sizeof(buffer), 0);
    const bool big_int_ok  = big_int_size == std::strlen(big_integer_text) && std::strncmp(buffer, big_integer_text, sizeof(buffer) - 1) == 0
                          && buffer[sizeof(buffer) - 1] == '\0' && jsonc_get_last_error()[0] == '\0';
    failure                = allocation_failure::none;
    failures              += check(big_int_ok, "big-integer text retrieval must not allocate");

    jsonc_array_add_signed(array, INT64_MIN);
    failure                = allocation_failure::bad_alloc;
    const auto signed_size = jsonc_array_get_any_int(array, buffer, sizeof(buffer), 1);
    const bool signed_ok = signed_size == std::strlen("-9223372036854775808") && std::strncmp(buffer, "-9223372036854775808", sizeof(buffer) - 1) == 0
                        && buffer[sizeof(buffer) - 1] == '\0' && jsonc_get_last_error()[0] == '\0';
    failure              = allocation_failure::none;
    failures += check(signed_ok, "built-in integer text retrieval must not allocate");

    constexpr const char* high_precision_text  = "1.2345678901234567890123456789";
    jsonc_variant_t       high_precision_value = jsonc_parse_content("[1.2345678901234567890123456789]", false);
    if (high_precision_value == nullptr) {
        std::fprintf(stderr, "high-precision float setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }
    jsonc_array_t high_precision_array = jsonc_variant_as_array(high_precision_value);
    char          high_precision_output[64]{};
    failure                     = allocation_failure::bad_alloc;
    const auto high_float_size  = jsonc_array_get_any_float(high_precision_array, high_precision_output, sizeof(high_precision_output), 0);
    const bool high_float_ok    = high_float_size == std::strlen(high_precision_text) && std::strcmp(high_precision_output, high_precision_text) == 0
                               && jsonc_get_last_error()[0] == '\0';
    failure                     = allocation_failure::none;
    failures                   += check(high_float_ok, "high-precision float text retrieval must not allocate");

    char any_number_output[64]{};
    failure                     = allocation_failure::bad_alloc;
    const auto any_number_size  = jsonc_array_get_any_number(high_precision_array, any_number_output, sizeof(any_number_output), 0);
    const bool any_number_ok    = any_number_size == std::strlen(high_precision_text) && std::strcmp(any_number_output, high_precision_text) == 0
                               && jsonc_get_last_error()[0] == '\0';
    failure                     = allocation_failure::none;
    failures                   += check(any_number_ok, "any-number text retrieval must not allocate");

    jsonc_array_add_float(array, 1.25L);
    char float_output[32]{};
    jsonc_clear_last_error();
    failure                = allocation_failure::bad_alloc;
    const auto float_size  = jsonc_array_get_any_float(array, float_output, sizeof(float_output), 2);
    const bool float_ok    = (float_size == std::strlen("1.25") && std::strcmp(float_output, "1.25") == 0 && jsonc_get_last_error()[0] == '\0')
                          || (float_size == SIZE_MAX && float_output[0] == '\0' && std::strcmp(jsonc_get_last_error(), "out of memory") == 0);
    failure                = allocation_failure::none;
    failures              += check(float_ok, "built-in float text retrieval must report allocation failure");
    jsonc_clear_last_error();
    const auto float_retry_size  = jsonc_array_get_any_float(array, float_output, sizeof(float_output), 2);
    failures                    += check(
        float_retry_size == std::strlen("1.25") && std::strcmp(float_output, "1.25") == 0 && jsonc_get_last_error()[0] == '\0',
        "built-in float text retrieval must succeed after allocation is restored"
    );

    jsonc_variant_set_comments_before(value, nullptr);
    jsonc_free_type_variant(high_precision_value);
    failures +=
        check_dump_cache([&](char* out, size_t size) { return jsonc_variant_dump(value, out, size, -1, false, true, false, true); }, long_json);
    jsonc_object_set_string(object, "cache", long_text);
    char expected_object[256]{};
    std::snprintf(expected_object, sizeof(expected_object), "{\"cache\":%s}", long_json);
    failures +=
        check_dump_cache([&](char* out, size_t size) { return jsonc_object_dump(object, out, size, -1, false, true, false, true); }, expected_object);
    jsonc_array_clear(array);
    jsonc_array_add_string(array, long_text);
    char expected_array[256]{};
    std::snprintf(expected_array, sizeof(expected_array), "[%s]", long_json);
    failures +=
        check_dump_cache([&](char* out, size_t size) { return jsonc_array_dump(array, out, size, -1, false, true, false, true); }, expected_array);

    jsonc_variant_t other_value = jsonc_parse_content(long_json, false);
    if (other_value == nullptr) {
        std::fprintf(stderr, "second variant setup failed: %s\n", jsonc_get_last_error());
        return 1;
    }
    char output[512]{};
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, output, sizeof(output), 0, false, true, false, true) == SIZE_MAX; },
        "out of memory",
        "different formatting must invalidate the cache"
    );
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, output, sizeof(output), -1, true, true, false, true) == SIZE_MAX; },
        "out of memory",
        "different ASCII escaping must invalidate the cache"
    );
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, output, sizeof(output), -1, false, false, false, true) == SIZE_MAX; },
        "out of memory",
        "different comment handling must invalidate the cache"
    );
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, output, sizeof(output), -1, false, true, true, true) == SIZE_MAX; },
        "out of memory",
        "different comment formatting must invalidate the cache"
    );
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] { return jsonc_array_dump(array, output, sizeof(output), -1, false, true, false, true) == SIZE_MAX; },
        "out of memory",
        "different handles must invalidate the cache"
    );
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, output, sizeof(output), -1, false, true, false, true) == SIZE_MAX; },
        "out of memory",
        "failed replacement must not preserve the old cache"
    );
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    failures += check_failure(
        [&] { return jsonc_variant_dump(other_value, output, sizeof(output), -1, false, true, false, true) == SIZE_MAX; },
        "out of memory",
        "different handles of the same kind must invalidate the cache"
    );
    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    jsonc_free_type_variant(other_value);
    failures += check_failure(
        [&] { return jsonc_variant_dump(value, output, sizeof(output), -1, false, true, false, true) == SIZE_MAX; },
        "out of memory",
        "freeing a handle must invalidate the cache"
    );

    jsonc_variant_dump(value, nullptr, 0, -1, false, true, false, true);
    bool        other_thread_ok = false;
    std::thread reader([&] {
        char other_output[512]{};
        other_thread_ok = jsonc_array_dump(array, other_output, sizeof(other_output), -1, false, true, false, true) != SIZE_MAX;
    });
    reader.join();
    failure                       = allocation_failure::bad_alloc;
    const auto thread_local_size  = jsonc_variant_dump(value, output, sizeof(output), -1, false, true, false, true);
    failure                       = allocation_failure::none;
    failures                     += check(
        other_thread_ok && thread_local_size == std::strlen(long_json) && std::strcmp(output, long_json) == 0,
        "another thread's dump must not replace this thread's cache"
    );

    jsonc_object_dump(object, nullptr, 0, -1, false, true, false, true);
    std::thread updater([&] { jsonc_object_set_bool(object, "changed", true); });
    updater.join();
    failures += check_failure(
        [&] { return jsonc_object_dump(object, output, sizeof(output), -1, false, true, false, true) == SIZE_MAX; },
        "out of memory",
        "mutation on another thread must invalidate the cache"
    );
    failures += check(
        jsonc_object_dump(object, output, sizeof(output), -1, false, true, false, true) != SIZE_MAX
            && std::strstr(output, "\"changed\":true") != nullptr,
        "serialization after cross-thread mutation must use the current value"
    );

    jsonc_object_set_string(object, "bad value", nullptr);
    jsonc_object_set_bool(object, "valid key", true);
    failures += check(std::strcmp(jsonc_get_last_error(), "value must not be NULL") == 0, "successful calls must preserve the previous diagnostic");
    bool        thread_error_ok = false;
    std::thread error_thread([&] {
        jsonc_clear_last_error();
        thread_error_ok = jsonc_variant_as_array(value) == nullptr
                       && std::strcmp(jsonc_get_last_error(), "as<T>() exact access: expected array; actual type is string") == 0;
    });
    error_thread.join();
    failures += check(thread_error_ok && std::strcmp(jsonc_get_last_error(), "value must not be NULL") == 0, "diagnostics must be thread-local");
    jsonc_clear_last_error();
    failures += check(jsonc_get_last_error()[0] == '\0', "clearing the diagnostic must succeed");
    jsonc_free_type_variant(value);
    jsonc_free_object(object);
    jsonc_free_array(array);
    return failures == 0 ? 0 : 1;
}
