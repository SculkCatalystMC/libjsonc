// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0
//
// Include in exactly one translation unit of a dedicated memory benchmark.
// Counts requested bytes from replaceable global C++ new, including allocations
// before main. malloc, allocator metadata and allocations in other modules
// that do not use these replacements are not counted.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>

namespace benchmark_allocations {
namespace detail {
struct header {
    void*       raw;
    std::size_t size;
};

inline constinit std::atomic<std::size_t> current{0};
inline constinit std::atomic<std::size_t> peak{0};

inline void* allocate(std::size_t size, std::size_t alignment) noexcept {
    if (alignment < alignof(header)) { alignment = alignof(header); }
    constexpr auto max = (std::numeric_limits<std::size_t>::max)();
    if (alignment - 1 > max - sizeof(header) || size > max - sizeof(header) - (alignment - 1)) { return nullptr; }
    void* raw = std::malloc(size + sizeof(header) + alignment - 1);
    if (raw == nullptr) { return nullptr; }
    const auto start    = reinterpret_cast<std::uintptr_t>(raw) + sizeof(header);
    const auto aligned  = (start + alignment - 1) & ~(static_cast<std::uintptr_t>(alignment) - 1);
    auto*      metadata = reinterpret_cast<header*>(aligned) - 1;
    metadata->raw       = raw;
    metadata->size      = size;
    const auto now      = current.fetch_add(size, std::memory_order_relaxed) + size;
    auto       previous = peak.load(std::memory_order_relaxed);
    while (previous < now && !peak.compare_exchange_weak(previous, now, std::memory_order_relaxed)) {}
    return reinterpret_cast<void*>(aligned);
}

inline void release(void* ptr) noexcept {
    if (ptr == nullptr) { return; }
    const auto* metadata = static_cast<header*>(ptr) - 1;
    current.fetch_sub(metadata->size, std::memory_order_relaxed);
    std::free(metadata->raw);
}

inline void* allocate_or_throw(std::size_t size, std::size_t alignment) {
    for (;;) {
        if (void* ptr = allocate(size, alignment)) { return ptr; }
        const auto handler = std::get_new_handler();
        if (handler == nullptr) { throw std::bad_alloc(); }
        handler();
    }
}
} // namespace detail

// Reset only the high-water mark, never the live counter. Call with no
// concurrent allocation activity for a reproducible snapshot.
inline void reset_peak() noexcept { detail::peak.store(detail::current.load(std::memory_order_relaxed), std::memory_order_relaxed); }
[[nodiscard]] inline std::size_t current_bytes() noexcept { return detail::current.load(std::memory_order_relaxed); }
[[nodiscard]] inline std::size_t peak_bytes() noexcept { return detail::peak.load(std::memory_order_relaxed); }
} // namespace benchmark_allocations

void* operator new(std::size_t size) { return benchmark_allocations::detail::allocate_or_throw(size, alignof(std::max_align_t)); }
void* operator new[](std::size_t size) { return ::operator new(size); }
void* operator new(std::size_t size, std::align_val_t align) {
    return benchmark_allocations::detail::allocate_or_throw(size, static_cast<std::size_t>(align));
}
void* operator new[](std::size_t size, std::align_val_t align) { return ::operator new(size, align); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (...) { return nullptr; }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new[](size);
    } catch (...) { return nullptr; }
}
void* operator new(std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size, align);
    } catch (...) { return nullptr; }
}
void* operator new[](std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept {
    try {
        return ::operator new[](size, align);
    } catch (...) { return nullptr; }
}
void operator delete(void* ptr) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete[](void* ptr) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete(void* ptr, std::align_val_t) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete[](void* ptr, std::align_val_t) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete(void* ptr, std::size_t, std::align_val_t) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete[](void* ptr, std::size_t, std::align_val_t) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete(void* ptr, const std::nothrow_t&) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete[](void* ptr, const std::nothrow_t&) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete(void* ptr, std::align_val_t, const std::nothrow_t&) noexcept { benchmark_allocations::detail::release(ptr); }
void operator delete[](void* ptr, std::align_val_t, const std::nothrow_t&) noexcept { benchmark_allocations::detail::release(ptr); }
