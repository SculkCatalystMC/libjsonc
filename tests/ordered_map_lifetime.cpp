// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <memory_resource>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace {
class counting_resource final : public std::pmr::memory_resource {
public:
    std::size_t                                                    allocations   = 0;
    std::size_t                                                    deallocations = 0;
    std::size_t                                                    mismatches    = 0;
    bool                                                           fail          = false;
    std::unordered_map<void*, std::pair<std::size_t, std::size_t>> live;

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (fail) { throw std::bad_alloc(); }
        auto* pointer = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        live.emplace(pointer, std::pair{bytes, alignment});
        ++allocations;
        return pointer;
    }
    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        ++deallocations;
        const auto it = live.find(pointer);
        if (it == live.end() || it->second != std::pair{bytes, alignment}) {
            ++mismatches;
        } else {
            live.erase(it);
        }
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }
    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }
};

template <typename T, bool Propagate = false>
struct counting_allocator {
    using value_type                             = T;
    using propagate_on_container_copy_assignment = std::bool_constant<Propagate>;
    using propagate_on_container_move_assignment = std::bool_constant<Propagate>;
    using propagate_on_container_swap            = std::bool_constant<Propagate>;
    template <typename U>
    struct rebind {
        using other = counting_allocator<U, Propagate>;
    };
    std::pmr::memory_resource* resource_;
    int                        tag_;

    explicit counting_allocator(std::pmr::memory_resource* resource, int tag = 0) noexcept : resource_(resource), tag_(tag) {}
    template <typename U>
    // NOLINTNEXTLINE(google-explicit-constructor): allocator rebinding requires implicit conversion.
    counting_allocator(const counting_allocator<U, Propagate>& other) noexcept : resource_(other.resource()),
                                                                                 tag_(other.tag()) {}
    [[nodiscard]] T* allocate(std::size_t count) { return static_cast<T*>(resource_->allocate(count * sizeof(T), alignof(T))); }
    void             deallocate(T* pointer, std::size_t count) noexcept {
        // libc++ may deallocate an empty vector's null storage during allocator propagation.
        if (pointer != nullptr) { resource_->deallocate(pointer, count * sizeof(T), alignof(T)); }
    }
    [[nodiscard]] std::pmr::memory_resource* resource() const noexcept { return resource_; }
    [[nodiscard]] int                        tag() const noexcept { return tag_; }
    template <typename U>
    bool operator==(const counting_allocator<U, Propagate>& other) const noexcept {
        return resource_->is_equal(*other.resource());
    }
};

template <template <typename> class Number, bool Propagate = false>
bool number_allocator_storage() {
    using allocator = counting_allocator<std::byte, Propagate>;
    using number    = Number<allocator>;
    counting_resource first;
    counting_resource second;
    {
        const std::string text   = std::is_same_v<number, sculk::jsonc::detail::allocated_big_integer<allocator>>
                                     ? "1234567890123456789012345678901234567890"
                                     : "1234567890123456789012345678901234567890.5";
        auto              source = number::from_text(text, allocator{&first, 1});
        if (!source || first.allocations == 0) {
            // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
            std::fprintf(stderr, "number construction failed (propagate=%d)\n", Propagate);
            return false;
        }
        number target(allocator{&second, 2});
        target                      = *source;
        const int expected_copy_tag = Propagate ? 1 : 2;
        if (target.text() != text || target.get_allocator().tag() != expected_copy_tag
            || (Propagate ? first.allocations == 0 : second.allocations == 0)) {
            // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
            std::fprintf(stderr, "number copy assignment failed (propagate=%d)\n", Propagate);
            return false;
        }
        number     equal(allocator{&first, 3});
        const auto allocations      = first.allocations;
        equal                       = std::move(*source);
        const int expected_move_tag = Propagate ? 1 : 3;
        if (equal.text() != text || equal.get_allocator().tag() != expected_move_tag || first.allocations != allocations) {
            // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
            std::fprintf(stderr, "number move assignment failed (propagate=%d)\n", Propagate);
            return false;
        }
        if constexpr (!Propagate) {
            std::string long_text(64, '9');
            if constexpr (std::is_same_v<number, sculk::jsonc::detail::allocated_high_precision_float<allocator>>) { long_text += ".5"; }
            auto long_value = number::from_text(long_text, allocator{&first, 4});
            if (!long_value) {
                // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
                std::fprintf(stderr, "long number construction failed\n");
                return false;
            }
            second.fail = true;
            bool caught = false;
            try {
                target = *long_value;
            } catch (const std::bad_alloc&) { caught = true; }
            second.fail = false;
            if (!caught || target.text() != text || target.get_allocator().tag() != expected_copy_tag) {
                // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
                std::fprintf(stderr, "number allocation failure handling failed\n");
                return false;
            }
        }
    }
    const bool clean = first.live.empty() && second.live.empty() && first.mismatches == 0 && second.mismatches == 0;
    if (!clean) {
        // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
        std::fprintf(stderr, "number allocations leaked (propagate=%d)\n", Propagate);
    }
    return clean;
}

