// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOWORKLOOP_H
#define HUGEGPU_SHIM_IOKIT_IOWORKLOOP_H

// Mock-only stand-in for IOWorkLoop. The static workLoop() factory routes
// through hugegpu::shim so host mock tests can inject creation and
// addEventSource failures without touching production code.
//
// Host mock build only; see kext/shim/IOKit/IOTypes.h for the caveat.
// Reference: xnu/iokit/IOKit/IOWorkLoop.h.

#include "kext/shim/IOKit/IOTypes.h"
#include "kext/shim/libkern/OSObject.h"

class IOWorkLoop : public OSObject {
public:
    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOWorkLoop;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOWorkLoop;
    }

    static IOWorkLoop *workLoop();

    virtual IOReturn addEventSource(OSObject *source)
    {
        (void)source;
        return kIOReturnSuccess;
    }

    virtual void removeEventSource(OSObject *source)
    {
        (void)source;
    }
};

#endif
