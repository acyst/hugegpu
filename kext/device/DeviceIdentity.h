// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_DEVICEIDENTITY_H
#define HUGEGPU_KEXT_DEVICE_DEVICEIDENTITY_H

#include "kext/device/IdentityRegisters.h"

#include <stdint.h>

namespace hugegpu {

enum class TuringChipset : uint16_t {
    Unknown = 0,
    Tu102 = 0x162,
    Tu104 = 0x164,
    Tu106 = 0x166,
    Tu117 = 0x167,
    Tu116 = 0x168,
};

enum class IdentityDecodeStatus : uint8_t {
    Valid = 0,
    DeviceInaccessible,
    UnsupportedChipset,
};

struct DecodedBoot0 {
    uint32_t rawBoot0;
    TuringChipset chipset;
    uint8_t chipRevision;
    IdentityDecodeStatus status;
};

struct PciIdentityInput {
    uint16_t vendorId;
    uint16_t deviceId;
    uint16_t subsystemVendorId;
    uint16_t subsystemDeviceId;
    uint8_t revisionId;
    uint8_t programmingInterface;
    uint8_t subclass;
    uint8_t baseClass;
};

struct DeviceIdentity {
    PciIdentityInput pci;
    uint32_t boot0;
    uint32_t boot1;
    TuringChipset chipset;
    uint8_t chipRevision;
};

enum class IdentityReadValidation : uint8_t {
    Valid = 0,
    AllOnes,
    Unstable,
    UnsupportedChipset,
};

struct IdentityReadSamples {
    uint32_t boot0[kIdentityReadSampleCount];
    uint32_t boot1[kIdentityReadSampleCount];
};

struct IdentityReadResult {
    IdentityReadValidation status;
    uint8_t reserved0;
    uint16_t reserved1;
    uint32_t boot0;
    uint32_t boot1;
    DecodedBoot0 decodedBoot0;
};

DecodedBoot0 decodeTuringBoot0(uint32_t boot0);
const char *turingChipsetName(TuringChipset chipset);
bool identityMatchesExpectedChipset(const DeviceIdentity &identity,
                                    TuringChipset expectedChipset);
IdentityReadResult validateIdentityReadSamples(const IdentityReadSamples &samples);

} // namespace hugegpu

#endif