template <template <typename, typename> class Map, bool Propagate>
bool equal_allocators_follow_traits() {
    using allocator = counting_allocator<std::byte, Propagate>;
    using string    = sculk::jsonc::detail::allocator_string_t<allocator>;
    using map_type  = Map<string, allocator>;
    counting_resource resource;
    {
        map_type source{
            allocator{&resource, 1}
        };
        map_type target{
            allocator{&resource, 2}
        };
        source.try_emplace(std::string(100, 'x'), 100uz, 'v');
        const auto allocations = resource.allocations;
        target                 = std::move(source);
        // Node-based standard containers may allocate a sentinel while transferring nodes.
        constexpr std::size_t extra        = std::is_same_v<map_type, sculk::jsonc::detail::sorted_string_map<string, allocator>> ? 1 : 0;
        const int             expected_tag = Propagate ? 1 : 2;
        // NOLINTNEXTLINE(bugprone-use-after-move): this test explicitly checks the moved-from state.
        if (target.get_allocator().tag() != expected_tag || target.empty() || !source.empty() || resource.allocations - allocations > extra) {
            return false;
        }
    }
    return resource.live.empty() && resource.mismatches == 0;
}

template <template <typename, typename> class Map>
bool swap_follows_allocator_traits() {
    using allocator = counting_allocator<std::byte, true>;
    using string    = sculk::jsonc::detail::allocator_string_t<allocator>;
    using map_type  = Map<string, allocator>;
    counting_resource first;
    counting_resource second;
    {
        map_type left{
            allocator{&first, 1}
        };
        map_type equal{
            allocator{&first, 2}
        };
        map_type different{
            allocator{&second, 3}
        };
        left.try_emplace("left", 100uz, 'a');
        equal.try_emplace("equal", 100uz, 'b');
        different.try_emplace("different", 100uz, 'c');

        const auto allocations = first.allocations;
        left.swap(equal);
        if (!left.contains("equal") || !equal.contains("left") || first.allocations != allocations || left.get_allocator().tag() != 2
            || equal.get_allocator().tag() != 1) {
            return false;
        }
        left.swap(left);
        if (!left.contains("equal")) { return false; }

        const auto different_swap_allocations = first.allocations + second.allocations;
        left.swap(different);
        if (!left.contains("different") || !different.contains("equal") || left.get_allocator().tag() != 3 || different.get_allocator().tag() != 2
            || left.begin()->second.get_allocator().resource() != &second || different.begin()->second.get_allocator().resource() != &first
            || first.allocations + second.allocations != different_swap_allocations) {
            return false;
        }

        using move_map = Map<std::unique_ptr<int>, allocator>;
        move_map from{
            allocator{&first, 4}
        };
        move_map to{
            allocator{&second, 5}
        };
        from.try_emplace("from", std::make_unique<int>(1));
        to.try_emplace("to", std::make_unique<int>(2));
        from.swap(to);
        if (!from.contains("to") || *from.begin()->second != 2 || !to.contains("from") || *to.begin()->second != 1 || from.get_allocator().tag() != 5
            || to.get_allocator().tag() != 4) {
            return false;
        }
    }
    return first.live.empty() && second.live.empty() && first.mismatches == 0 && second.mismatches == 0;
}

