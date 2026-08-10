// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/DeviceIdentity.h"

namespace hugegpu {

DecodedBoot0 decodeTuringBoot0(uint32_t boot0)
{
    DecodedBoot0 decoded = {
        boot0,
        TuringChipset::Unknown,
        static_cast<uint8_t>(boot0 & 0xffU),
        IdentityDecodeStatus::UnsupportedChipset,
    };

    if (boot0 == 0xffffffffU) {
        decoded.status = IdentityDecodeStatus::DeviceInaccessible;
        return decoded;
    }

    const uint16_t chipset = static_cast<uint16_t>((boot0 & 0x1ff00000U) >> 20);
    switch (chipset) {
    case static_cast<uint16_t>(TuringChipset::Tu102):
        decoded.chipset = TuringChipset::Tu102;
        break;
    case static_cast<uint16_t>(TuringChipset::Tu104):
        decoded.chipset = TuringChipset::Tu104;
        break;
    case static_cast<uint16_t>(TuringChipset::Tu106):
        decoded.chipset = TuringChipset::Tu106;
        break;
    case static_cast<uint16_t>(TuringChipset::Tu117):
        decoded.chipset = TuringChipset::Tu117;
        break;
    case static_cast<uint16_t>(TuringChipset::Tu116):
        decoded.chipset = TuringChipset::Tu116;
        break;
    default:
        return decoded;
    }

    decoded.status = IdentityDecodeStatus::Valid;
    return decoded;
}

const char *turingChipsetName(TuringChipset chipset)
{
    switch (chipset) {
    case TuringChipset::Tu102:
        return "TU102";
    case TuringChipset::Tu104:
        return "TU104";
    case TuringChipset::Tu106:
        return "TU106";
    case TuringChipset::Tu117:
        return "TU117";
    case TuringChipset::Tu116:
        return "TU116";
    case TuringChipset::Unknown:
    default:
        return "Unknown";
    }
}

bool identityMatchesExpectedChipset(const DeviceIdentity &identity,
                                    TuringChipset expectedChipset)
{
    const DecodedBoot0 decoded = decodeTuringBoot0(identity.boot0);
    return identity.pci.vendorId == 0x10deU &&
           decoded.status == IdentityDecodeStatus::Valid &&
           decoded.chipset == identity.chipset &&
           decoded.chipRevision == identity.chipRevision &&
           identity.chipset == expectedChipset;
}

IdentityReadResult validateIdentityReadSamples(const IdentityReadSamples &samples)
{
    IdentityReadResult result = {
        IdentityReadValidation::Valid,
        0,
        0,
        samples.boot0[0],
        samples.boot1[0],
        decodeTuringBoot0(samples.boot0[0]),
    };

    for (size_t index = 0; index < kIdentityReadSampleCount; index++) {
        if (samples.boot0[index] == 0xffffffffU ||
            samples.boot1[index] == 0xffffffffU) {
            result.status = IdentityReadValidation::AllOnes;
            return result;
        }
    }

    for (size_t index = 1; index < kIdentityReadSampleCount; index++) {
        if (samples.boot0[index] != result.boot0 || samples.boot1[index] != result.boot1) {
            result.status = IdentityReadValidation::Unstable;
            return result;
        }
    }

    if (result.decodedBoot0.status != IdentityDecodeStatus::Valid) {
        result.status = IdentityReadValidation::UnsupportedChipset;
    }
    return result;
}

} // namespace hugegpu
