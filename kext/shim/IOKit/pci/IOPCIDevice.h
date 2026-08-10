// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_PCI_IOPCIDEVICE_H
#define HUGEGPU_SHIM_IOKIT_PCI_IOPCIDEVICE_H

// Mock-only stand-in for the IOPCIDevice surface used by the Kext sources.
// Host mock build only; never a KDK substitute. Host mock tests subclass this
// class to inject open/config behavior.
//
// Reference: iopcifamily/IOKit/pci/IOPCIDevice.h (configRead16, open, close).

#include "kext/shim/IOKit/IOService.h"
#include "kext/shim/IOKit/pci/IOPCIFamilyDefinitions.h"

#include <stdint.h>

class IOPCIDevice : public IOService {
public:
    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOPCIDevice;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOPCIDevice;
    }

    virtual bool open(IOService *owner)
    {
        (void)owner;
        return true;
    }

    virtual void close(IOService *owner)
    {
        (void)owner;
    }

    virtual uint16_t configRead16(uint8_t offset)
    {
        (void)offset;
        return 0;
    }
};

#endif