template <typename Map>
bool swap_default_allocator() {
    Map left;
    Map right;
    left.try_emplace("left", 1);
    right.try_emplace("right", 2);
    left.swap(right);
    return left.contains("right") && left.begin()->second == 2 && right.contains("left") && right.begin()->second == 1;
}

bool ordered_collision_erase() {
    std::array<std::vector<std::string>, 32> groups;
    for (int i = 0; i < 385; ++i) {
        auto key = std::to_string(i);
        groups.at(std::hash<std::string_view>{}(key) & 31).push_back(std::move(key));
    }
    const auto group = std::find_if(groups.begin(), groups.end(), [](const auto& keys) { return keys.size() >= 13; });
    if (group == groups.end()) { return false; }
    sculk::jsonc::detail::ordered_string_map<int> map;
    for (std::size_t i = 0; i < 13; ++i) { map.try_emplace(group->at(i), static_cast<int>(i)); }
    if (!map.erase(group->at(0)) || !map.erase(group->at(6)) || !map.erase(group->at(12))) { return false; }
    for (std::size_t i = 1; i < 12; ++i) {
        if (i == 6) { continue; }
        auto entry = map.find(group->at(i));
        if (entry == map.end() || entry->second != static_cast<int>(i)) { return false; }
    }
    map.try_emplace(group->at(0), 99);
    return map.rbegin()->first == group->at(0) && map.rbegin()->second == 99 && !map.contains(group->at(6)) && !map.contains(group->at(12));
}

bool ordered_robin_hood_wraparound() {
    std::array<std::vector<std::string>, 8> groups;
    for (int i = 0; i < 10000 && (groups.at(7).size() < 3 || groups.at(0).size() < 2); ++i) {
        auto key = std::to_string(i);
        groups.at(std::hash<std::string_view>{}(key) & 7).push_back(std::move(key));
    }
    const auto& end   = groups.at(7);
    const auto& start = groups.at(0);
    if (end.size() < 3 || start.size() < 2) { return false; }

    sculk::jsonc::detail::ordered_string_map<int> map;
    map.try_emplace(end.at(0), 1);
    map.try_emplace(start.at(0), 2);
    map.try_emplace(end.at(1), 3);
    map.try_emplace(start.at(1), 4);
    map.try_emplace(end.at(2), 5);
    if (map.contains("missing") || !map.erase(end.at(1)) || map.contains(end.at(1))) { return false; }
    const std::array expected{
        std::pair{end.at(0),   1},
        std::pair{start.at(0), 2},
        std::pair{start.at(1), 4},
        std::pair{end.at(2),   5}
    };
    auto it = map.begin();
    for (const auto& [key, value] : expected) {
        if (it == map.end() || it->first != key || it->second != value || !map.contains(key)) { return false; }
        ++it;
    }
    if (it != map.end()) { return false; }
    map.try_emplace(end.at(1), 6);
    if (map.rbegin()->first != end.at(1) || map.find(end.at(1))->second != 6) { return false; }

    map.reserve(1000);
    auto copy = map;
    for (const auto& entry : map) {
        const auto copied = copy.find(entry.first);
        if (copied == copy.end() || copied->second != entry.second) { return false; }
    }
    return copy.erase(start.at(0)) && !copy.contains(start.at(0)) && map.contains(start.at(0)) && copy.contains(end.at(1));
}

bool ordered_randomized_operations() {
    sculk::jsonc::detail::ordered_string_map<int> map;
    std::vector<std::pair<std::string, int>>      expected;
    std::uint32_t                                 state = 0x12345678U;
    auto                                          next  = [&state]() {
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        return state;
    };
    for (int step = 0; step < 3000; ++step) {
        const auto key       = std::to_string(next() % 100);
        auto       reference = std::find_if(expected.begin(), expected.end(), [&](const auto& entry) { return entry.first == key; });
        switch (next() % 5) {
        case 0:
        case 1: {
            const bool absent = reference == expected.end();
            if (map.try_emplace(key, step).second != absent) { return false; }
            if (absent) { expected.emplace_back(key, step); }
            break;
        }
        case 2: {
            const bool present = reference != expected.end();
            if (map.erase(key) != present) { return false; }
            if (present) { expected.erase(reference); }
            break;
        }
        case 3:
            map.reserve(next() % 200);
            break;
        case 4:
            if (reference != expected.end()) {
                reference->second     = step;
                map.find(key)->second = step;
            }
            break;
        default:
            std::abort();
        }
        if (map.size() != expected.size()) { return false; }
        auto actual = map.begin();
        for (const auto& entry : expected) {
            if (actual == map.end() || actual->first != entry.first || actual->second != entry.second || !map.contains(entry.first)) { return false; }
            ++actual;
        }
        if (actual != map.end()) { return false; }
    }
    return true;
}

