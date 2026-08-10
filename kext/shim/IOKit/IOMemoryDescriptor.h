// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOMEMORYDESCRIPTOR_H
#define HUGEGPU_SHIM_IOKIT_IOMEMORYDESCRIPTOR_H

// Mock-only stand-in for IOMemoryMap / IOMemoryDescriptor as used by
// kext/platform/MmioRegion.cpp. Host mock build only; see
// kext/shim/IOKit/IOTypes.h for the caveat.
//
// Reference: xnu/iokit/IOKit/IOMemoryDescriptor.h.

#include "kext/shim/IOKit/IOTypes.h"
#include "kext/shim/libkern/OSObject.h"

class IOMemoryMap : public OSObject {
public:
    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOMemoryMap;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOMemoryMap;
    }

    virtual IOVirtualAddress getVirtualAddress() const
    {
        return 0;
    }

    virtual IOByteCount getLength() const
    {
        return 0;
    }
};

class IOMemoryDescriptor : public OSObject {
public:
    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOMemoryDescriptor;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOMemoryDescriptor;
    }
};

#endif
