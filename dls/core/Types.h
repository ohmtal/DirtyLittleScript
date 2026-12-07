//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Types
//-----------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <vector>
#include <span>
#include <limits>

#if defined(_MSC_VER)
// Microsoft Visual Studio
#define FORCE_INLINE __forceinline
#define FORCE_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
// GCC and Clang
#define FORCE_INLINE inline __attribute__((always_inline))
#define FORCE_NOINLINE __attribute__((noinline))
#else
// Fallback
#define FORCE_INLINE inline
#define FORCE_NOINLINE
#endif

#ifndef DLS_MAX_LOCALS
#define DLS_MAX_LOCALS 16  //readonly local stack parameters
#endif

namespace DLS {
    // ------------------------------------------
    // lazy types
    // ------------------------------------------
    typedef uint8_t  U8;
    typedef uint16_t U16;
    typedef uint32_t U32;
    typedef uint64_t U64;
    typedef int32_t  S32;
    typedef float    F32;
    typedef int64_t  S64;
    typedef double   F64;

    struct Value;
    using ValueVector = std::vector<Value>;
    using ValueSpan   = std::span<Value>;

    struct Token;
    using TokenVector = std::vector<Token>;

    constexpr double NaN = std::numeric_limits<double>::quiet_NaN();

} //namespace
