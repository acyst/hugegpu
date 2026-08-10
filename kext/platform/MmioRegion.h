// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_PLATFORM_MMIOREGION_H
#define HUGEGPU_KEXT_PLATFORM_MMIOREGION_H

#include <stdint.h>

#include "kext/device/DeviceState.h"

class IOMemoryMap;

namespace hugegpu {

enum class MmioReadStatus : uint8_t {
    Success = 0,
    NotMapped,
    OutOfBounds,
    Misaligned,
    NotAllowlisted,
};

class MmioRegion {
public:
    MmioRegion(IOMemoryMap *map, uint64_t lengthBytes);
    ~MmioRegion();

    MmioRegion(const MmioRegion &) = delete;
    MmioRegion &operator=(const MmioRegion &) = delete;

    MmioReadStatus read32(uint64_t offset,
                          DeviceState state,
                          uint32_t *value) const;

private:
    IOMemoryMap *map_;
    uint64_t lengthBytes_;
};

} // namespace hugegpu

#endif