bool ordered_allocation_failure() {
    counting_resource resource;
    {
        using allocator = std::pmr::polymorphic_allocator<std::byte>;
        sculk::jsonc::detail::ordered_string_map<int, allocator> map{allocator{&resource}};
        map.try_emplace("first", 1);
        resource.fail = true;
        bool caught   = false;
        try {
            map.try_emplace("second", 2);
        } catch (const std::bad_alloc&) { caught = true; }
        resource.fail = false;
        if (!caught || map.size() != 1 || map.find("first")->second != 1 || map.contains("second")) { return false; }
        map.try_emplace("second", 2);
        if (map.find("second")->second != 2) { return false; }
    }
    return resource.live.empty() && resource.mismatches == 0;
}

template <template <typename, typename> class Map, typename Allocator>
bool allocator_propagation() {
    using allocator = Allocator;
    using string    = sculk::jsonc::detail::allocator_string_t<allocator>;
    using map_type  = Map<string, allocator>;
    counting_resource first;
    counting_resource second;
    {
        map_type          source{allocator{&first}};
        map_type          target{allocator{&second}};
        const std::string key(100, 'k');
        source.try_emplace(key, 100uz, 'v');
        for (int i = 0; i < 128; ++i) { source.try_emplace(key + std::to_string(i), 100uz, 'v'); }
        if (source.begin()->first.get_allocator().resource() != &first || source.begin()->second.get_allocator().resource() != &first) {
            return false;
        }
        target.try_emplace("sentinel", "unchanged");
        if constexpr (!std::allocator_traits<allocator>::propagate_on_container_copy_assignment::value) {
            second.fail = true;
            bool caught = false;
            try {
                target = source;
            } catch (const std::bad_alloc&) { caught = true; }
            second.fail = false;
            if (!caught || !target.contains("sentinel") || !source.contains(key)) { return false; }
        }
        target                    = source;
        auto* const copy_resource = std::allocator_traits<allocator>::propagate_on_container_copy_assignment::value ? &first : &second;
        if (target.get_allocator().resource() != copy_resource || target.begin()->first.get_allocator().resource() != copy_resource
            || target.begin()->second.get_allocator().resource() != copy_resource) {
            return false;
        }
        map_type   other{allocator{&second}};
        const auto allocations      = second.allocations;
        other                       = std::move(target);
        auto* const move_resource   = std::allocator_traits<allocator>::propagate_on_container_move_assignment::value ? copy_resource : &second;
        constexpr std::size_t extra = std::is_same_v<map_type, sculk::jsonc::detail::sorted_string_map<string, allocator>> ? 1 : 0;
        if (!other.contains(key) || other.begin()->second.get_allocator().resource() != move_resource
            || !target.empty() // NOLINT(bugprone-use-after-move)
            || second.allocations - allocations > extra) {
            return false;
        }
        target                           = std::move(source);
        auto* const source_move_resource = std::allocator_traits<allocator>::propagate_on_container_move_assignment::value ? &first : &second;
        // NOLINTNEXTLINE(bugprone-use-after-move): moved-from containers remain valid.
        if (!target.contains(key) || target.begin()->second.get_allocator().resource() != source_move_resource || !source.empty()) { return false; }
        for (int i = 0; i < 128; ++i) {
            const auto entry = target.find(key + std::to_string(i));
            if (entry == target.end() || entry->second.size() != 100 || entry->second.get_allocator().resource() != source_move_resource) {
                return false;
            }
        }

        using move_map = Map<std::unique_ptr<int>, allocator>;
        move_map from{allocator{&first}};
        move_map to{allocator{&second}};
        from.try_emplace("move-only", std::make_unique<int>(42));
        to = std::move(from);
        if (!from.empty() || !to.contains("move-only") || *to.begin()->second != 42) { return false; } // NOLINT(bugprone-use-after-move)

        using nested_map = Map<map_type, allocator>;
        nested_map nested{allocator{&first}};
        nested.try_emplace("outer");
        nested.begin()->second.try_emplace(key, 100uz, 'v');
        nested_map nested_copy{allocator{&second}};
        nested_copy                      = nested;
        auto* const nested_copy_resource = std::allocator_traits<allocator>::propagate_on_container_copy_assignment::value ? &first : &second;
        if (nested.begin()->second.get_allocator().resource() != &first || nested.begin()->second.begin()->second.get_allocator().resource() != &first
            || nested_copy.begin()->second.get_allocator().resource() != nested_copy_resource
            || nested_copy.begin()->second.begin()->second.get_allocator().resource() != nested_copy_resource) {
            return false;
        }
    }
    return first.allocations != 0 && second.allocations != 0 && first.allocations == first.deallocations && second.allocations == second.deallocations
        && first.mismatches == 0 && second.mismatches == 0 && first.live.empty() && second.live.empty();
}

