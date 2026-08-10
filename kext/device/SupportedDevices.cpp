// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/SupportedDevices.h"

namespace hugegpu {
namespace {

// Source-confirmed entries from the pinned Mesa NVIDIA released-name table:
// mesa-nouveau/src/nouveau/headers/nvidia/g_nv_name_released.h. Subsystem
// restrictions are empty (0 = unrestricted) until the actual board's subsystem
// IDs are captured at Gate B. hardwareVerified is false until Gate B passes.
constexpr SupportedDeviceEntry kSupportedDevices[] = {
    {
        0x1e82,
        0,
        0,
        TuringChipset::Tu104,
        "GeForce RTX 2080",
        "mesa-nouveau/src/nouveau/headers/nvidia/g_nv_name_released.h:359",
        false,
    },
    {
        0x1e87,
        0,
        0,
        TuringChipset::Tu104,
        "GeForce RTX 2080",
        "mesa-nouveau/src/nouveau/headers/nvidia/g_nv_name_released.h:361",
        false,
    },
    {
        0x1e90,
        0,
        0,
        TuringChipset::Tu104,
        "GeForce RTX 2080",
        "mesa-nouveau/src/nouveau/headers/nvidia/g_nv_name_released.h:363",
        false,
    },
};

} // namespace

const SupportedDeviceEntry *lookupSupportedDevice(uint16_t deviceId)
{
    for (const SupportedDeviceEntry &entry : kSupportedDevices) {
        if (entry.deviceId == deviceId) {
            return &entry;
        }
    }
    return nullptr;
}

size_t supportedDeviceCount()
{
    return sizeof(kSupportedDevices) / sizeof(kSupportedDevices[0]);
}

DeviceMatchStatus matchSupportedDevice(const DeviceIdentity &identity)
{
    if (identity.pci.vendorId != 0x10deU) {
        return DeviceMatchStatus::NotNvidiaVendor;
    }

    const SupportedDeviceEntry *entry = lookupSupportedDevice(identity.pci.deviceId);
    if (entry == nullptr) {
        return DeviceMatchStatus::DeviceNotSupported;
    }

    if (entry->subsystemVendorId != 0 &&
        (identity.pci.subsystemVendorId != entry->subsystemVendorId ||
         identity.pci.subsystemDeviceId != entry->subsystemDeviceId)) {
        return DeviceMatchStatus::SubsystemMismatch;
    }

    const DecodedBoot0 decoded = decodeTuringBoot0(identity.boot0);
    if (decoded.status != IdentityDecodeStatus::Valid) {
        return DeviceMatchStatus::IdentityDecodeInvalid;
    }
    if (identity.chipset != decoded.chipset ||
        identity.chipRevision != decoded.chipRevision) {
        return DeviceMatchStatus::IdentitySelfInconsistent;
    }
    if (identity.chipset != entry->chipset) {
        return DeviceMatchStatus::ChipsetMismatch;
    }
    return DeviceMatchStatus::Valid;
}

} // namespace hugegpu
