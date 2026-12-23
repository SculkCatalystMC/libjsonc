// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0

#include <sculk/jsonc/libjsonc.hpp>

#include <cstddef>
#include <cstdio>
#include <memory>
#include <memory_resource>
#include <new>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {
int failures = 0;

void check(bool valid, const char* message) {
    if (!valid) {
        // NOLINTNEXTLINE(cert-err33-c): test diagnostics are best effort; the failure counter reports the result.
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}

class counting_resource final : public std::pmr::memory_resource {
public:
    std::size_t allocations   = 0;
    std::size_t deallocations = 0;
    std::size_t outstanding   = 0;
    std::size_t fail_after    = static_cast<std::size_t>(-1);

private:
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        if (allocations >= fail_after) { throw std::bad_alloc(); }
        void* const pointer = std::pmr::new_delete_resource()->allocate(bytes, alignment);
        ++allocations;
        ++outstanding;
        return pointer;
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        ++deallocations;
        --outstanding;
        std::pmr::new_delete_resource()->deallocate(pointer, bytes, alignment);
    }

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }
};

template <typename T, bool PropagateCopy = false, bool PropagateMove = PropagateCopy, bool PropagateSwap = PropagateMove>
struct counting_allocator {
    using value_type                             = T;
    using propagate_on_container_copy_assignment = std::bool_constant<PropagateCopy>;
    using propagate_on_container_move_assignment = std::bool_constant<PropagateMove>;
    using propagate_on_container_swap            = std::bool_constant<PropagateSwap>;
    using is_always_equal                        = std::false_type;

    template <typename U>
    struct rebind {
        using other = counting_allocator<U, PropagateCopy, PropagateMove, PropagateSwap>;
    };

    std::pmr::memory_resource* resource_;
    int                        tag_;

    counting_allocator() = delete;
    explicit counting_allocator(std::pmr::memory_resource* resource, int tag = 0) noexcept : resource_(resource), tag_(tag) {}

    template <typename U>
    // NOLINTNEXTLINE(google-explicit-constructor): allocator rebinding requires implicit converting constructors.
    counting_allocator(const counting_allocator<U, PropagateCopy, PropagateMove, PropagateSwap>& other) noexcept
    : resource_(other.resource()),
      tag_(other.tag()) {}

    [[nodiscard]] T* allocate(std::size_t count) { return static_cast<T*>(resource_->allocate(count * sizeof(T), alignof(T))); }

    void deallocate(T* pointer, std::size_t count) noexcept {
        // libc++ may deallocate an empty vector's null storage during allocator propagation.
        if (pointer != nullptr) { resource_->deallocate(pointer, count * sizeof(T), alignof(T)); }
    }

    [[nodiscard]] std::pmr::memory_resource* resource() const noexcept { return resource_; }
    [[nodiscard]] int                        tag() const noexcept { return tag_; }

    template <typename U>
    [[nodiscard]] bool operator==(const counting_allocator<U, PropagateCopy, PropagateMove, PropagateSwap>& other) const noexcept {
        return resource_->is_equal(*other.resource());
    }
};

static_assert(!std::is_default_constructible_v<counting_allocator<std::byte>>);

constexpr std::string_view input = R"jsonc(
// document comment allocated with the tree
{
  /* key comment allocation */
  "a deliberately long object key used to force owned key storage": [
    {
      "long-text": "a string long enough to require allocator-owned storage beyond a small-string buffer",
      "large-number": 1234567890123456789012345678901234567890123456789012345678901234567890,
      "nested": {"enabled": true}
    }
  ],
  "tail": "done"
}
)jsonc";

constexpr std::string_view long_key = "a deliberately long object key used to force owned key storage";

template <typename Json, typename Allocator, typename Matches>
bool tree_uses_allocator(Json& tree, const Allocator& allocator, Matches matches) {
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test verifies JSON operator[] access.
    return matches(tree, allocator) && matches(tree[long_key], allocator) && matches(tree[long_key][0], allocator)
        && matches(tree[long_key][0]["long-text"], allocator) && matches(tree[long_key][0]["large-number"], allocator)
        && matches(tree[long_key][0]["nested"], allocator) && matches(tree[long_key][0]["nested"]["enabled"], allocator)
        && matches(tree["tail"], allocator);
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
}

