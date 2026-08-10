// SPDX-License-Identifier: GPL-2.0-only
#include "shared/abi/DiagnosticAbi.h"
#include "kext/diagnostics/DiagnosticAbiValidation.h"
#include "kext/diagnostics/EventIds.h"
#include "kext/device/DeviceState.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <type_traits>

using hugegpu::DiagnosticAbiValidation;
using hugegpu::validateDiagnosticHeader;
using hugegpu::validateDiagnosticSnapshot;

namespace {

constexpr uint32_t syntheticBoot0(uint16_t chipset, uint8_t revision)
{
    return (static_cast<uint32_t>(chipset) << 20) | revision;
}

HugeGpuDiagnosticSnapshot validSnapshot(uint32_t mode)
{
    HugeGpuDiagnosticSnapshot snapshot = {};
    snapshot.header.size = sizeof(snapshot);
    snapshot.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    snapshot.mode = mode;
    return snapshot;
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    HG_EXPECT(context, HUGEGPU_DIAGNOSTIC_ABI_VERSION == 1U);
    HG_EXPECT(context, sizeof(HugeGpuDiagnosticHeader) == 8);
    HG_EXPECT(context, sizeof(HugeGpuDiagnosticMode) == 4);
    HG_EXPECT(context, sizeof(HugeGpuPciIdentity) == 16);
    HG_EXPECT(context, sizeof(HugeGpuDeviceIdentity) == 32);
    HG_EXPECT(context, sizeof(HugeGpuDiagnosticSnapshot) == 120);
    HG_EXPECT(context, alignof(HugeGpuDiagnosticSnapshot) == 8);
    HG_EXPECT(context, offsetof(HugeGpuDiagnosticSnapshot, header) == 0);
    HG_EXPECT(context, offsetof(HugeGpuDiagnosticSnapshot, mode) == 8);
    HG_EXPECT(context, offsetof(HugeGpuDiagnosticSnapshot, identity) == 36);
    HG_EXPECT(context, offsetof(HugeGpuDiagnosticSnapshot, bar0LengthBytes) == 72);
    HG_EXPECT(context, offsetof(HugeGpuDiagnosticSnapshot, reserved1) == 88);
    HG_EXPECT(context, std::is_standard_layout<HugeGpuDiagnosticSnapshot>::value);
    HG_EXPECT(context, std::is_trivially_copyable<HugeGpuDiagnosticSnapshot>::value);

    const HugeGpuDiagnosticSnapshot zero = {};
    HG_EXPECT(context, zero.header.reserved0 == 0);
    HG_EXPECT(context, zero.reserved0 == 0);
    HG_EXPECT(context, zero.identity.pci.reserved0 == 0);
    HG_EXPECT(context, zero.identity.reserved0 == 0);
    HG_EXPECT(context, zero.reserved1[0] == 0);
    HG_EXPECT(context, zero.reserved1[3] == 0);

    HG_EXPECT(context, static_cast<uint32_t>(hugegpu::EventId::StartEntered) == 0x0100U);
    HG_EXPECT(context,
              static_cast<uint32_t>(hugegpu::EventId::ServiceRegistered) == 0x0102U);
    HG_EXPECT(context,
              static_cast<uint32_t>(hugegpu::EventId::PciSnapshotRejected) == 0x0304U);
    HG_EXPECT(context,
              static_cast<uint32_t>(hugegpu::EventId::IdentityReadAllOnes) == 0x0501U);
    HG_EXPECT(context,
              static_cast<uint32_t>(hugegpu::EventId::DiagnosticAbiRejected) == 0x0700U);

    HugeGpuDiagnosticSnapshot snapshot =
        validSnapshot(kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) == DiagnosticAbiValidation::Valid);

