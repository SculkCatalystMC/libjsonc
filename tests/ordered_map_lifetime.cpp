// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/detail/container.hpp>

#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace {
struct tracked {
    static inline int alive  = 0;
    static inline int copies = 0;
    int               value  = 0;

    tracked() { ++alive; }
    explicit tracked(int initial) : value(initial) { ++alive; }
    tracked(const tracked& other) : value(other.value) {
        ++alive;
        ++copies;
    }
    tracked(tracked&& other) noexcept : value(other.value) { ++alive; }
    tracked& operator=(const tracked&) = default;
    tracked& operator=(tracked&&)      = default;
    ~tracked() { --alive; }
};

struct throwing_value {
    static inline bool fail_move = false;
    static inline bool fail_copy = false;
    int                value;
    explicit throwing_value(int initial) : value(initial) {}
    throwing_value(const throwing_value& other) : value(other.value) {
        if (fail_copy) { throw std::runtime_error("copy"); }
    }
    throwing_value(throwing_value&& other) : value(other.value) { // NOLINT(performance-noexcept-move-constructor)
        if (fail_move) { throw std::runtime_error("move"); }
    }
    throwing_value& operator=(const throwing_value&) = default;
    throwing_value& operator=(throwing_value&& other) { // NOLINT(performance-noexcept-move-constructor)
        if (fail_move) { throw std::runtime_error("move"); }
        value = other.value;
        return *this;
    }
};

template <typename T>
constexpr bool expected_nothrow_move =
#if defined(JSONC_USE_TSL_ORDERED_MAP)
    std::is_nothrow_move_constructible_v<tsl::ordered_map<
        std::string,
        T,
        sculk::jsonc::detail::string_hash,
        sculk::jsonc::detail::string_equal,
        std::allocator<std::pair<std::string, T>>,
        std::vector<std::pair<std::string, T>>>>;
#else
    std::is_nothrow_move_constructible_v<std::vector<std::pair<std::string, T>>>
    && std::is_nothrow_move_constructible_v<sculk::jsonc::detail::string_hash_map<std::size_t>>;
#endif

static_assert(std::is_nothrow_move_constructible_v<sculk::jsonc::detail::ordered_string_map<tracked>> == expected_nothrow_move<tracked>);
static_assert(
    std::is_nothrow_move_constructible_v<sculk::jsonc::detail::ordered_string_map<throwing_value>> == expected_nothrow_move<throwing_value>
);

struct move_probe {
    int   value;
    bool* moved;
    move_probe(int initial, bool& moved_flag) : value(initial), moved(&moved_flag) {}
    move_probe(move_probe&& other) noexcept : value(other.value), moved(other.moved) { *moved = true; }
    move_probe& operator=(move_probe&& other) noexcept {
        value  = other.value;
        moved  = other.moved;
        *moved = true;
        return *this;
    }
};

template <typename Map>
bool duplicate_preserves_argument() {
    Map  map;
    bool first_moved          = false;
    auto [existing, inserted] = map.try_emplace_owned(std::string("key"), 1, first_moved);
    if (!inserted || existing->second.value != 1) { return false; }
    bool       duplicate_moved = false;
    move_probe duplicate(2, duplicate_moved);
    auto [same, added] = map.try_emplace_owned(std::string("key"), std::move(duplicate));
    return !added && !duplicate_moved && same->second.value == 1;
}
} // namespace

