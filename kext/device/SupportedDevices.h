// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_SUPPORTEDDEVICES_H
#define HUGEGPU_KEXT_DEVICE_SUPPORTEDDEVICES_H

#include "kext/device/DeviceIdentity.h"

#include <stddef.h>
#include <stdint.h>

namespace hugegpu {

struct SupportedDeviceEntry {
    uint16_t deviceId;
    uint16_t subsystemVendorId;
    uint16_t subsystemDeviceId;
    TuringChipset chipset;
    const char *productName;
    const char *sourceReference;
    bool hardwareVerified;
};

enum class DeviceMatchStatus : uint8_t {
    Valid = 0,
    NotNvidiaVendor,
    DeviceNotSupported,
    SubsystemMismatch,
    ChipsetMismatch,
    IdentityDecodeInvalid,
    IdentitySelfInconsistent,
};

const SupportedDeviceEntry *lookupSupportedDevice(uint16_t deviceId);
size_t supportedDeviceCount();
DeviceMatchStatus matchSupportedDevice(const DeviceIdentity &identity);

} // namespace hugegpu

#endif