    snapshot.header.version++;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::UnsupportedVersion);
    snapshot.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    snapshot.header.size--;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) == DiagnosticAbiValidation::SizeMismatch);
    snapshot.header.size = sizeof(snapshot);
    snapshot.header.reserved0 = 1;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ReservedNotZero);
    snapshot.header.reserved0 = 0;
    snapshot.mode = kHugeGpuDiagnosticModeBar0Identity + 1U;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) == DiagnosticAbiValidation::InvalidMode);
    snapshot.mode = kHugeGpuDiagnosticModeLifecycleOnly;
    snapshot.deviceState = static_cast<uint32_t>(hugegpu::DeviceState::Stopped) + 1U;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::InvalidDeviceState);
    snapshot.deviceState = static_cast<uint32_t>(hugegpu::DeviceState::DiagnosticReady);

    snapshot.reserved0 = 1;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ReservedNotZero);
    snapshot.reserved0 = 0;
    snapshot.identity.pci.reserved0 = 1;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ReservedNotZero);
    snapshot.identity.pci.reserved0 = 0;
    snapshot.identity.reserved0 = 1;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ReservedNotZero);
    snapshot.identity.reserved0 = 0;
    snapshot.reserved1[3] = 1;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ReservedNotZero);
    snapshot.reserved1[3] = 0;

    snapshot.identity.identityFlags = 1;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ReservedNotZero);
    snapshot.identity.identityFlags = 0;
    snapshot.bar0LengthBytes = 8;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(snapshot) ==
                  DiagnosticAbiValidation::ModeDataNotZero);

    HugeGpuDiagnosticSnapshot pci = validSnapshot(kHugeGpuDiagnosticModePciSnapshot);
    pci.identity.pci.vendorId = 0x10deU;
    HG_EXPECT(context, validateDiagnosticSnapshot(pci) == DiagnosticAbiValidation::Valid);
    pci.commandAfterBusMasterDisable = 0x0004U;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(pci) == DiagnosticAbiValidation::BusMasterEnabled);
    pci.commandAfterBusMasterDisable = 0;
    pci.commandAtOpen = 0x0002U;
    pci.commandAfterBusMasterDisable = 0;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(pci) ==
                  DiagnosticAbiValidation::InvalidCommandSequence);
    pci.commandAtOpen = 0;
    pci.commandAfterMemoryEnable = 0x0002U;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(pci) ==
                  DiagnosticAbiValidation::ModeDataNotZero);
    pci.commandAfterMemoryEnable = 0;
    pci.identity.boot0 = syntheticBoot0(0x164U, 1);
    HG_EXPECT(context,
              validateDiagnosticSnapshot(pci) ==
                  DiagnosticAbiValidation::ModeDataNotZero);

    HugeGpuDiagnosticSnapshot bar0 = validSnapshot(kHugeGpuDiagnosticModeBar0Identity);
    bar0.commandAtOpen = 0x0004U;
    bar0.commandAfterBusMasterDisable = 0;
    bar0.commandAfterMemoryEnable = 0x0002U;
    bar0.identity.pci.vendorId = 0x10deU;
    bar0.identity.pci.deviceId = 0x1e87U;
    bar0.identity.boot0 = syntheticBoot0(0x164U, 9);
    bar0.identity.chipset = 0x164U;
    bar0.identity.chipRevision = 9;
    bar0.bar0LengthBytes = 8;
    HG_EXPECT(context, validateDiagnosticSnapshot(bar0) == DiagnosticAbiValidation::Valid);
    bar0.commandAfterMemoryEnable = 0;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(bar0) ==
                  DiagnosticAbiValidation::InvalidCommandSequence);
    bar0.commandAfterMemoryEnable = 0x0002U;
    bar0.bar0LengthBytes = 7;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(bar0) == DiagnosticAbiValidation::InvalidBarRange);
    bar0.bar0LengthBytes = 8;
    bar0.identity.chipRevision++;
    HG_EXPECT(context,
              validateDiagnosticSnapshot(bar0) == DiagnosticAbiValidation::InvalidIdentity);

    HugeGpuDiagnosticHeader header = {};
    header.size = sizeof(header);
    header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    HG_EXPECT(context,
              validateDiagnosticHeader(&header, sizeof(header), sizeof(header)) ==
                  DiagnosticAbiValidation::Valid);
    HG_EXPECT(context,
              validateDiagnosticHeader(nullptr, sizeof(header), sizeof(header)) ==
                  DiagnosticAbiValidation::NullInput);
    HG_EXPECT(context,
              validateDiagnosticHeader(&header, sizeof(header) - 1U, sizeof(header)) ==
                  DiagnosticAbiValidation::Truncated);
    HG_EXPECT(context,
              validateDiagnosticHeader(&header, sizeof(header), sizeof(header) + 1U) ==
                  DiagnosticAbiValidation::SizeMismatch);
    HG_EXPECT(context,
              validateDiagnosticHeader(&header, sizeof(header) + 1U, sizeof(header)) ==
                  DiagnosticAbiValidation::SizeMismatch);

    uint8_t unalignedStorage[sizeof(header) + 1U] = {};
    memcpy(&unalignedStorage[1], &header, sizeof(header));
    HG_EXPECT(context,
              validateDiagnosticHeader(&unalignedStorage[1],
                                       sizeof(header),
                                       sizeof(header)) == DiagnosticAbiValidation::Valid);

    return context.finish("DiagnosticAbiTests");
}
