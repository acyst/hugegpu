// SPDX-License-Identifier: GPL-2.0-only
#include "kext/platform/PciDevice.h"

#include <IOKit/IOService.h>
#include <IOKit/pci/IOPCIDevice.h>
#include <IOKit/pci/IOPCIFamilyDefinitions.h>

namespace hugegpu {

PciDevice::PciDevice(IOPCIDevice *provider)
    : provider_(provider)
{
}

void PciDevice::setProvider(IOPCIDevice *provider)
{
    provider_ = provider;
    opened_ = false;
}

bool PciDevice::open(IOService *owner)
{
    if (opened_ || provider_ == nullptr || owner == nullptr) {
        return false;
    }
    opened_ = provider_->open(owner);
    return opened_;
}

void PciDevice::close(IOService *owner)
{
    if (opened_ && provider_ != nullptr && owner != nullptr) {
        provider_->close(owner);
        opened_ = false;
    }
}

uint16_t PciDevice::readCommand() const
{
    if (!opened_ || provider_ == nullptr) {
        return 0xffffU;
    }
    return provider_->configRead16(kIOPCIConfigCommand);
}

} // namespace hugegpu
