// SPDX-License-Identifier: MIT
#pragma once

// ----- Compiler / attribute detection --------------------------------
#if defined(__GNUC__) || defined(__clang__)
#    define CORONET_LIKELY(x)   (__builtin_expect(!!(x), 1))
#    define CORONET_UNLIKELY(x) (__builtin_expect(!!(x), 0))
#    define CORONET_ALWAYS_INLINE __attribute__((always_inline)) inline
#    define CORONET_NOINLINE     __attribute__((noinline))
#    define CORONET_HOT          __attribute__((hot))
#    define CORONET_COLD         __attribute__((cold))
#    define CORONET_UNREACHABLE() __builtin_unreachable()
#else
#    define CORONET_LIKELY(x)   (x)
#    define CORONET_UNLIKELY(x) (x)
#    define CORONET_ALWAYS_INLINE inline
#    define CORONET_NOINLINE
#    define CORONET_HOT
#    define CORONET_COLD
#    define CORONET_UNREACHABLE() ((void)0)
#endif

// ----- Export macros (reserved for future shared-library builds) -----
#define CORONET_EXPORT
#define CORONET_LOCAL

// ----- Misc ----------------------------------------------------------
#define CORONET_DISALLOW_COPY(Cls)          \
    Cls(const Cls&)            = delete;    \
    Cls& operator=(const Cls&) = delete;

#define CORONET_DISALLOW_MOVE(Cls)          \
    Cls(Cls&&)            = delete;         \
    Cls& operator=(Cls&&) = delete;

#define CORONET_DEFAULT_MOVE(Cls)           \
    Cls(Cls&&)            noexcept = default; \
    Cls& operator=(Cls&&) noexcept = default;
