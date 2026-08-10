// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_IDENTITYREGISTERS_H
#define HUGEGPU_KEXT_DEVICE_IDENTITYREGISTERS_H

#include "kext/device/DeviceState.h"

#include <stddef.h>
#include <stdint.h>

namespace hugegpu {

constexpr size_t kIdentityReadSampleCount = 3;

enum class IdentityRegister : uint8_t {
    Boot0 = 0,
    Boot1,
};

struct IdentityRegisterMetadata {
    IdentityRegister reg;
    uint32_t offsetBytes;
    uint8_t widthBytes;
    DeviceState minimumState;
    uint8_t repeatedReadRequired;
    const char *name;
    const char *sourceReference;
};

const IdentityRegisterMetadata *identityRegisterMetadata(size_t *count);
const IdentityRegisterMetadata *findIdentityRegister(uint64_t offsetBytes,
                                                     uint8_t widthBytes,
                                                     DeviceState state);

} // namespace hugegpu

#endif
