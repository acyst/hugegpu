// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TESTS_MOCK_SHIMFAKES_H
#define HUGEGPU_TESTS_MOCK_SHIMFAKES_H

// Host mock-test doubles that subclass the mock-only IOKit shim classes
// (kext/shim). They inject open/config/addEventSource behavior and count
// release calls so host tests can verify real Kext code paths without touching
// hardware.

#include <IOKit/IOCommandGate.h>
#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/pci/IOPCIDevice.h>
#include <IOKit/pci/IOPCIFamilyDefinitions.h>

#include <stdint.h>

namespace hugegpu {
namespace test {

class FakeIOService final : public IOService {
public:
};

class FakeIOPCIDevice final : public IOPCIDevice {
public:
    bool openSucceeds = true;
    uint16_t vendorId = 0x10de;
    uint16_t commandValue = 0x0000;
    unsigned int openCount = 0;
    unsigned int closeCount = 0;

    bool open(IOService *owner) override
    {
        (void)owner;
        openCount++;
        return openSucceeds;
    }

    void close(IOService *owner) override
    {
        (void)owner;
        closeCount++;
    }

    uint16_t configRead16(uint8_t offset) override
    {
        if (offset == kIOPCIConfigVendorID) {
            return vendorId;
        }
        if (offset == kIOPCIConfigCommand) {
            return commandValue;
        }
        return 0;
    }
};

class FakeIOWorkLoop final : public IOWorkLoop {
public:
    IOReturn addResult = kIOReturnSuccess;
    unsigned int addCount = 0;
    unsigned int removeCount = 0;
    unsigned int releaseCount = 0;

    IOReturn addEventSource(OSObject *source) override
    {
        (void)source;
        addCount++;
        return addResult;
    }

    void removeEventSource(OSObject *source) override
    {
        (void)source;
        removeCount++;
    }

    void release() override
    {
        releaseCount++;
    }
};

class FakeIOCommandGate final : public IOCommandGate {
public:
    unsigned int releaseCount = 0;

    void release() override
    {
        releaseCount++;
    }
};

} // namespace test
} // namespace hugegpu

#endif
