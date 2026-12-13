// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#ifdef JSONC_COMPARISON_MEMORY
#include "benchmark_allocations.hpp"
#endif

#include <nlohmann/json.hpp>
#include <sculk/jsonc/libjsonc.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using project_json   = sculk::jsonc::ordered_json;
using reference_json = nlohmann::ordered_json;
template <typename Json>
constexpr bool is_project =
    std::is_same_v<Json, project_json> || std::is_same_v<Json, sculk::jsonc::json> || std::is_same_v<Json, sculk::jsonc::sorted_node_json>;
std::uint64_t checksum = 0;

[[noreturn]] void fail(const char* message) {
    std::cerr << message << '\n';
    std::exit(EXIT_FAILURE);
}

#ifdef JSONC_COMPARISON_MEMORY
void validate_allocations() {
    const auto baseline   = benchmark_allocations::current_bytes();
    void*      persistent = ::operator new(17);
    benchmark_allocations::reset_peak();
    void* aligned = ::operator new[](29, std::align_val_t{64}, std::nothrow);
    if (aligned == nullptr || reinterpret_cast<std::uintptr_t>(aligned) % 64 != 0 || benchmark_allocations::current_bytes() != baseline + 46
        || benchmark_allocations::peak_bytes() != baseline + 46) {
        fail("allocation tracker failed");
    }
    ::operator delete[](aligned, std::size_t{29}, std::align_val_t{64});
    ::operator delete(persistent, std::size_t{17});
    if (benchmark_allocations::current_bytes() != baseline || benchmark_allocations::peak_bytes() != baseline + 46) {
        fail("allocation tracker release or peak failed");
    }
}
#endif

template <typename Json>
Json parse(const std::string& text) {
    if constexpr (is_project<Json>) {
#ifdef JSONC_NO_EXCEPTION
        auto result = Json::parse(text, false, false, false);
        if (!result) { fail("project parse failed"); }
        return std::move(*result);
#else
        return Json::parse(text, false, false, false);
#endif
    } else {
        return Json::parse(text);
    }
}

template <typename Json>
void set(Json& object, const std::string& key, std::int64_t number) {
#ifdef JSONC_USE_EXPECTED
    if constexpr (is_project<Json>) {
        auto result = object[key];
        if (!result) { fail("project assignment failed"); }
        result->get() = number;
    } else {
        object[key] = number;
    }
#else
    object[key] = number;
#endif
}

template <typename Json>
Json construct(const std::vector<std::string>& keys) {
    Json object = Json::object();
    for (std::size_t i = 0; i < keys.size(); ++i) { set(object, keys[i], -static_cast<std::int64_t>(i + 1)); }
    return object;
}

template <typename Json, std::size_t... Indices>
Json construct_bulk(const std::vector<std::string>& keys, std::index_sequence<Indices...>) {
    return Json::object({
        {keys[Indices], -static_cast<std::int64_t>(Indices + 1)}
        ...
    });
}

template <typename Json>
Json construct_bulk(const std::vector<std::string>& keys) {
    switch (keys.size()) {
    case 16:
        return construct_bulk<Json>(keys, std::make_index_sequence<16>{});
    case 512:
        return construct_bulk<Json>(keys, std::make_index_sequence<512>{});
    case 2048:
        return construct_bulk<Json>(keys, std::make_index_sequence<2048>{});
    default:
        fail("unsupported bulk construction size");
    }
}

template <typename Json>
bool contains(const Json& value, const std::string& key) {
#ifdef JSONC_USE_EXPECTED
    if constexpr (is_project<Json>) {
        auto result = value.contains(key);
        if (!result) { fail("project lookup failed"); }
        return *result;
    } else {
        return value.contains(key);
    }
#else
    return value.contains(key);
#endif
}

template <typename Json>
std::string dump(const Json& value) {
#ifdef JSONC_USE_EXPECTED
    if constexpr (is_project<Json>) {
        auto result = value.dump(-1);
        if (!result) { fail("project serialization failed"); }
        return std::move(*result);
    } else {
        return value.dump(-1);
    }
#else
    return value.dump(-1);
#endif
}

#ifndef JSONC_COMPARISON_MEMORY
template <typename Json>
bool erase(Json& object, const std::string& key) {
#ifdef JSONC_USE_EXPECTED
    if constexpr (is_project<Json>) {
        auto result = object.erase(key);
        if (!result) { fail("project erase failed"); }
        return *result;
    } else {
        return object.erase(key) != 0;
    }
#else
    return object.erase(key) != 0;
#endif
}

