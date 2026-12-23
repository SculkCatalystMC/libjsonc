// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include <array>
#include <cstddef>
#include <limits>
#include <memory_resource>
#include <string_view>

template <typename T>
struct stateful_allocator {
    using value_type = T;
    std::pmr::memory_resource* resource;

    stateful_allocator() = delete;
    explicit stateful_allocator(std::pmr::memory_resource* r) : resource(r) {}
    template <typename U>
    // NOLINTNEXTLINE(google-explicit-constructor): allocator rebinding requires implicit converting constructors.
    stateful_allocator(const stateful_allocator<U>& other) : resource(other.resource) {}
    T*   allocate(std::size_t count) { return static_cast<T*>(resource->allocate(count * sizeof(T), alignof(T))); }
    void deallocate(T* pointer, std::size_t count) { resource->deallocate(pointer, count * sizeof(T), alignof(T)); }
    template <typename U>
    bool operator==(const stateful_allocator<U>& other) const {
        return resource->is_equal(*other.resource);
    }
};

int main() {
    auto*                               previous_default = std::pmr::set_default_resource(std::pmr::null_memory_resource());
    std::array<std::byte, 65536>        buffer{};
    std::pmr::monotonic_buffer_resource resource(buffer.data(), buffer.size(), std::pmr::null_memory_resource());
    using json = sculk::jsonc::pmr::ordered_jsonc;
    const json::allocator_type allocator{&resource};
    using stateful_json = sculk::jsonc::basic_ordered_jsonc<stateful_allocator<std::byte>>;
    const stateful_json::allocator_type stateful{&resource};
    constexpr std::string_view          string_value = "a string long enough to require allocated storage";
    json                                text("a string long enough to require allocated storage", allocator);
    const char*                         text_pointer = string_value.data();
    stateful_json                       stateful_text(text_pointer, stateful);
    if (!text.is_string() || !stateful_text.is_string()) { return 1; }
    auto text_copy          = text.template get<json::string_type>();
    auto stateful_text_copy = stateful_text.template get<stateful_json::string_type>();
#ifdef JSONC_USE_EXPECTED
    if (!text_copy || text_copy->get_allocator().resource() != &resource || !stateful_text_copy
        || stateful_text_copy->get_allocator().resource != &resource) {
        return 1;
    }
    json non_string(42, allocator);
    if (non_string.template get<json::string_type>()) { return 1; }
#else
    if (text_copy.get_allocator().resource() != &resource || stateful_text_copy.get_allocator().resource != &resource) { return 1; }
    json::string_type          implicit_copy          = text;
    stateful_json::string_type implicit_stateful_copy = stateful_text;
    if (implicit_copy.get_allocator().resource() != &resource || implicit_stateful_copy.get_allocator().resource != &resource) { return 1; }
#endif
    auto stateful_parsed = stateful_json::parse_full(
        R"({"long key to avoid small string optimization": ["long value to force allocation"]})",
        false,
        false,
        true,
        stateful
    );
    if (!stateful_parsed || !stateful_json::validate(R"({"long key": [1, 2]})", false, false, true, stateful)) { return 1; }
#ifdef JSONC_USE_EXPECTED
    auto stateful_missing = stateful_parsed->at("a missing key with a long diagnostic message");
    if (stateful_missing) { return 1; }
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    if (stateful_missing.error().message().get_allocator().resource != &resource) { return 1; }
#endif
#endif
    auto parsed =
        json::parse_full(R"({"long key to avoid small string optimization": ["long value to force allocation"]})", false, false, true, allocator);
    if (!parsed) { return 1; }
#ifdef JSONC_USE_EXPECTED
    auto& tree = *parsed;
    if (!tree.check_valid() || !tree.items()) { return 1; }
    auto comments = tree.get_before_comments();
    tree.set_before_comments(comments);
    auto set_comments = tree.set_key_before_comments("long key to avoid small string optimization", comments);
    if (!set_comments || !*set_comments) { return 1; }
    auto other =
        json::parse_full(R"({"long key to avoid small string optimization": ["long value to force allocation"]})", false, false, true, allocator);
    if (!other) { return 1; }
    tree.merge_comments(*other);
    auto member = tree.at("long key to avoid small string optimization");
    if (!member || member->get().get_allocator().resource() != &resource) { return 1; }
    auto        missing             = tree.at("a missing key with a long diagnostic message");
    auto        invalid             = json::parse_full("{invalid value}", false, false, true, allocator);
    auto        trailing            = json::parse_full("true trailing text", false, false, true, allocator);
    auto        invalid_items       = member->get().items();
    const auto& const_value         = member->get();
    auto        invalid_const_items = const_value.items();
    json        nonfinite(std::numeric_limits<double>::infinity(), allocator);
    auto        result = nonfinite.dump();
    if (missing || invalid || trailing || invalid_items || invalid_const_items || result) { return 1; }
#ifndef JSONC_EXPECTED_NO_DETAIL_INFO
    if (missing.error().message().get_allocator().resource() != &resource || invalid.error().message().get_allocator().resource() != &resource
        || trailing.error().message().get_allocator().resource() != &resource
        || invalid_items.error().message().get_allocator().resource() != &resource
        || invalid_const_items.error().message().get_allocator().resource() != &resource
        || result.error().message().get_allocator().resource() != &resource) {
        return 1;
    }
#endif
#else
    auto& tree = *parsed;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test verifies JSON operator[] access.
    if (tree["long key to avoid small string optimization"].get_allocator().resource() != &resource) { return 1; }
    auto output = tree.try_dump();
    if (!output || output->get_allocator().resource() != &resource) { return 1; }
#endif
    std::pmr::set_default_resource(previous_default);
    return 0;
}
