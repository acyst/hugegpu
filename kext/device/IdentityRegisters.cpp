// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/IdentityRegisters.h"

namespace hugegpu {
namespace {

constexpr IdentityRegisterMetadata kIdentityRegisters[] = {
    {
        IdentityRegister::Boot0,
        0x000000U,
        4,
        DeviceState::Bar0Mapped,
        1,
        "BOOT0",
        "nouveau nvkm/engine/device/base.c:nvkm_device_ctor",
    },
    {
        IdentityRegister::Boot1,
        0x000004U,
        4,
        DeviceState::Bar0Mapped,
        1,
        "BOOT1",
        "nouveau nvkm/engine/device/base.c:nvkm_device_ctor",
    },
};

} // namespace

const IdentityRegisterMetadata *identityRegisterMetadata(size_t *count)
{
    if (count != nullptr) {
        *count = sizeof(kIdentityRegisters) / sizeof(kIdentityRegisters[0]);
    }
    return kIdentityRegisters;
}

const IdentityRegisterMetadata *findIdentityRegister(uint64_t offsetBytes,
                                                     uint8_t widthBytes,
                                                     DeviceState state)
{
    for (const IdentityRegisterMetadata &metadata : kIdentityRegisters) {
        if (metadata.offsetBytes == offsetBytes && metadata.widthBytes == widthBytes &&
            state == metadata.minimumState) {
            return &metadata;
        }
    }
    return nullptr;
}

} // namespace hugegpu