int main() {
    if (!duplicate_preserves_argument<sculk::jsonc::detail::flat_string_map<move_probe>>()
        || !duplicate_preserves_argument<sculk::jsonc::detail::ordered_string_map<move_probe>>()) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "duplicate insertion must not consume the mapped argument\n");
        return 1;
    }
    using map_type = sculk::jsonc::detail::ordered_string_map<tracked>;
    {
        map_type destination;
        destination.try_emplace("destination");
        {
            map_type source;
            source.try_emplace("source");
            destination = std::move(source);
        }
        if (tracked::alive != 1 || !destination.contains("source")) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "move assignment must destroy the destination's previous value\n");
            return 1;
        }
    }
    {
        map_type original;
        for (int i = 0; i < 128; ++i) { original.try_emplace(std::to_string(i), i); }
        map_type copied(original);
        copied.find("64")->second.value = 999;
        map_type assigned;
        assigned = original;
        map_type moved(std::move(copied));
        // A moved-from map must remain usable without reassignment.
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        copied.try_emplace("reused", 7);
        if (!original.erase("0") || original.find("64")->second.value != 64 || moved.find("64")->second.value != 999
            || assigned.find("64")->second.value != 64 || copied.find("reused")->second.value != 7 || original.begin()->first != "1"
            || original.rbegin()->first != "127") {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "copy, move, growth and erasure must preserve independent entries\n");
            return 1;
        }
        static_assert(std::is_same_v<decltype(*original.begin()), decltype(*sculk::jsonc::detail::flat_string_map<tracked>{}.begin())>);
        static_assert(std::is_same_v<
                      decltype(*std::as_const(original).begin()),
                      decltype(*std::as_const(std::declval<sculk::jsonc::detail::flat_string_map<tracked>&>()).begin())>);
        static_assert(!std::is_reference_v<decltype(*original.begin())>);
        static_assert(!std::is_reference_v<decltype(*std::as_const(original).begin())>);
        const auto copies_before_iteration = tracked::copies;
        auto       last                    = *original.rbegin();
        if (last.first != "127" || last.second.value != 127) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "entry proxies must reference entries after temporary reverse iterators are destroyed\n");
            return 1;
        }
        auto [key, value] = *original.begin();
        value.value       = 123;
        if (key != "1" || original.find("1")->second.value != 123 || tracked::copies != copies_before_iteration) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "copied entry proxies must refer to the original values\n");
            return 1;
        }
    }
    if (tracked::alive != 0) {
        // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
        std::fprintf(stderr, "all mapped values must be destroyed\n");
        return 1;
    }
    {
        using string_map = sculk::jsonc::detail::ordered_string_map<int>;
        string_map copy;
        {
            string_map original;
            for (int i = 0; i < 256; ++i) { original.try_emplace(std::string(80, 'x') + std::to_string(i), i); }
            copy = original;
        }
        for (int i = 256; i < 512; ++i) { copy.try_emplace(std::string(80, 'x') + std::to_string(i), i); }
        string_map moved(std::move(copy));
        if (!moved.erase(std::string(80, 'x') + "5") || moved.contains(std::string(80, 'x') + "5")) { return 1; }
        for (int i = 6; i < 512; ++i) {
            const auto key = std::string(80, 'x') + std::to_string(i);
            if (!moved.contains(key) || moved.find(key)->second != i) {
                // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
                std::fprintf(stderr, "ordered map indexes must survive copy, rehash, move and erase\n");
                return 1;
            }
        }
        moved.clear();
        moved.try_emplace("reused", 9);
        if (moved.find("reused")->second != 9) { return 1; }
    }
    {
        sculk::jsonc::detail::flat_string_map<int> map;
        std::map<std::string, int, std::less<>>    expected;
        for (int i = 127; i >= 0; --i) {
            const auto key = std::to_string(i);
            map.try_emplace(key, i);
            expected.try_emplace(key, i);
        }
        if (map.try_emplace("10", 999).second || map.find("10")->second != 10 || map.contains("missing")) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "flat map lookup and duplicate insertion failed\n");
            return 1;
        }
        auto it = map.begin();
        for (const auto& [key, value] : expected) {
            if (it == map.end() || it->first != key || it->second != value) {
                // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
                std::fprintf(stderr, "flat map entries must follow sorted key order\n");
                return 1;
            }
            ++it;
        }
        if (it != map.end() || map.rbegin()->first != expected.rbegin()->first || map.key_index(0) != expected.begin()->first) { return 1; }
        auto copy = map;
        copy.erase(copy.find("10"));
        if (copy.contains("10") || !map.contains("10") || copy.size() != map.size() - 1) { return 1; }
        copy.erase(copy.begin());
        auto last = copy.end();
        copy.erase(--last);
        if (copy.size() != map.size() - 3 || copy.contains(expected.begin()->first) || copy.contains(expected.rbegin()->first)) { return 1; }
        const std::string embedded_key("a\0b", 3);
        copy.try_emplace(std::string_view(embedded_key), 5);
        if (!copy.contains(std::string_view(embedded_key)) || copy.contains("a") || copy.find(embedded_key)->second != 5) { return 1; }
        auto moved = std::move(copy);
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        copy.try_emplace("reused", 4);
        if (moved.contains("10") || !copy.contains("reused")) { return 1; }
    }
    {
        using throwing_map = sculk::jsonc::detail::ordered_string_map<throwing_value>;
        throwing_map map;
        map.reserve(4);
        map.try_emplace("a", 1);
        map.try_emplace("b", 2);
        throwing_value value(3);
        throwing_value::fail_move = true;
        bool caught               = false;
        try {
            map.try_emplace("failed", std::move(value));
        } catch (const std::runtime_error&) { caught = true; }
        throwing_value::fail_move = false;
        if (!caught || map.size() != 2 || map.contains("failed") || map.find("a")->second.value != 1) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "failed ordered insertion must roll back its index\n");
            return 1;
        }
        throwing_map destination;
        destination.try_emplace("kept", 4);
        throwing_value::fail_copy = true;
        caught                    = false;
        try {
            destination = map;
        } catch (const std::runtime_error&) { caught = true; }
        throwing_value::fail_copy = false;
        if (!caught || !destination.contains("kept") || map.find("b")->second.value != 2) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "failed ordered copy assignment must preserve both maps\n");
            return 1;
        }
        throwing_value::fail_move = true;
        caught                    = false;
        try {
            static_cast<void>(map.erase("a"));
        } catch (const std::runtime_error&) { caught = true; }
        throwing_value::fail_move = false;
        if (!caught || !map.empty()) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "failed ordered erase must leave valid empty storage\n");
            return 1;
        }
        map.try_emplace("reused", 5);
        destination = map;
        if (destination.contains("kept") || destination.find("reused")->second.value != 5) { return 1; }
    }
    {
        sculk::jsonc::detail::flat_string_map<throwing_value> map;
        map.try_emplace("b", 1);
        map.try_emplace("d", 2);
        throwing_value::fail_move = true;
        bool caught               = false;
        try {
            map.try_emplace("a", 3);
        } catch (const std::runtime_error&) { caught = true; }
        throwing_value::fail_move = false;
        if (!caught || !map.empty()) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "failed flat map insertion must leave valid empty storage\n");
            return 1;
        }
        map.try_emplace("b", 1);
        map.try_emplace("d", 2);
        throwing_value::fail_move = true;
        caught                    = false;
        try {
            map.erase(map.begin());
        } catch (const std::runtime_error&) { caught = true; }
        throwing_value::fail_move = false;
        if (!caught || !map.empty()) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "failed flat map erase must leave valid empty storage\n");
            return 1;
        }
        map.try_emplace("reused", 4);
        if (map.find("reused")->second.value != 4) { return 1; }
    }
    return 0;
}
