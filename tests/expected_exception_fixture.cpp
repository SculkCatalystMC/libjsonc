// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <cstdlib>
#include <new>

namespace {
bool fail_allocation = false;
}

void* operator new(std::size_t size) {
    if (fail_allocation) { throw std::bad_alloc(); }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) { return memory; }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

bool fail_allocation_during(void (*operation)(void*), void* context) {
    struct guard {
        guard() { fail_allocation = true; }
        ~guard() { fail_allocation = false; }
    } reset;
    try {
        operation(context);
    } catch (const std::bad_alloc&) { return true; }
    return false;
}