template <typename Json>
bool exercise_counting_allocator_type() {
    using allocator = typename Json::allocator_type;

    static_assert(std::is_convertible_v<const Json&, typename Json::string_type>);
    static_assert(!std::is_convertible_v<const Json&, std::string>);
    static_assert(!requires(const Json& value) { value.template get<std::string>(); });

    counting_resource first_resource;
    counting_resource second_resource;
    const allocator   first{&first_resource, 11};
    const allocator   first_equal{&first_resource, 12};
    const allocator   second{&second_resource, 21};
    check(first == first_equal, "allocator equality follows its resource rather than its tag");
    const auto matches = [](const auto& value, const allocator& expected) {
        const auto actual = value.get_allocator();
        return actual.resource() == expected.resource() && actual.tag() == expected.tag();
    };

    {
        Json default_value(first);
        Json empty_object(sculk::jsonc::value_type::object, first);
        check(matches(default_value, first), "allocator-aware null construction");
        check(matches(empty_object, first), "allocator-aware object construction");
        constexpr const char* text_pointer = "a string long enough to require allocator-owned storage";
        const Json            literal("a string long enough to require allocator-owned storage", first);
        const Json            pointer(text_pointer, first);
        check(literal.is_string() && pointer.is_string(), "literal and pointer constructors produce strings");
        check(
            literal.template get<typename Json::string_type>() == text_pointer && pointer.template get<typename Json::string_type>() == text_pointer
                && matches(literal, first) && matches(pointer, first),
            "literal and pointer constructors preserve text and allocator"
        );
        const Json null_value(nullptr, first);
        check(null_value.is_null(), "nullptr still constructs a JSON null");
        const char* null_pointer  = nullptr;
        bool        rejected_null = false;
        try {
            (void)Json(null_pointer, first);
        } catch (const sculk::jsonc::type_error&) { rejected_null = true; }
        check(rejected_null, "null string pointer construction reports a type error");
        rejected_null = false;
        try {
            default_value = null_pointer;
        } catch (const sculk::jsonc::type_error&) { rejected_null = true; }
        check(rejected_null && default_value.is_null(), "null string pointer assignment reports an error without changing the value");
        default_value = "a scalar assignment that is deliberately longer than the small-string buffer";
        check(matches(default_value, first), "scalar assignment retains the target allocator");
        auto numeric = Json::from_any_number("1234567890123456789012345678901234567890", false, first);
        check(numeric.has_value() && matches(*numeric, first), "numeric factory retains supplied allocator");
        if (numeric) {
            const auto numeric_text = numeric->get_any_number_string();
            check(
                numeric_text.get_allocator().resource() == first.resource() && numeric_text.get_allocator().tag() == first.tag(),
                "numeric output uses the tree allocator"
            );
        }

        Json tree = Json::parse_full(input, false, false, true, first);
        check(tree_uses_allocator(tree, first, matches), "parsed nodes use the supplied allocator");
        check(first_resource.allocations > 0, "tree parsing performs resource allocations");
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test verifies allocator use through subscripting.
        const auto&                text_value    = tree[long_key][0]["long-text"];
        const auto                 explicit_text = text_value.template get<typename Json::string_type>();
        typename Json::string_type implicit_text = text_value;
        check(
            explicit_text.get_allocator().resource() == first.resource() && explicit_text.get_allocator().tag() == first.tag()
                && implicit_text.get_allocator().resource() == first.resource() && implicit_text.get_allocator().tag() == first.tag(),
            "explicit and implicit string copies use the value allocator"
        );
        check(
            explicit_text == implicit_text && explicit_text == "a string long enough to require allocator-owned storage beyond a small-string buffer",
            "string conversions preserve the stored value"
        );
        first_resource.fail_after = first_resource.allocations;
        bool string_copy_failed   = false;
        try {
            (void)text_value.template get<typename Json::string_type>();
        } catch (const std::bad_alloc&) { string_copy_failed = true; }
        first_resource.fail_after = static_cast<std::size_t>(-1);
        check(string_copy_failed, "string copy propagates allocator failure");
        const auto allocations_before_validate = first_resource.allocations;
        check(Json::validate(input, false, false, true, first), "validation accepts input with a supplied allocator");
        check(first_resource.allocations > allocations_before_validate, "validation uses the supplied allocator");
        const auto comments     = tree.get_before_comments();
        const auto key_comments = tree.get_key_before_comments(long_key);
        check(comments.get_allocator().outer_allocator().tag() == first.tag(), "copied comments use the tree allocator");
        check(key_comments.get_allocator().outer_allocator().tag() == first.tag(), "copied key comments use the tree allocator");

        const auto serialized = tree.dump();
        check(
            serialized.get_allocator().resource() == first.resource() && serialized.get_allocator().tag() == first.tag(),
            "dump output uses the tree allocator"
        );
        check(serialized.find("document comment allocated with the tree") != std::string::npos, "dump retains document comments");
        check(serialized.find("key comment allocation") != std::string::npos, "dump retains key comments");
        check(
            serialized.find("1234567890123456789012345678901234567890123456789012345678901234567890") != std::string::npos,
            "dump retains a long numeric value"
        );
        Json round_trip = Json::parse_full(serialized, false, false, true, first_equal);
        check(round_trip == tree, "allocator-aware serialization roundtrip preserves the value");
        check(tree_uses_allocator(round_trip, first_equal, matches), "roundtrip nodes use the selected equal allocator tag");

        Json explicit_copy(tree, second);
        check(explicit_copy == tree, "explicit-allocator copy preserves the value");
        check(tree_uses_allocator(explicit_copy, second, matches), "explicit-allocator copy rehomes nested nodes");
        Json merge_target(tree, first);
        merge_target.merge_comments(explicit_copy);
        merge_target.set_before_comments(explicit_copy.get_before_comments());
        merge_target.set_after_comments(explicit_copy.get_after_comments());
        check(
            merge_target.set_key_before_comments(long_key, explicit_copy.get_key_before_comments(long_key)),
            "key comment setter accepts allocator-aware lists"
        );
        check(
            merge_target.set_key_after_comments(long_key, explicit_copy.get_key_after_comments(long_key)),
            "after-key comment setter accepts allocator-aware lists"
        );
        merge_target.set_before_comments(merge_target.before_comments());
        check(
            merge_target.get_before_comments() == tree.get_before_comments()
                && merge_target.get_key_before_comments(long_key) == tree.get_key_before_comments(long_key),
            "comment merge supports allocator-aware comment lists"
        );
        check(tree_uses_allocator(merge_target, first, matches), "comment merge retains the destination allocator");
        Json commented_target = Json::object(first);
        Json commented_source = Json::object(second);
        commented_target.add_before_comment("first");
        commented_target.add_before_comment(std::string_view{});
        commented_target.add_before_comment("last");
        const auto added_comments = commented_target.get_before_comments();
        check(
            added_comments.size() == 3 && added_comments.front() == "first" && added_comments.back() == "last" && added_comments.at(1).empty(),
            "appending comments preserves an empty line with a non-default-constructible allocator"
        );
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test intentionally uses JSON subscripting.
        commented_target["member"] = 1;
        commented_source["member"] = 1;
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        auto& target_object = commented_target.template as<typename Json::object_type>();
        auto& source_object = commented_source.template as<typename Json::object_type>();
        check(target_object.add_key_before_comment("member", "key comment"), "adding a key comment uses the supplied allocator");
        target_object.clear_key_before_comments("member");
        target_object.key_after_comments("member").emplace_back("keep existing after comment");
        source_object.key_before_comments("member").emplace_back("new before comment");
        commented_target.merge_comments(commented_source);
        check(
            target_object.key_before_comments("member").size() == 1 && target_object.key_after_comments("member").size() == 1,
            "comment merge retains the destination side absent from the source"
        );
        using converted_json = std::conditional_t<
            std::is_same_v<Json, sculk::jsonc::basic_ordered_jsonc<allocator>>,
            sculk::jsonc::basic_sorted_jsonc<allocator>,
            sculk::jsonc::basic_ordered_jsonc<allocator>>;
        converted_json converted(tree, second);
        check(tree_uses_allocator(converted, second, matches), "cross-configuration copy uses the selected allocator");
        Json converted_back(converted, first);
        check(
            converted_back == tree && tree_uses_allocator(converted_back, first, matches),
            "cross-configuration roundtrip preserves values and allocator"
        );
        check(converted_back.get_key_before_comments(long_key).size() == key_comments.size(), "cross-configuration roundtrip preserves key comments");

        Json explicit_move_source(tree, first);
        Json explicit_move(std::move(explicit_move_source), second);
        check(explicit_move == tree, "explicit-allocator move construction preserves the value");
        check(tree_uses_allocator(explicit_move, second, matches), "explicit-allocator move construction rehomes nested nodes");

        Json copy_target(sculk::jsonc::value_type::object, second);
        copy_target = tree;
        check(copy_target == tree, "copy assignment preserves the value");
        const allocator& copy_allocator = std::allocator_traits<allocator>::propagate_on_container_copy_assignment::value ? first : second;
        check(tree_uses_allocator(copy_target, copy_allocator, matches), "copy assignment follows allocator propagation traits");

        Json move_target(sculk::jsonc::value_type::object, second);
        Json move_source(tree, first_equal);
        move_target = std::move(move_source);
        check(move_target == tree, "move assignment preserves the value");
        const allocator& move_allocator = std::allocator_traits<allocator>::propagate_on_container_move_assignment::value ? first_equal : second;
        check(tree_uses_allocator(move_target, move_allocator, matches), "move assignment follows allocator propagation traits");

        Json equal_move_target(sculk::jsonc::value_type::object, first_equal);
        Json equal_move_source(tree, first);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test checks nested-value address stability.
        const auto* nested_before_move = &equal_move_source[long_key][0]["nested"]["enabled"];
        equal_move_target              = std::move(equal_move_source);
        check(equal_move_target == tree, "equal-resource move assignment preserves the value");
        const allocator& equal_move_allocator = std::allocator_traits<allocator>::propagate_on_container_move_assignment::value ? first : first_equal;
        check(matches(equal_move_target, equal_move_allocator), "equal-resource move assignment follows allocator propagation traits");
        check(
            tree_uses_allocator(
                equal_move_target,
                equal_move_allocator,
                [](const Json& value, const allocator& expected) { return value.get_allocator() == expected; }
            ),
            "equal-resource move assignment preserves allocator consistency in nested values"
        );
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test checks nested-value address stability.
        check(&equal_move_target[long_key][0]["nested"]["enabled"] == nested_before_move, "equal-resource move avoids rebuilding nested values");

        Json       equal_explicit_move_source(tree, first);
        const auto allocations_before_construction = first_resource.allocations;
        Json       equal_explicit_move(std::move(equal_explicit_move_source), first_equal);
        check(equal_explicit_move == tree, "equal-resource explicit-allocator move construction preserves the value");
        check(matches(equal_explicit_move, first_equal), "equal-resource move construction retains target tag");
        check(
            tree_uses_allocator(
                equal_explicit_move,
                first_equal,
                [](const Json& value, const allocator& expected) { return value.get_allocator() == expected; }
            ),
            "equal-resource move construction retains equal allocators in nested values"
        );
        check(first_resource.allocations - allocations_before_construction <= 4, "equal-resource move construction avoids rebuilding the tree");

        Json swap_left(tree, first);
        Json swap_right(first_equal);
        swap_right = "right side";
        using std::swap;
        swap(swap_left, swap_right);
        const allocator& left_allocator  = std::allocator_traits<allocator>::propagate_on_container_swap::value ? first_equal : first;
        const allocator& right_allocator = std::allocator_traits<allocator>::propagate_on_container_swap::value ? first : first_equal;
        check(matches(swap_left, left_allocator) && matches(swap_right, right_allocator), "swap follows allocator propagation traits");
        check(swap_right == tree && swap_left.template get<typename Json::string_type>() == "right side", "swap exchanges values");
    }

    check(
        first_resource.outstanding == 0 && first_resource.allocations == first_resource.deallocations,
        "custom allocator tree allocations are released"
    );
    check(
        second_resource.outstanding == 0 && second_resource.allocations == second_resource.deallocations,
        "custom allocator copy allocations are released"
    );
    return true;
}