struct allocator_aware_value {
    using allocator_type = std::pmr::polymorphic_allocator<std::byte>;
    std::pmr::string text;

    allocator_aware_value(std::allocator_arg_t, allocator_type alloc, std::string_view value) : text(value, alloc) {}
    allocator_aware_value(std::allocator_arg_t, allocator_type alloc, const allocator_aware_value& other) : text(other.text, alloc) {}
    allocator_aware_value(const allocator_aware_value&) = default;
    allocator_aware_value(allocator_aware_value&& other) noexcept(false)
    : text(std::move(other.text)) {} // NOLINT(performance-noexcept-move-constructor)
    allocator_aware_value& operator=(const allocator_aware_value&) = default;
    allocator_aware_value& operator=(allocator_aware_value&&)      = default;
};

bool ordered_pmr_reallocation() {
    counting_resource fallback;
    counting_resource resource;
    struct default_resource_guard {
        std::pmr::memory_resource* previous;
        ~default_resource_guard() { std::pmr::set_default_resource(previous); }
    } guard{std::pmr::set_default_resource(&fallback)};
    {
        using allocator = std::pmr::polymorphic_allocator<std::byte>;
        sculk::jsonc::detail::ordered_string_map<allocator_aware_value, allocator> map{allocator{&resource}};
        for (int i = 0; i < 32; ++i) { map.try_emplace(std::string(100, 'k') + std::to_string(i), std::string(100, 'v')); }
        map.reserve(128);
        for (const auto& entry : map) {
            if (entry.first.get_allocator().resource() != &resource || entry.second.text.get_allocator().resource() != &resource) { return false; }
        }
    }
    return resource.live.empty() && resource.mismatches == 0 && fallback.allocations == 0;
}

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