template <typename Json>
std::int64_t integer(const Json& value) {
#ifdef JSONC_USE_EXPECTED
    if constexpr (is_project<Json>) {
        auto result = value.template get<std::int64_t>();
        if (!result) { fail("project integer access failed"); }
        return *result;
    } else {
        return value.template get<std::int64_t>();
    }
#else
    return value.template get<std::int64_t>();
#endif
}

template <typename Json>
std::uint64_t iterate(const Json& value) {
    std::uint64_t total = 0;
#ifdef JSONC_USE_EXPECTED
    if constexpr (is_project<Json>) {
        auto result = value.items();
        if (!result) { fail("project iteration failed"); }
        for (auto&& [key, item] : *result) {
            total += key.size() + static_cast<unsigned char>(key.back()) + static_cast<std::uint64_t>(-integer(item));
        }
    } else
#endif
    {
        for (auto&& [key, item] : value.items()) {
            total += key.size() + static_cast<unsigned char>(key.back()) + static_cast<std::uint64_t>(-integer(item));
        }
    }
    return total;
}
#endif

template <typename Project>
void validate_project_types(const Project& value, std::size_t count) {
#ifdef JSONC_USE_EXPECTED
    auto result = value.items();
    if (!result) { fail("project items failed"); }
    const auto& items = *result;
#else
    const auto items = value.items();
#endif
    std::size_t seen = 0;
    for (const auto& entry : items) {
        if (!entry.second.is_number_signed()) { fail("project number type differs"); }
        ++seen;
    }
    if (seen != count) { fail("project entry count differs"); }
}

template <typename Project, typename Reference>
void validate(const std::vector<std::string>& keys, const Project& project, const Reference& reference) {
    const auto text = dump(project);
    if (text != dump(reference)) { fail("constructed JSON content or insertion order differs"); }
    const auto bulk_project   = construct_bulk<Project>(keys);
    const auto bulk_reference = construct_bulk<Reference>(keys);
    if (dump(bulk_project) != text || dump(bulk_reference) != text) { fail("bulk construction differs"); }
    validate_project_types(bulk_project, keys.size());
    const auto parsed_project   = parse<Project>(text);
    const auto parsed_reference = parse<Reference>(text);
    if (dump(parsed_project) != dump(parsed_reference) || dump(parsed_project) != text) { fail("parsed JSON differs"); }
    validate_project_types(project, keys.size());
    validate_project_types(parsed_project, keys.size());
    for (const auto& key : keys) {
        if (!reference.at(key).is_number_integer() || reference.at(key).is_number_unsigned() || !parsed_reference.at(key).is_number_integer()
            || parsed_reference.at(key).is_number_unsigned() || !contains(project, key) || !parsed_reference.contains(key)) {
            fail("number type or lookup differs");
        }
    }
    if (contains(project, "absent") || reference.contains("absent")) { fail("missing key lookup differs"); }
#ifndef JSONC_COMPARISON_MEMORY
    std::uint64_t expected_iteration = 0;
    for (std::size_t i = 0; i < keys.size(); ++i) { expected_iteration += keys[i].size() + static_cast<unsigned char>(keys[i].back()) + i + 1; }
    if (iterate(project) != expected_iteration || iterate(reference) != expected_iteration) { fail("iteration differs"); }
    auto        project_copy   = project;
    auto        reference_copy = reference;
    const auto& middle         = keys[keys.size() / 2];
    const auto  inserted       = middle + 'a';
    if (contains(project_copy, inserted) || reference_copy.contains(inserted)) { fail("insertion key already exists"); }
    set(project_copy, inserted, -123);
    set(reference_copy, inserted, -123);
    if (project_copy.size() != keys.size() + 1 || !contains(project_copy, inserted) || dump(project_copy) != dump(reference_copy)) {
        fail("insertion differs");
    }
    set(project_copy, middle, -456);
    set(reference_copy, middle, -456);
    if (dump(project_copy) != dump(reference_copy)) { fail("update differs"); }
    if (!erase(project_copy, middle) || !erase(reference_copy, middle) || contains(project_copy, middle) || project_copy.size() != keys.size()
        || dump(project_copy) != dump(reference_copy)) {
        fail("erasure differs");
    }
#endif
}

#ifndef JSONC_COMPARISON_MEMORY
template <typename Run>
void measure(const char* library, const char* operation, std::size_t count, std::size_t key_bytes, std::size_t repetitions, Run run) {
    std::array<std::uint64_t, 7> samples{};
    for (std::size_t sample = 0; sample <= samples.size(); ++sample) {
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < repetitions; ++i) { checksum += run(); }
        const auto stop = std::chrono::steady_clock::now();
        if (sample != 0) {
            const auto elapsed  = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
            samples[sample - 1] = static_cast<std::uint64_t>(elapsed) / repetitions;
        }
    }
    std::sort(samples.begin(), samples.end());
    std::cout << "timing " << library << ' ' << count << ' ' << key_bytes << ' ' << operation << ' ' << samples[samples.size() / 2] << '\n';
}

