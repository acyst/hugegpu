// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "tests/support/TestHarness.h"

#include <stdint.h>
#include <string.h>

using hugegpu::DeviceState;
using hugegpu::DiagnosticAbiValidation;
using hugegpu::DiagnosticEventSnapshot;
using hugegpu::DiagnosticEventState;
using hugegpu::DiagnosticSnapshotInput;
using hugegpu::DiagnosticSnapshotStore;
using hugegpu::DiagnosticSnapshotStoreStatus;
using hugegpu::EventId;
using hugegpu::PciCommandSequence;
using hugegpu::buildDiagnosticSnapshot;
using hugegpu::nextDiagnosticSnapshotGeneration;
using hugegpu::saturatingIncrement;

namespace {

constexpr uint32_t syntheticBoot0(uint16_t chipset, uint8_t revision)
{
    return (static_cast<uint32_t>(chipset) << 20) | revision;
}

DiagnosticEventSnapshot validEvents()
{
    DiagnosticEventState events;
    events.recordTransition(EventId::StartEntered, DeviceState::Constructed);
    events.recordError(EventId::ProviderOpenFailed, DeviceState::ProviderValidated);
    events.recordError(EventId::ProviderOpenFailed, DeviceState::ProviderValidated);
    events.recordTransition(EventId::ShutdownEntered, DeviceState::Stopping);
    return events.snapshot();
}

DiagnosticSnapshotInput lifecycleInput()
{
    return {
        kHugeGpuDiagnosticModeLifecycleOnly,
        DeviceState::DiagnosticReady,
        validEvents(),
        PciCommandSequence{},
        HugeGpuDeviceIdentity{},
        0,
        UINT64_C(0x123456789abcdef0),
    };
}

DiagnosticSnapshotInput pciInput()
{
    DiagnosticSnapshotInput input = lifecycleInput();
    input.mode = kHugeGpuDiagnosticModePciSnapshot;
    input.commandSequence = PciCommandSequence{0x0004U, 0, 0};
    input.identity.pci.vendorId = 0x10deU;
    input.identity.pci.deviceId = 0x1e87U;
    return input;
}

DiagnosticSnapshotInput bar0Input()
{
    DiagnosticSnapshotInput input = pciInput();
    input.mode = kHugeGpuDiagnosticModeBar0Identity;
    input.commandSequence.commandAfterMemoryEnable = 0x0002U;
    input.identity.boot0 = syntheticBoot0(0x164U, 9);
    input.identity.boot1 = 0x00000001U;
    input.identity.chipset = 0x164U;
    input.identity.chipRevision = 9;
    input.bar0LengthBytes = 8;
    return input;
}

bool snapshotsEqual(const HugeGpuDiagnosticSnapshot &left,
                    const HugeGpuDiagnosticSnapshot &right)
{
    return memcmp(&left, &right, sizeof(left)) == 0;
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    DiagnosticEventState events;
    DiagnosticEventSnapshot eventSnapshot = events.snapshot();
    HG_EXPECT(context, eventSnapshot.firstErrorEventId == 0);
    HG_EXPECT(context, eventSnapshot.lastEventId == 0);
    HG_EXPECT(context, eventSnapshot.suppressedErrorCount == 0);
    HG_EXPECT(context,
              events.recordTransition(EventId::StartEntered, DeviceState::Constructed));
    HG_EXPECT(context,
              !events.recordTransition(EventId::ProviderOpenFailed,
                                       DeviceState::ProviderValidated));
    HG_EXPECT(context,
              !events.recordError(EventId::StartCompleted, DeviceState::SuperStarted));
    HG_EXPECT(context,
              !events.recordError(static_cast<EventId>(0xdeadbeefU),
                                  DeviceState::SuperStarted));
    HG_EXPECT(context,
              !events.recordError(EventId::ProviderOpenFailed,
                                  static_cast<DeviceState>(0xffffU)));
    HG_EXPECT(context,
              events.recordError(EventId::ProviderOpenFailed,
                                 DeviceState::ProviderValidated));
    HG_EXPECT(context,
              events.recordError(EventId::ProviderOpenFailed,
                                 DeviceState::ProviderValidated));
    HG_EXPECT(context,
              events.recordError(EventId::Bar0MapFailed, DeviceState::MemorySpaceEnabled));
    HG_EXPECT(context,
              events.recordError(EventId::Bar0MapFailed, DeviceState::MemorySpaceEnabled));
    eventSnapshot = events.snapshot();
    HG_EXPECT(context,
              eventSnapshot.firstErrorEventId ==
                  static_cast<uint32_t>(EventId::ProviderOpenFailed));
    HG_EXPECT(context,
              eventSnapshot.firstErrorDeviceState ==
                  static_cast<uint32_t>(DeviceState::ProviderValidated));
    HG_EXPECT(context,
              eventSnapshot.lastEventId == static_cast<uint32_t>(EventId::Bar0MapFailed));
    HG_EXPECT(context, eventSnapshot.suppressedErrorCount == 2);
    HG_EXPECT(context, saturatingIncrement(UINT32_MAX - 1U) == UINT32_MAX);
    HG_EXPECT(context, saturatingIncrement(UINT32_MAX) == UINT32_MAX);

    HugeGpuDiagnosticSnapshot lifecycle = {};
    HG_EXPECT(context,
              buildDiagnosticSnapshot(lifecycleInput(), &lifecycle) ==
                  DiagnosticAbiValidation::Valid);
    HG_EXPECT(context, lifecycle.header.size == sizeof(lifecycle));
    HG_EXPECT(context, lifecycle.header.version == HUGEGPU_DIAGNOSTIC_ABI_VERSION);
    HG_EXPECT(context, lifecycle.mode == kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, lifecycle.driverBuildId == UINT64_C(0x123456789abcdef0));
    HG_EXPECT(context, lifecycle.suppressedErrorCount == 1);

    HugeGpuDiagnosticSnapshot pci = {};
    HG_EXPECT(context,
              buildDiagnosticSnapshot(pciInput(), &pci) ==
                  DiagnosticAbiValidation::Valid);
    HG_EXPECT(context, pci.mode == kHugeGpuDiagnosticModePciSnapshot);
    HG_EXPECT(context, pci.identity.pci.vendorId == 0x10deU);
    HG_EXPECT(context, pci.identity.boot0 == 0);

    HugeGpuDiagnosticSnapshot bar0 = {};
    HG_EXPECT(context,
              buildDiagnosticSnapshot(bar0Input(), &bar0) ==
                  DiagnosticAbiValidation::Valid);
    HG_EXPECT(context, bar0.mode == kHugeGpuDiagnosticModeBar0Identity);
    HG_EXPECT(context, bar0.identity.boot0 == syntheticBoot0(0x164U, 9));
    HG_EXPECT(context, bar0.bar0LengthBytes == 8);

    HugeGpuDiagnosticSnapshot unchanged = lifecycle;
    DiagnosticSnapshotInput invalid = lifecycleInput();
    invalid.events.firstErrorDeviceState = UINT32_MAX;
    HG_EXPECT(context,
              buildDiagnosticSnapshot(invalid, &unchanged) ==
                  DiagnosticAbiValidation::InvalidEventState);
    HG_EXPECT(context, snapshotsEqual(unchanged, lifecycle));
    invalid = lifecycleInput();
    invalid.events.firstErrorEventId = 0;
    HG_EXPECT(context,
              buildDiagnosticSnapshot(invalid, &unchanged) ==
                  DiagnosticAbiValidation::InvalidEventState);
    HG_EXPECT(context, snapshotsEqual(unchanged, lifecycle));
    HG_EXPECT(context,
              buildDiagnosticSnapshot(lifecycleInput(), nullptr) ==
                  DiagnosticAbiValidation::NullInput);

    uint64_t nextGeneration = 0;
    HG_EXPECT(context, nextDiagnosticSnapshotGeneration(0, &nextGeneration));
    HG_EXPECT(context, nextGeneration == 1);
    HG_EXPECT(context,
              nextDiagnosticSnapshotGeneration(UINT64_MAX - 1U, &nextGeneration));
    HG_EXPECT(context, nextGeneration == UINT64_MAX);
    HG_EXPECT(context, !nextDiagnosticSnapshotGeneration(UINT64_MAX, &nextGeneration));
    HG_EXPECT(context, !nextDiagnosticSnapshotGeneration(0, nullptr));

    DiagnosticSnapshotStore store;
    HugeGpuDiagnosticSnapshot output = bar0;
    HG_EXPECT(context,
              store.query(&output) == DiagnosticSnapshotStoreStatus::NotPublished);
    HG_EXPECT(context, snapshotsEqual(output, bar0));
    HG_EXPECT(context,
              store.publish(lifecycle) == DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, store.published());
    HG_EXPECT(context, store.online());
    HG_EXPECT(context, store.generation() == 1);

    lifecycle.driverBuildId = 0;
    HG_EXPECT(context, store.query(&output) == DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, output.driverBuildId == UINT64_C(0x123456789abcdef0));
    const HugeGpuDiagnosticSnapshot firstPublished = output;

    HugeGpuDiagnosticSnapshot invalidSnapshot = pci;
    invalidSnapshot.header.size = 0;
    HG_EXPECT(context,
              store.publish(invalidSnapshot) ==
                  DiagnosticSnapshotStoreStatus::InvalidSnapshot);
    HG_EXPECT(context, store.generation() == 1);
    HG_EXPECT(context, store.query(&output) == DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, snapshotsEqual(output, firstPublished));

    HG_EXPECT(context, store.publish(pci) == DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, store.generation() == 2);
    HG_EXPECT(context, store.query(&output) == DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, snapshotsEqual(output, pci));
    HG_EXPECT(context,
              store.query(nullptr) == DiagnosticSnapshotStoreStatus::NullOutput);

    store.release();
    HG_EXPECT(context, !store.published());
    HG_EXPECT(context, store.online());
    HG_EXPECT(context, store.generation() == 2);
    output = bar0;
    HG_EXPECT(context,
              store.query(&output) == DiagnosticSnapshotStoreStatus::NotPublished);
    HG_EXPECT(context, snapshotsEqual(output, bar0));
    HG_EXPECT(context, store.publish(bar0) == DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, store.generation() == 3);

    store.withdraw();
    HG_EXPECT(context, !store.online());
    output = lifecycle;
    HG_EXPECT(context, store.query(&output) == DiagnosticSnapshotStoreStatus::Offline);
    HG_EXPECT(context, snapshotsEqual(output, lifecycle));
    HG_EXPECT(context, store.publish(pci) == DiagnosticSnapshotStoreStatus::Offline);
    HG_EXPECT(context, store.generation() == 3);
    store.release();
    HG_EXPECT(context, !store.published());
    HG_EXPECT(context, store.query(&output) == DiagnosticSnapshotStoreStatus::Offline);

    return context.finish("DiagnosticSnapshotTests");
}
