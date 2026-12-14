// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include "backend_workload.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
using json                                 = sculk::jsonc::ordered_json;
using object_type                          = json::object_type;
constexpr std::size_t document_repetitions = 16;
std::uint64_t         checksum             = 0;

template <typename Setup, typename Run>
void measure(const std::string& name, std::size_t operations, Setup setup, Run run) {
    std::array<std::uint64_t, 7> samples{};
    for (std::size_t sample = 0; sample <= samples.size(); ++sample) {
        auto       state  = setup();
        const auto start  = std::chrono::steady_clock::now();
        const auto value  = run(state);
        const auto stop   = std::chrono::steady_clock::now();
        checksum         += value;
        if (sample != 0) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): sample is in [1, samples.size()].
            samples[sample - 1] = static_cast<std::uint64_t>(elapsed) * 1000U / operations;
        }
    }
    std::sort(samples.begin(), samples.end());
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): samples has seven entries.
    std::cout << name << ' ' << samples[samples.size() / 2] << '\n';
}

void benchmark(std::size_t key_count, std::size_t key_length) {
    const auto keys         = backend_workload::make_keys(key_count, key_length, 'k');
    const auto missing_keys = backend_workload::make_keys(key_count, key_length, 'm');

    const auto prefix      = std::to_string(key_length) + "_" + std::to_string(key_count) + "_";
    const auto batch_size  = std::clamp(std::size_t{16384} / key_count, std::size_t{8}, std::size_t{256});
    const auto repetitions = std::max(std::size_t{64}, std::size_t{32768} / key_count);
    auto       filled      = [&keys]() {
        object_type object;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded and object subscripts insert keys.
        for (std::size_t i = 0; i < keys.size(); ++i) { object[keys[i]] = static_cast<int>(i); }
        return object;
    };
    const auto empty_batch  = [batch_size]() { return std::vector<object_type>(batch_size); };
    const auto filled_batch = [&filled, batch_size]() {
        std::vector<object_type> batch;
        batch.reserve(batch_size);
        for (std::size_t i = 0; i < batch_size; ++i) { batch.push_back(filled()); }
        return batch;
    };

    measure(prefix + "insert", key_count * batch_size, empty_batch, [&keys](std::vector<object_type>& batch) {
        std::uint64_t inserted = 0;
        for (auto& object : batch) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded and object subscripts insert keys.
            for (std::size_t i = 0; i < keys.size(); ++i) { object[keys[i]] = static_cast<int>(i); }
            inserted += object.size();
        }
        return inserted;
    });
    measure(prefix + "lookup", key_count * repetitions, filled, [&keys, key_count, repetitions](object_type& object) {
        std::uint64_t found = 0;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): keys has key_count entries and key_count is nonzero.
        for (std::size_t i = 0; i < key_count * repetitions; ++i) { found += object.contains(keys[(i * 181U) % key_count]); }
        return found;
    });
    measure(prefix + "lookup_miss", key_count * repetitions, filled, [&missing_keys, key_count, repetitions](object_type& object) {
        std::uint64_t found = 0;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): missing_keys has key_count entries and key_count is nonzero.
        for (std::size_t i = 0; i < key_count * repetitions; ++i) { found += object.contains(missing_keys[(i * 181U) % key_count]); }
        return found;
    });
    measure(prefix + "update", key_count * repetitions, filled, [&keys, key_count, repetitions](object_type& object) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): the modulo bounds the key and object subscript inserts keys.
        for (std::size_t i = 0; i < key_count * repetitions; ++i) { object[keys[(i * 181U) % key_count]] = static_cast<int>(i); }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): object-key subscript inserts absent keys.
        return object.size() + static_cast<std::uint64_t>(static_cast<int>(object[keys.back()]));
    });
    measure(prefix + "erase_front", key_count * batch_size, filled_batch, [&keys](std::vector<object_type>& batch) {
        std::uint64_t removed = 0;
        for (auto& object : batch) {
            for (const auto& key : keys) { removed += object.erase(key); }
        }
        return removed;
    });
    measure(prefix + "erase_random", key_count * batch_size, filled_batch, [&keys, key_count](std::vector<object_type>& batch) {
        std::uint64_t removed = 0;
        for (auto& object : batch) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): keys has key_count entries and key_count is nonzero.
            for (std::size_t i = 0; i < key_count; ++i) { removed += object.erase(keys[(i * 181U) % key_count]); }
        }
        return removed;
    });
    measure(prefix + "iterate", key_count * repetitions, filled, [repetitions](object_type& object) {
        std::uint64_t total = 0;
        for (std::size_t i = 0; i < repetitions; ++i) {
            std::atomic_signal_fence(std::memory_order_seq_cst);
            for (const auto& [key, value] : object) { total += key.size() + static_cast<unsigned>(value.type()); }
        }
        return total;
    });

    const json        source       = filled();
    const std::string text         = source.dump(-1);
    const auto        source_setup = [&source]() { return json(source); };
    measure(prefix + "serialize", document_repetitions, source_setup, [](const json& value) {
        std::uint64_t total = 0;
        for (std::size_t i = 0; i < document_repetitions; ++i) { total += value.dump(-1).size(); }
        return total;
    });
    measure(
        prefix + "parse",
        document_repetitions,
        [&text]() { return std::string(text); },
        [](const std::string& input) {
            std::uint64_t total = 0;
            for (std::size_t i = 0; i < document_repetitions; ++i) {
                auto value = json::parse(input);
#ifdef JSONC_NO_EXCEPTION
                if (!value) {
                    std::cerr << "benchmark input failed to parse\n";
                    std::exit(EXIT_FAILURE);
                }
                total += value->size();
#else
                total += value.size();
#endif
            }
            return total;
        }
    );
}

