// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOCOMMANDGATE_H
#define HUGEGPU_SHIM_IOKIT_IOCOMMANDGATE_H

// Mock-only stand-in for IOCommandGate. The static commandGate() factory
// routes through hugegpu::shim so host mock tests can inject creation
// failures. Host mock build only; see kext/shim/IOKit/IOTypes.h.
//
// Reference: xnu/iokit/IOKit/IOCommandGate.h.

#include "kext/shim/libkern/OSObject.h"

class IOService;

class IOCommandGate : public OSObject {
public:
    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOCommandGate;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOCommandGate;
    }

    static IOCommandGate *commandGate(IOService *owner);
};

#endif
