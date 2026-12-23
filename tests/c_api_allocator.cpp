// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include "../src/capi/c_allocator.hpp"
#include <sculk/cjsonc/libjsonc.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <thread>

namespace {
std::atomic<std::size_t> attempts{0};
std::atomic<std::size_t> outstanding{0};
std::atomic<std::size_t> fail_at{(std::numeric_limits<std::size_t>::max)()};
int                      failures = 0;

void* JSONC_CALL allocate(std::size_t size) {
    if (attempts.fetch_add(1, std::memory_order_relaxed) >= fail_at.load(std::memory_order_relaxed)) { return nullptr; }
    void* pointer = std::malloc(size);
    if (pointer != nullptr) { outstanding.fetch_add(1, std::memory_order_relaxed); }
    return pointer;
}

void JSONC_CALL deallocate(void* pointer) {
    if (pointer != nullptr) { outstanding.fetch_sub(1, std::memory_order_relaxed); }
    std::free(pointer);
}

void check(bool condition, const char* message) {
    if (!condition) {
        // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure counter reports the result.
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}

constexpr const char* document =
    R"jsonc(/* header */ {"long object key for allocated storage": ["long string value requiring allocated storage", {"nested": 123}]})jsonc";

int default_mode() {
    jsonc_value_t value = nullptr;
    check(jsonc_create_value(&value) == JSONC_STATUS_OK, "default allocator creates a value");
    check(jsonc_set_allocator(allocate, deallocate) == JSONC_ERROR_INVALID_STATE, "default allocator is locked on first allocation");
    check(std::strstr(jsonc_get_last_error(), "already") != nullptr, "late initialization reports its reason");
    jsonc_free_value(value);
    return failures == 0 ? 0 : 1;
}

int race_mode() {
    std::atomic<bool> start{false};
    int               set_status    = JSONC_ERROR_UNKNOWN_ERROR;
    int               create_status = JSONC_ERROR_UNKNOWN_ERROR;
    jsonc_value_t     value         = nullptr;
    std::thread       setter([&] {
        while (!start.load(std::memory_order_acquire)) {}
        set_status = jsonc_set_allocator(allocate, deallocate);
    });
    std::thread       creator([&] {
        while (!start.load(std::memory_order_acquire)) {}
        create_status = jsonc_create_value(&value);
    });
    start.store(true, std::memory_order_release);
    setter.join();
    creator.join();
    check(create_status == JSONC_STATUS_OK && value != nullptr, "allocation succeeds during initialization race");
    check(set_status == JSONC_STATUS_OK || set_status == JSONC_ERROR_INVALID_STATE, "initialization race has a single winner");
    check((attempts.load() != 0) == (set_status == JSONC_STATUS_OK), "allocation uses the winning configuration");
    jsonc_free_value(value);
    check(outstanding == 0, "initialization race releases the winning allocator's memory");
    return failures == 0 ? 0 : 1;
}

int custom_mode() {
    void* aligned = jsonc_c_allocator_detail::allocate(37, 256, allocate, deallocate);
    check(reinterpret_cast<std::uintptr_t>(aligned) % 256 == 0, "over-aligned storage has the requested alignment");
    jsonc_c_allocator_detail::deallocate(aligned, 256, deallocate);
    check(outstanding == 0, "over-aligned storage releases the original allocation");
    const auto before_overflow = attempts.load();
    try {
        (void)jsonc_c_allocator_detail::allocate((std::numeric_limits<std::size_t>::max)(), 256, allocate, deallocate);
        check(false, "over-aligned size overflow must fail");
    } catch (const std::bad_alloc&) {}
    check(attempts == before_overflow, "overflow is rejected before calling the allocator");

    check(jsonc_set_allocator(nullptr, deallocate) == JSONC_ERROR_INVALID_ARGUMENT, "missing allocate callback is rejected");
    check(jsonc_set_allocator(allocate, nullptr) == JSONC_ERROR_INVALID_ARGUMENT, "missing deallocate callback is rejected");
    check(std::strstr(jsonc_get_last_error(), "NULL") != nullptr, "invalid callbacks report their reason");

    std::atomic<bool>          start{false};
    std::atomic<int>           selected{0};
    std::atomic<int>           rejected{0};
    std::array<std::thread, 8> threads;
    for (auto& thread : threads) {
        thread = std::thread([&] {
            while (!start.load(std::memory_order_acquire)) {}
            const int status = jsonc_set_allocator(allocate, deallocate);
            if (status == JSONC_STATUS_OK) { ++selected; }
            if (status == JSONC_ERROR_INVALID_STATE) { ++rejected; }
        });
    }
    start.store(true, std::memory_order_release);
    for (auto& thread : threads) { thread.join(); }
    check(selected == 1 && rejected == 7, "concurrent initialization selects exactly one allocator");

    jsonc_value_t value = nullptr;
    check(jsonc_parse_content_strict(&value, document, false) == JSONC_STATUS_OK, "custom allocator parses a document");
    check(value != nullptr && outstanding > 0, "document storage uses the custom allocator");
    if (value == nullptr) { return 1; }

    check(jsonc_value_set_comments_before(value, "first line\nsecond line") == JSONC_STATUS_OK, "comment storage uses the custom allocator");
    jsonc_value_t clone = nullptr;
    check(jsonc_value_clone(&clone, value) == JSONC_STATUS_OK, "custom allocator clones values");
    jsonc_object_t object = nullptr;
    check(jsonc_value_as_object(&object, value) == JSONC_STATUS_OK, "object view is available");
    jsonc_object_iterator_t iterator = nullptr;
    check(jsonc_object_iterator_begin(&iterator, object) == JSONC_STATUS_OK, "iterator uses the custom allocator");
    jsonc_object_iterator_free(iterator);

    std::size_t length = 0;
    check(
        jsonc_value_dump(&length, value, nullptr, 0, 2, false, false, false, true) == JSONC_STATUS_OK && length > 0,
        "serialization cache uses the custom allocator"
    );
    jsonc_free_value(clone);
    jsonc_clear_dump_cache();
    const auto live_tree       = outstanding.load();
    bool       clone_succeeded = false;
    for (std::size_t limit = 0; limit < 1024 && !clone_succeeded; ++limit) {
        attempts.store(0);
        fail_at.store(limit);
        clone            = nullptr;
        const int status = jsonc_value_clone(&clone, value);
        fail_at.store((std::numeric_limits<std::size_t>::max)());
        if (status == JSONC_ERROR_OUT_OF_MEMORY) {
            check(
                clone == nullptr && std::strcmp(jsonc_get_last_error(), "out of memory") == 0,
                "clone allocation failure preserves output and reports the error"
            );
        } else {
            check(status == JSONC_STATUS_OK, "clone failure injection returns only out-of-memory or success");
            clone_succeeded = status == JSONC_STATUS_OK;
        }
        jsonc_free_value(clone);
        check(outstanding == live_tree, "failed or successful clone releases its allocations");
    }
    check(clone_succeeded, "clone failure injection eventually succeeds");
    jsonc_free_value(value);
    jsonc_clear_dump_cache();
    check(outstanding == 0, "handles, iterators and dump cache release all custom allocations");

    bool saw_failure = false;
    bool saw_success = false;
    for (std::size_t limit = 0; limit < 1024 && !saw_success; ++limit) {
        attempts.store(0);
        fail_at.store(limit);
        jsonc_value_t parsed = nullptr;
        const int     status = jsonc_parse_content_strict(&parsed, document, false);
        fail_at.store((std::numeric_limits<std::size_t>::max)());
        if (status == JSONC_ERROR_OUT_OF_MEMORY) {
            saw_failure = true;
            check(
                parsed == nullptr && std::strcmp(jsonc_get_last_error(), "out of memory") == 0,
                "allocation failure preserves output and reports the existing error"
            );
        } else {
            check(status == JSONC_STATUS_OK, "parse failure injection returns only out-of-memory or success");
            saw_success = status == JSONC_STATUS_OK;
        }
        jsonc_free_value(parsed);
        jsonc_clear_dump_cache();
        check(outstanding == 0, "failed parse releases every custom allocation");
    }
    check(saw_failure && saw_success, "failure injection covers every parse allocation until success");

    std::thread cache_thread([] {
        jsonc_value_t local = nullptr;
        if (jsonc_parse_content_strict(&local, document, false) != JSONC_STATUS_OK) { std::abort(); }
        std::size_t size = 0;
        if (jsonc_value_dump(&size, local, nullptr, 0, 2, false, false, false, true) != JSONC_STATUS_OK) { std::abort(); }
        jsonc_free_value(local);
    });
    cache_thread.join();
    check(outstanding == 0, "thread-exit cache destruction releases custom allocations");
    return failures == 0 ? 0 : 1;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): argc confirms argv[1] is present.
        const char* const mode = argv[1];
        if (std::strcmp(mode, "default") == 0) { return default_mode(); }
        if (std::strcmp(mode, "race") == 0) { return race_mode(); }
    }
    return custom_mode();
}