template <typename Json, typename Run>
void measure_mutation(const char* library, const char* operation, std::size_t count, std::size_t key_bytes, const Json& value, Run run) {
    constexpr std::size_t        batch_size = 64;
    std::array<std::uint64_t, 7> samples{};
    for (std::size_t sample = 0; sample <= samples.size(); ++sample) {
        std::vector<Json> batch(batch_size, value);
        const auto        start  = std::chrono::steady_clock::now();
        std::uint64_t     result = 0;
        for (auto& object : batch) { result += run(object); }
        const auto stop  = std::chrono::steady_clock::now();
        checksum        += result;
        if (sample != 0) {
            const auto elapsed  = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
            samples[sample - 1] = static_cast<std::uint64_t>(elapsed) / batch_size;
        }
    }
    std::sort(samples.begin(), samples.end());
    std::cout << "timing " << library << ' ' << count << ' ' << key_bytes << ' ' << operation << ' ' << samples[samples.size() / 2] << '\n';
}
#else
template <typename Run>
void measure(const char* library, const char* operation, std::size_t count, std::size_t key_bytes, std::size_t, Run run) {
    const auto baseline = benchmark_allocations::current_bytes();
    benchmark_allocations::reset_peak();
    auto       result = run();
    const auto live   = benchmark_allocations::current_bytes();
    const auto peak   = benchmark_allocations::peak_bytes();
    if (live < baseline || peak < baseline) { fail("memory baseline decreased during measurement"); }
    checksum += result.size();
    std::cout << "memory " << library << ' ' << count << ' ' << key_bytes << ' ' << operation << ' ' << live - baseline << ' ' << peak - baseline
              << '\n';
}
#endif

template <typename Json>
void benchmark(const char* name, const std::vector<std::string>& keys, const Json& value, const std::string& text) {
    const auto count       = keys.size();
    const auto key_bytes   = keys.front().size();
    const auto repetitions = (std::max)(std::size_t{2}, std::size_t{4096} / count);
#ifndef JSONC_COMPARISON_MEMORY
    auto missing = keys;
    for (auto& key : missing) { key.front() = 'm'; }
    measure(name, "construct_each", count, key_bytes, repetitions, [&keys]() { return construct<Json>(keys).size(); });
    measure(name, "construct_bulk", count, key_bytes, repetitions, [&keys]() { return construct_bulk<Json>(keys).size(); });
    measure(name, "parse", count, key_bytes, repetitions, [&text]() { return parse<Json>(text).size(); });
    measure(name, "serialize", count, key_bytes, repetitions, [&value]() { return dump(value).size(); });
    measure(name, "copy", count, key_bytes, repetitions, [&value]() { return Json(value).size(); });
    const auto& middle   = keys[count / 2];
    const auto  inserted = middle + 'a';
    measure_mutation(name, "insert", count, key_bytes, value, [&inserted](Json& object) {
        set(object, inserted, -123);
        return object.size();
    });
    measure_mutation(name, "erase", count, key_bytes, value, [&middle](Json& object) { return erase(object, middle); });
    measure(name, "lookup_hit", count, key_bytes, repetitions, [&value, &keys]() {
        std::size_t found = 0;
        for (const auto& key : keys) { found += contains(value, key); }
        return found;
    });
    measure(name, "lookup_miss", count, key_bytes, repetitions, [&value, &missing]() {
        std::size_t found = 0;
        for (const auto& key : missing) { found += contains(value, key); }
        return found;
    });
    auto updated = value;
    measure(name, "update", count, key_bytes, repetitions, [&updated, &keys]() {
        for (std::size_t i = 0; i < keys.size(); ++i) { set(updated, keys[i], -static_cast<std::int64_t>(i + keys.size() + 1)); }
        return updated.size();
    });
    measure(name, "iterate", count, key_bytes, (std::max)(std::size_t{64}, repetitions), [&value]() {
        std::atomic_signal_fence(std::memory_order_seq_cst);
        return iterate(value);
    });
#else
    measure(name, "construct_each", count, key_bytes, repetitions, [&keys]() { return construct<Json>(keys); });
    measure(name, "construct_bulk", count, key_bytes, repetitions, [&keys]() { return construct_bulk<Json>(keys); });
    measure(name, "parse", count, key_bytes, repetitions, [&text]() { return parse<Json>(text); });
    measure(name, "serialize", count, key_bytes, repetitions, [&value]() { return dump(value); });
#endif
}

