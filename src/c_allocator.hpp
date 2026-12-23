// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <sculk/cjsonc/libjsonc.h>

#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <new>

namespace jsonc_c_allocator_detail {

inline void* allocate(std::size_t bytes, std::size_t alignment, jsonc_allocate_fn callback, jsonc_deallocate_fn release) {
    if (alignment <= alignof(std::max_align_t)) {
        if (void* pointer = callback(bytes)) { return pointer; }
    } else {
        const auto maximum = (std::numeric_limits<std::size_t>::max)();
        if (alignment - 1 > maximum - sizeof(void*)) { throw std::bad_alloc(); }
        const auto overhead = alignment - 1 + sizeof(void*);
        if (bytes > maximum - overhead) { throw std::bad_alloc(); }
        void* raw = callback(bytes + overhead);
        if (raw != nullptr) {
            void*       aligned = static_cast<char*>(raw) + sizeof(void*);
            std::size_t space   = bytes + alignment - 1;
            if (std::align(alignment, bytes, aligned, space) == nullptr) {
                release(raw);
                throw std::bad_alloc();
            }
            std::memcpy(static_cast<char*>(aligned) - sizeof(void*), &raw, sizeof(raw));
            return aligned;
        }
    }
    throw std::bad_alloc();
}

inline void deallocate(void* pointer, std::size_t alignment, jsonc_deallocate_fn callback) noexcept {
    if (pointer == nullptr) { return; }
    void* raw = pointer;
    if (alignment > alignof(std::max_align_t)) { std::memcpy(&raw, static_cast<char*>(pointer) - sizeof(void*), sizeof(raw)); }
    callback(raw);
}

} // namespace jsonc_c_allocator_detail