static_assert(std::is_nothrow_move_constructible_v<sculk::jsonc::detail::ordered_string_map<tracked>>);
static_assert(std::is_nothrow_move_constructible_v<sculk::jsonc::detail::ordered_string_map<throwing_value>>);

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
    {
        counting_resource resource;
        using json      = sculk::jsonc::pmr::ordered_jsonc;
        using allocator = sculk::jsonc::pmr::allocator_type;
        json value{allocator{&resource}};
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test exercises JSON operator[] semantics.
        value["member"] = std::string(100, 'x');
        value["list"].push_back(value["member"]);
        value.add_before_comment(std::string(100, 'c'));
        if (value["member"].get_allocator().resource() != &resource || value["member"].as<json::string_type>().get_allocator().resource() != &resource
            || value["list"][0].get_allocator().resource() != &resource || value.before_comments().front().get_allocator().resource() != &resource
            || resource.allocations == 0) {
            return 1;
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    }
    if (!number_allocator_storage<sculk::jsonc::detail::allocated_big_integer>()
        || !number_allocator_storage<sculk::jsonc::detail::allocated_high_precision_float>()
        || !number_allocator_storage<sculk::jsonc::detail::allocated_big_integer, true>()
        || !number_allocator_storage<sculk::jsonc::detail::allocated_high_precision_float, true>()) {
        // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
        std::fprintf(stderr, "number text allocator propagation failed\n");
        return 1;
    }
    bool       map_tests_passed = true;
    const auto run_map_test     = [&map_tests_passed](bool passed, const char* name) {
        if (!passed) {
            // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure result is reported separately.
            std::fprintf(stderr, "%s failed\n", name);
            map_tests_passed = false;
        }
    };
    run_map_test(
        allocator_propagation<sculk::jsonc::detail::sorted_string_map, std::pmr::polymorphic_allocator<std::byte>>(),
        "sorted map PMR propagation"
    );
    run_map_test(
        allocator_propagation<sculk::jsonc::detail::ordered_string_map, std::pmr::polymorphic_allocator<std::byte>>(),
        "ordered map PMR propagation"
    );
    run_map_test(
        allocator_propagation<sculk::jsonc::detail::sorted_string_map, counting_allocator<std::byte>>(),
        "sorted map non-propagating allocator"
    );
    run_map_test(
        allocator_propagation<sculk::jsonc::detail::sorted_string_map, counting_allocator<std::byte, true>>(),
        "sorted map propagating allocator"
    );
    run_map_test(equal_allocators_follow_traits<sculk::jsonc::detail::sorted_string_map, true>(), "sorted map equal allocator move assignment");
    run_map_test(swap_follows_allocator_traits<sculk::jsonc::detail::sorted_string_map>(), "sorted map swap propagation");
    run_map_test(swap_default_allocator<sculk::jsonc::detail::sorted_string_map<int>>(), "sorted map default allocator swap");
    run_map_test(swap_default_allocator<sculk::jsonc::detail::ordered_string_map<int>>(), "ordered map default allocator swap");
    run_map_test(ordered_collision_erase(), "ordered map collision erase");
    run_map_test(ordered_robin_hood_wraparound(), "ordered map wraparound");
    run_map_test(ordered_randomized_operations(), "ordered map randomized operations");
    run_map_test(ordered_allocation_failure(), "ordered map allocation failure");
    run_map_test(
        allocator_propagation<sculk::jsonc::detail::ordered_string_map, counting_allocator<std::byte>>(),
        "ordered map non-propagating allocator"
    );
    run_map_test(ordered_pmr_reallocation(), "ordered map PMR reallocation");
    run_map_test(
        allocator_propagation<sculk::jsonc::detail::ordered_string_map, counting_allocator<std::byte, true>>(),
        "ordered map propagating allocator"
    );
    run_map_test(equal_allocators_follow_traits<sculk::jsonc::detail::ordered_string_map, true>(), "ordered map equal allocator move assignment");
    run_map_test(swap_follows_allocator_traits<sculk::jsonc::detail::ordered_string_map>(), "ordered map swap propagation");
    if (!map_tests_passed) { return 1; }
    if (!duplicate_preserves_argument<sculk::jsonc::detail::sorted_string_map<move_probe>>()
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
        static_assert(std::is_same_v<decltype(*original.begin()), decltype(*sculk::jsonc::detail::sorted_string_map<tracked>{}.begin())>);
        static_assert(std::is_same_v<
                      decltype(*std::as_const(original).begin()),
                      decltype(*std::as_const(std::declval<sculk::jsonc::detail::sorted_string_map<tracked>&>()).begin())>);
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
        sculk::jsonc::detail::sorted_string_map<int> map;
        std::map<std::string, int, std::less<>>      expected;
        for (int i = 127; i >= 0; --i) {
            const auto key = std::to_string(i);
            map.try_emplace(key, i);
            expected.try_emplace(key, i);
        }
        if (map.try_emplace("10", 999).second || map.find("10")->second != 10 || map.contains("missing")) {
            // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
            std::fprintf(stderr, "sorted map lookup and duplicate insertion failed\n");
            return 1;
        }
        auto it = map.begin();
        for (const auto& [key, value] : expected) {
            if (it == map.end() || it->first != key || it->second != value) {
                // NOLINTNEXTLINE(cert-err33-c): test failure reporting is best effort.
                std::fprintf(stderr, "sorted map entries must follow sorted key order\n");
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
    return 0;
}