template <typename Json>
void benchmark_nested(const char* name, const Json& value, const std::string& compact, const std::string& indented) {
#ifndef JSONC_COMPARISON_MEMORY
    measure(name, "nested_parse_compact", 32, 0, 128, [&compact]() { return parse<Json>(compact).size(); });
    measure(name, "nested_parse_indented", 32, 0, 128, [&indented]() { return parse<Json>(indented).size(); });
    measure(name, "nested_copy", 32, 0, 128, [&value]() { return Json(value).size(); });
    measure(name, "nested_serialize", 32, 0, 128, [&value]() { return dump(value).size(); });
#else
    measure(name, "nested_parse_compact", 32, 0, 1, [&compact]() { return parse<Json>(compact); });
    measure(name, "nested_parse_indented", 32, 0, 1, [&indented]() { return parse<Json>(indented); });
    measure(name, "nested_copy", 32, 0, 1, [&value]() { return Json(value); });
    measure(name, "nested_serialize", 32, 0, 1, [&value]() { return dump(value); });
#endif
}

template <typename Project, typename Reference>
void nested_pair(const char* project_name, const char* reference_name, const std::string& input, bool measure_reference = true) {
    if (!parse<Project>("-1").is_number_signed() || !parse<Project>("-1.5").is_number_normal_float() || !parse<Reference>("-1").is_number_integer()
        || parse<Reference>("-1").is_number_unsigned() || !parse<Reference>("-1.5").is_number_float()) {
        fail("nested scalar numeric types differ");
    }
    const auto project   = parse<Project>(input);
    const auto reference = parse<Reference>(input);
    const auto compact   = dump(reference);
    const auto indented  = reference.dump(2);
    // Parse both results with the reference type to compare JSON semantics,
    // including nested values; compact output also checks object key order.
    if (dump(project) != compact || dump(Project(project)) != compact || dump(Reference(reference)) != compact
        || dump(parse<Project>(indented)) != compact || dump(parse<Reference>(indented)) != compact || parse<Reference>(compact) != reference) {
        fail("nested JSON semantics differ");
    }
    benchmark_nested(project_name, project, compact, indented);
    if (measure_reference) { benchmark_nested(reference_name, reference, compact, indented); }
}
} // namespace

int main() {
#ifdef JSONC_COMPARISON_MEMORY
    validate_allocations();
#endif
    std::cout << "# pure JSON; signed int64 values; keys ASCII fixed bytes; median of 7 after warmup\n";
#ifdef JSONC_COMPARISON_MEMORY
    std::cout << "# memory: live and peak requested C++ new bytes above pre-operation baseline, result retained\n";
#else
    std::cout << "# timing: nanoseconds per document, single insertion/erasure, or full lookup/update/iteration sweep\n";
#endif
    for (const std::size_t count : {std::size_t{16}, std::size_t{512}, std::size_t{2048}}) {
        for (const std::size_t key_bytes : {std::size_t{8}, std::size_t{128}}) {
            std::vector<std::string> keys;
            keys.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                auto key = std::to_string(i);
                key.insert(0, key_bytes - key.size(), 'x');
                key.front() = 'k';
                keys.push_back(std::move(key));
            }
            const auto project   = construct<project_json>(keys);
            const auto reference = construct<reference_json>(keys);
            validate(keys, project, reference);
            const auto text = dump(project);
            benchmark("libjsonc_ordered", keys, project, text);
            benchmark("nlohmann_ordered", keys, reference, text);

            const auto sorted_project   = construct<sculk::jsonc::json>(keys);
            const auto node_project     = construct<sculk::jsonc::sorted_node_json>(keys);
            const auto sorted_reference = construct<nlohmann::json>(keys);
            validate(keys, sorted_project, sorted_reference);
            validate(keys, node_project, sorted_reference);
            const auto sorted_text = dump(sorted_project);
            benchmark("libjsonc_sorted", keys, sorted_project, sorted_text);
            benchmark("libjsonc_node", keys, node_project, sorted_text);
            benchmark("nlohmann_sorted", keys, sorted_reference, sorted_text);
        }
    }
    std::string nested = R"({"z":[)";
    for (int i = 0; i < 32; ++i) {
        if (i != 0) { nested += ','; }
        nested += R"({"id":-)" + std::to_string(i + 1) + R"(,"data":[true,null,"hello",-1.5,{"b":false,"a":"text"}]})";
    }
    nested += R"(],"a":{"b":"end","a":[-2,false]}})";
    nested_pair<project_json, reference_json>("libjsonc_ordered", "nlohmann_ordered", nested);
    nested_pair<sculk::jsonc::json, nlohmann::json>("libjsonc_sorted", "nlohmann_sorted", nested);
    nested_pair<sculk::jsonc::sorted_node_json, nlohmann::json>("libjsonc_node", "nlohmann_sorted", nested, false);
    std::cout << "checksum " << checksum << '\n';
}