template <typename Object>
void benchmark_positions(std::size_t key_count, std::size_t key_length, const char* ordering, bool sorted) {
    auto   keys = backend_workload::make_keys(key_count, key_length, 'k');
    Object source;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded and object subscripts insert keys.
    for (std::size_t i = 0; i < keys.size(); ++i) { source[keys[i]] = static_cast<int>(i); }
    if (sorted) { std::sort(keys.begin(), keys.end()); }
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): keys has key_count entries and key_count is nonzero.
    const std::array<std::string, 3> inserted = {std::string("!"), keys[key_count / 2] + "!", std::string("z")};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): keys has key_count entries and key_count is nonzero.
    const std::array<std::string, 3>     erased     = {keys.front(), keys[key_count / 2], keys.back()};
    constexpr std::array<const char*, 3> positions  = {"front", "middle", "back"};
    constexpr std::size_t                batch_size = 64;

    for (const bool reserved : {false, true}) {
        const auto setup = [&source, key_count, reserved]() {
            std::vector<Object> batch(batch_size, source);
            if (reserved) {
                for (auto& object : batch) { object.reserve(key_count + 1); }
            }
            return batch;
        };
        const auto prefix = std::string("position_") + ordering + "_" + std::to_string(key_length) + "_" + std::to_string(key_count)
                          + (reserved ? "_reserved_" : "_copy_");
        for (std::size_t i = 0; i < positions.size(); ++i) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded by the three-entry positions array.
            measure(prefix + "insert_" + positions[i], batch_size, setup, [&inserted, i](std::vector<Object>& batch) {
                std::uint64_t total = 0;
                for (auto& object : batch) {
                    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded by the equal-sized positions array.
                    object[inserted[i]]  = 1;
                    total               += object.size();
                }
                return total;
            });
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded by the three-entry positions array.
            measure(prefix + "erase_" + positions[i], batch_size, setup, [&erased, i](std::vector<Object>& batch) {
                std::uint64_t total = 0;
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): i is bounded by the equal-sized positions array.
                for (auto& object : batch) { total += object.erase(erased[i]); }
                return total;
            });
        }
    }
}
} // namespace

int main() {
    for (const auto key_length : backend_workload::key_lengths) {
        for (const auto key_count : backend_workload::sizes) { benchmark(key_count, key_length); }
    }
    for (const auto key_length : backend_workload::key_lengths) {
        for (const auto key_count : {std::size_t{512}, std::size_t{2048}}) {
            benchmark_positions<sculk::jsonc::json::object_type>(key_count, key_length, "sorted", true);
            benchmark_positions<sculk::jsonc::sorted_node_json::object_type>(key_count, key_length, "node", true);
            benchmark_positions<object_type>(key_count, key_length, "ordered", false);
        }
    }
    std::cout << "checksum " << checksum << '\n';
}
