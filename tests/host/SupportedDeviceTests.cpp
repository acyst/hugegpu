// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/SupportedDevices.h"
#include "tests/support/TestHarness.h"

using hugegpu::DecodedBoot0;
using hugegpu::DeviceIdentity;
using hugegpu::DeviceMatchStatus;
using hugegpu::PciIdentityInput;
using hugegpu::SupportedDeviceEntry;
using hugegpu::TuringChipset;
using hugegpu::decodeTuringBoot0;
using hugegpu::lookupSupportedDevice;
using hugegpu::matchSupportedDevice;
using hugegpu::supportedDeviceCount;

namespace {

constexpr uint32_t syntheticBoot0(TuringChipset chipset, uint8_t revision)
{
    return (static_cast<uint32_t>(chipset) << 20) | revision;
}

DeviceIdentity rtx2080Identity()
{
    return {
        PciIdentityInput{0x10deU, 0x1e87U, 0, 0, 0, 0, 0, 3},
        syntheticBoot0(TuringChipset::Tu104, 0x01),
        0x00000001U,
        TuringChipset::Tu104,
        0x01,
    };
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    HG_EXPECT(context, supportedDeviceCount() == 3);

    const SupportedDeviceEntry *entry = lookupSupportedDevice(0x1e87U);
    HG_EXPECT(context, entry != nullptr);
    HG_EXPECT(context, entry->chipset == TuringChipset::Tu104);
    HG_EXPECT(context, entry->productName[0] == 'G');
    HG_EXPECT(context, entry->sourceReference[0] == 'm');
    HG_EXPECT(context, !entry->hardwareVerified);
    HG_EXPECT(context, lookupSupportedDevice(0x1e82U) != nullptr);
    HG_EXPECT(context, lookupSupportedDevice(0x1e90U) != nullptr);
    HG_EXPECT(context, lookupSupportedDevice(0x1e04U) == nullptr);
    HG_EXPECT(context, lookupSupportedDevice(0x1234U) == nullptr);

    const DeviceIdentity valid = rtx2080Identity();
    HG_EXPECT(context, matchSupportedDevice(valid) == DeviceMatchStatus::Valid);

    DeviceIdentity otherVendor = valid;
    otherVendor.pci.vendorId = 0x1002U;
    HG_EXPECT(context, matchSupportedDevice(otherVendor) == DeviceMatchStatus::NotNvidiaVendor);

    DeviceIdentity notSupported = valid;
    notSupported.pci.deviceId = 0x1e04U;
    HG_EXPECT(context,
              matchSupportedDevice(notSupported) == DeviceMatchStatus::DeviceNotSupported);

    DeviceIdentity wrongChipset = valid;
    wrongChipset.chipset = TuringChipset::Tu102;
    wrongChipset.boot0 = syntheticBoot0(TuringChipset::Tu102, 0x01);
    HG_EXPECT(context,
              matchSupportedDevice(wrongChipset) == DeviceMatchStatus::ChipsetMismatch);

    DeviceIdentity inaccessible = valid;
    inaccessible.boot0 = 0xffffffffU;
    HG_EXPECT(context,
              matchSupportedDevice(inaccessible) == DeviceMatchStatus::IdentityDecodeInvalid);

    DeviceIdentity inconsistent = valid;
    inconsistent.chipRevision++;
    HG_EXPECT(context,
              matchSupportedDevice(inconsistent) ==
                  DeviceMatchStatus::IdentitySelfInconsistent);

    DeviceIdentity boot1 = valid;
    boot1.boot1 = 0x00000002U;
    HG_EXPECT(context, matchSupportedDevice(boot1) == DeviceMatchStatus::Valid);

    return context.finish("SupportedDeviceTests");
}
