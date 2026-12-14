// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include "backend_workload.hpp"
#include "benchmark_allocations.hpp"

#include <cstddef>
#include <iostream>
#include <new>

namespace {
using object_type = sculk::jsonc::ordered_json::object_type;

bool benchmark(std::size_t count, std::size_t length) {
    const auto keys     = backend_workload::make_keys(count, length, 'k');
    const auto baseline = benchmark_allocations::current_bytes();
    benchmark_allocations::reset_peak();
    std::size_t retained = 0;
    std::size_t peak     = 0;
    {
        object_type object;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded and object subscripts insert keys.
        for (std::size_t i = 0; i < keys.size(); ++i) { object[keys[i]] = static_cast<int>(i); }
        if (object.size() != count) {
            std::cerr << "memory benchmark object has incorrect size\n";
            return false;
        }
        const auto current = benchmark_allocations::current_bytes();
        const auto maximum = benchmark_allocations::peak_bytes();
        if (current < baseline || maximum < current) {
            std::cerr << "memory benchmark allocation accounting is inconsistent\n";
            return false;
        }
        retained = current - baseline;
        peak     = maximum - baseline;
    }
    if (benchmark_allocations::current_bytes() != baseline) {
        std::cerr << "memory benchmark did not release its object allocations\n";
        return false;
    }
    std::cout << length << '_' << count << ' ' << retained << ' ' << peak << ' ' << sizeof(object_type) << '\n';
    return true;
}
} // namespace

int main() {
    const auto baseline  = benchmark_allocations::current_bytes();
    void*      probe     = ::operator new(4096, std::align_val_t{64});
    const auto allocated = benchmark_allocations::current_bytes();
    ::operator delete(probe, std::align_val_t{64});
    if (allocated != baseline + 4096 || benchmark_allocations::current_bytes() != baseline) {
        std::cerr << "memory benchmark allocator tracking failed its self-test\n";
        return 1;
    }
    for (const auto key_length : backend_workload::key_lengths) {
        for (const auto key_count : backend_workload::sizes) {
            if (!benchmark(key_count, key_length)) { return 1; }
        }
    }
}
