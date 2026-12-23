// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "detail/impl.hpp"
#include "detail/type.hpp"

namespace sculk::jsonc {

template <typename Allocator = std::allocator<std::byte>>
using basic_sorted_json = detail::basic_jsonc<false, false, Allocator>;
template <typename Allocator = std::allocator<std::byte>>
using basic_ordered_json = detail::basic_jsonc<true, false, Allocator>;
template <typename Allocator = std::allocator<std::byte>>
using basic_sorted_jsonc = detail::basic_jsonc<false, true, Allocator>;
template <typename Allocator = std::allocator<std::byte>>
using basic_ordered_jsonc = detail::basic_jsonc<true, true, Allocator>;

namespace pmr {

using allocator_type = std::pmr::polymorphic_allocator<std::byte>;

using ordered_json  = basic_ordered_json<allocator_type>;
using sorted_json   = basic_sorted_json<allocator_type>;
using ordered_jsonc = basic_ordered_jsonc<allocator_type>;
using sorted_jsonc  = basic_sorted_jsonc<allocator_type>;

} // namespace pmr

/**
 * @name Public JSON and JSONC value types
 * Each alias exposes the same value operations with a different object ordering
 * and comment policy. The ordered variants preserve insertion order; the
 * sorted variants iterate over keys in sorted order. `json` and `jsonc`
 * default to `ordered_json` and `ordered_jsonc`, respectively.
 *
 * By default, failing operations throw exceptions when compiler exceptions
 * are enabled. GCC, Clang and MSVC automatically enable JSONC_NO_EXCEPTION
 * when compiler exceptions are disabled. Define JSONC_USE_EXPECTED explicitly
 * before including this header to return std::expected-based results instead;
 * it also enables JSONC_NO_EXCEPTION. With JSONC_NO_EXCEPTION alone, parse
 * returns std::optional; other reported errors terminate the process.
 * Validate before ASCII dump.
 * Define JSONC_EXPECTED_NO_DETAIL_INFO with JSONC_USE_EXPECTED to return only
 * the error category rather than an owned diagnostic message.
 * Use the same configuration macros and compiler exception settings in all
 * translation units that use these types.
 * @see detail::basic_jsonc
 * @{
 */
/// JSON values with insertion-ordered and key-sorted objects.
using ordered_json = basic_ordered_json<>;
using sorted_json  = basic_sorted_json<>;
using json         = ordered_json;

/// JSONC values with insertion-ordered and key-sorted objects.
using ordered_jsonc = basic_ordered_jsonc<>;
using sorted_jsonc  = basic_sorted_jsonc<>;
using jsonc         = ordered_jsonc;
/// @}

} // namespace sculk::jsonc
