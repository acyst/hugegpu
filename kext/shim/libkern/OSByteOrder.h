// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_LIBKERN_OSBYTEORDER_H
#define HUGEGPU_SHIM_LIBKERN_OSBYTEORDER_H

// Mock-only stand-in for the little-endian MMIO read helper and the I/O
// ordering barrier used by kext/platform/MmioRegion.cpp. Host mock build only;
// see kext/shim/IOKit/IOTypes.h for the caveat.
//
// Reference: xnu/libkern/libkern/OSByteOrder.h (_OSReadInt32).

#include <stdint.h>

inline uint32_t OSReadLittleInt32(const volatile void *base, uintptr_t byteOffset)
{
    const auto *bytes = static_cast<const volatile uint8_t *>(base) + byteOffset;
    return static_cast<uint32_t>(bytes[0]) |
           (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) |
           (static_cast<uint32_t>(bytes[3]) << 24);
}

inline void OSSynchronizeIO()
{
}

#endif
