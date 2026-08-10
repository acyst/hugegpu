// SPDX-License-Identifier: GPL-2.0-only
#include "kext/platform/MmioRegion.h"

#include "kext/device/IdentityRegisters.h"

#include <IOKit/IOLib.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/OSByteOrder.h>

namespace hugegpu {

MmioRegion::MmioRegion(IOMemoryMap *map, uint64_t lengthBytes)
    : map_(map), lengthBytes_(lengthBytes)
{
    if (map_ != nullptr) {
        map_->retain();
    }
}

MmioRegion::~MmioRegion()
{
    if (map_ != nullptr) {
        map_->release();
    }
}

MmioReadStatus MmioRegion::read32(uint64_t offset,
                                  DeviceState state,
                                  uint32_t *value) const
{
    if (map_ == nullptr || value == nullptr) {
        return MmioReadStatus::NotMapped;
    }
    if ((offset & 0x03U) != 0) {
        return MmioReadStatus::Misaligned;
    }
    if (offset > lengthBytes_ || lengthBytes_ - offset < sizeof(uint32_t)) {
        return MmioReadStatus::OutOfBounds;
    }
    if (findIdentityRegister(offset, sizeof(uint32_t), state) == nullptr) {
        return MmioReadStatus::NotAllowlisted;
    }

    auto *base = reinterpret_cast<volatile void *>(map_->getVirtualAddress());
    *value = OSReadLittleInt32(base, static_cast<uintptr_t>(offset));
    OSSynchronizeIO();
    return MmioReadStatus::Success;
}

} // namespace hugegpu