template <typename Json>
bool failure_injection_releases_allocations() {
    using allocator  = counting_allocator<std::byte>;
    bool saw_failure = false;
    bool saw_success = false;

    for (std::size_t fail_after = 0; fail_after < 256 && !saw_success; ++fail_after) {
        counting_resource resource;
        resource.fail_after = fail_after;
        {
            try {
                auto parsed = Json::parse_full(input, false, false, true, allocator{&resource, 31});
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access): this test checks the parsed result via subscripting.
                check(parsed["tail"].template get<typename Json::string_type>() == "done", "failure-injection parse returns the expected tree");
                saw_success = true;
            } catch (const std::bad_alloc&) { saw_failure = true; }
        }
        check(resource.outstanding == 0, "failed or successful parse leaves no allocator-owned allocations");
        check(resource.allocations == resource.deallocations, "failure-injection allocations and deallocations balance");
    }

    check(saw_failure, "failure injection reaches allocation failures");
    check(saw_success, "failure injection eventually permits parsing");
    return saw_failure && saw_success;
}

template <typename Json>
bool exercise_pmr_type() {
    counting_resource resource;
    {
        using allocator = typename Json::allocator_type;
        const allocator alloc{&resource};
        const auto matches = [](const Json& value, const allocator& expected) { return value.get_allocator().resource() == expected.resource(); };

        Json tree = Json::parse_full(input, false, false, true, alloc);
        check(tree_uses_allocator(tree, alloc, matches), "PMR parsed nodes use the supplied resource");
        check(resource.allocations > 0, "PMR tree parsing performs resource allocations");

        const auto serialized = tree.dump();
        check(serialized.get_allocator().resource() == &resource, "PMR dump output uses the tree resource");
        Json round_trip = Json::parse_full(serialized, false, false, true, alloc);
        check(round_trip == tree, "PMR serialization roundtrip preserves the value");
        check(tree_uses_allocator(round_trip, alloc, matches), "PMR roundtrip nodes retain their resource");
    }
    check(resource.outstanding == 0 && resource.allocations == resource.deallocations, "PMR tree lifetime releases its resource allocations");
    return true;
}
} // namespace

int main() {
    (void)exercise_counting_allocator_type<sculk::jsonc::basic_sorted_jsonc<counting_allocator<std::byte>>>();
    (void)exercise_counting_allocator_type<sculk::jsonc::basic_ordered_jsonc<counting_allocator<std::byte>>>();
    (void)exercise_counting_allocator_type<sculk::jsonc::basic_sorted_jsonc<counting_allocator<std::byte, true>>>();
    (void)exercise_counting_allocator_type<sculk::jsonc::basic_ordered_jsonc<counting_allocator<std::byte, true>>>();
    (void)exercise_pmr_type<sculk::jsonc::pmr::sorted_jsonc>();
    (void)exercise_pmr_type<sculk::jsonc::pmr::ordered_jsonc>();
    (void)failure_injection_releases_allocations<sculk::jsonc::basic_sorted_jsonc<counting_allocator<std::byte>>>();
    (void)failure_injection_releases_allocations<sculk::jsonc::basic_ordered_jsonc<counting_allocator<std::byte>>>();
    return failures == 0 ? 0 : 1;
}
