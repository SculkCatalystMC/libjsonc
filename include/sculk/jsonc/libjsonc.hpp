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

/**
 * @name Public JSON and JSONC value types
 * Each alias exposes the same value operations with a different object ordering
 * and comment policy. The ordered variants preserve insertion order; the
 * non-ordered variants iterate over keys in sorted order.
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
 * JSONC_USE_TSL_ORDERED_MAP selects the optional ordered-object backend and
 * requires the tsl::ordered_map headers to be available.
 * Use the same configuration macros and compiler exception settings in all
 * translation units that use these types.
 * @see detail::basic_jsonc
 * @{
 */
/// JSON values with insertion-ordered, flat-sorted, and node-sorted objects.
using ordered_hash_json = detail::basic_jsonc<true, false, false>;
using sorted_flat_json  = detail::basic_jsonc<false, false, false>;
using sorted_node_json  = detail::basic_jsonc<false, false, true>;
using json              = sorted_flat_json;
using ordered_json      = ordered_hash_json;

/// JSONC values with insertion-ordered, flat-sorted, and node-sorted objects.
using ordered_hash_jsonc = detail::basic_jsonc<true, true, false>;
using sorted_flat_jsonc  = detail::basic_jsonc<false, true, false>;
using sorted_node_jsonc  = detail::basic_jsonc<false, true, true>;
using jsonc              = sorted_flat_jsonc;
using ordered_jsonc      = ordered_hash_jsonc;
/// @}

} // namespace sculk::jsonc
