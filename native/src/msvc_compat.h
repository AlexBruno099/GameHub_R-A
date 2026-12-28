/* Force-included in melonDS and its consumers when building with MSVC.
 * Maps the GCC extensions used by the pinned revision to MSVC equivalents. */
#pragma once

#include <intrin.h>

/* The attributes in use are inlining, packing and alignment hints. */
#define __attribute__(attributes)
#define __attribute(attributes)

#define __builtin_unreachable() __assume(0)

static __forceinline int __builtin_ctz(unsigned int value)
{
    unsigned long index;
    _BitScanForward(&index, value);
    return (int)index;
}

static __forceinline int __builtin_ctzll(unsigned long long value)
{
    unsigned long index;
    _BitScanForward64(&index, value);
    return (int)index;
}

static __forceinline int __builtin_clzll(unsigned long long value)
{
    unsigned long index;
    _BitScanReverse64(&index, value);
    return 63 - (int)index;
}
