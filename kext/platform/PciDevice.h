// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_PLATFORM_PCIDEVICE_H
#define HUGEGPU_KEXT_PLATFORM_PCIDEVICE_H

#include <stdint.h>

class IOService;
class IOPCIDevice;

namespace hugegpu {

class PciDevice {
public:
    PciDevice() = default;
    explicit PciDevice(IOPCIDevice *provider);

    // Rebind the wrapper to a validated provider. Must not be called while the
    // wrapper is open; the KDK StartupPlatform adapter calls this once during
    // provider validation, before any open attempt.
    void setProvider(IOPCIDevice *provider);

    bool open(IOService *owner);
    void close(IOService *owner);
    uint16_t readCommand() const;

    // Deliberately unavailable until the target KDK command/status access is
    // audited as required by docs/01-kext-skeleton-and-startup.md Section 26.3.
    bool commandMutationSupported() const
    {
        return false;
    }

private:
    IOPCIDevice *provider_ = nullptr;
    bool opened_ = false;
};

} // namespace hugegpu

#endif
