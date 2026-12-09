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
 * By default, failing operations throw exceptions. Define JSONC_USE_EXPECTED
 * before including this header to return std::expected-based results instead;
 * it also enables JSONC_NO_EXCEPTION. With JSONC_NO_EXCEPTION alone, parse
 * returns std::optional; other reported errors terminate the process.
 * Validate before ASCII dump.
 * Define JSONC_EXPECTED_NO_DETAIL_INFO with JSONC_USE_EXPECTED to return only
 * the error category rather than an owned diagnostic message.
 * JSONC_USE_TSL_ORDERED_MAP selects the optional ordered-object backend and
 * requires the tsl::ordered_map headers to be available.
 * Use the same configuration macros in all translation units that exchange
 * these types.
 * @see detail::basic_jsonc
 * @{
 */
/// JSON value with key-sorted objects and no comment storage.
using json = detail::basic_jsonc<false, false>;
/// JSON value with insertion-ordered objects and no comment storage.
using ordered_json = detail::basic_jsonc<true, false>;

/// JSONC value with key-sorted objects and comment storage.
using jsonc = detail::basic_jsonc<false, true>;
/// JSONC value with insertion-ordered objects and comment storage.
using ordered_jsonc = detail::basic_jsonc<true, true>;
/// @}

} // namespace sculk::jsonc
