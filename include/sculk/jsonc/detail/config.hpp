// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

// Source of truth for the project version and C++ ABI namespace.
#define JSONC_VERSION_MAJOR 2
#define JSONC_VERSION_MINOR 3
#define JSONC_VERSION_PATCH 0

#if !defined(JSONC_NO_EXCEPTION) && !defined(__cpp_exceptions) && !defined(__EXCEPTIONS) && !defined(_CPPUNWIND)                                     \
    && (defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER))
#define JSONC_NO_EXCEPTION
#endif

#ifdef JSONC_USE_EXPECTED
#ifndef JSONC_NO_EXCEPTION
#define JSONC_NO_EXCEPTION
#endif
#ifdef JSONC_EXPECTED_NO_DETAIL_INFO
#define JSONC_DETAIL_ABI_ERROR_MODE _expected_code
#else
#define JSONC_DETAIL_ABI_ERROR_MODE _expected
#endif
#elif defined(JSONC_NO_EXCEPTION)
#define JSONC_DETAIL_ABI_ERROR_MODE _no_exception
#else
#define JSONC_DETAIL_ABI_ERROR_MODE
#endif

#define JSONC_DETAIL_ABI_JOIN_IMPL(a, b)                   a##b
#define JSONC_DETAIL_ABI_JOIN(a, b)                        JSONC_DETAIL_ABI_JOIN_IMPL(a, b)
#define JSONC_DETAIL_ABI_VERSION_IMPL(major, minor, patch) abi_v##major##_##minor##_##patch
#define JSONC_DETAIL_ABI_VERSION(major, minor, patch)      JSONC_DETAIL_ABI_VERSION_IMPL(major, minor, patch)
#define JSONC_DETAIL_ABI_NAMESPACE                                                                                                                   \
    JSONC_DETAIL_ABI_JOIN(JSONC_DETAIL_ABI_VERSION(JSONC_VERSION_MAJOR, JSONC_VERSION_MINOR, JSONC_VERSION_PATCH), JSONC_DETAIL_ABI_ERROR_MODE)
