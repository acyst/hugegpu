// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/DeviceState.h"
#include "tests/support/TestHarness.h"

using hugegpu::DeviceState;
using hugegpu::DeviceStateMachine;
using hugegpu::StartupError;
using hugegpu::isKnownDeviceState;

namespace {

constexpr DeviceState kStartupStates[] = {
    DeviceState::Constructed,
    DeviceState::SuperStarted,
    DeviceState::ProviderValidated,
    DeviceState::ProviderOpened,
    DeviceState::WorkLoopReady,
    DeviceState::BusMasterDisabled,
    DeviceState::PciSnapshotReady,
    DeviceState::MemorySpaceEnabled,
    DeviceState::Bar0Mapped,
    DeviceState::IdentityKnown,
    DeviceState::DiagnosticReady,
    DeviceState::Registered,
};

DeviceStateMachine machineAt(DeviceState target)
{
    DeviceStateMachine machine;
    for (size_t index = 1; index < sizeof(kStartupStates) / sizeof(kStartupStates[0]);
         index++) {
        if (static_cast<uint16_t>(kStartupStates[index]) >
            static_cast<uint16_t>(target)) {
            break;
        }
        machine.transition(kStartupStates[index]);
    }
    return machine;
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;
    DeviceStateMachine machine;

    HG_EXPECT(context, machine.state() == DeviceState::Constructed);
    HG_EXPECT(context, isKnownDeviceState(static_cast<uint32_t>(DeviceState::Constructed)));
    HG_EXPECT(context, isKnownDeviceState(static_cast<uint32_t>(DeviceState::Stopped)));
    HG_EXPECT(context,
              !isKnownDeviceState(static_cast<uint32_t>(DeviceState::Stopped) + 1U));
    HG_EXPECT(context, machine.transition(DeviceState::SuperStarted));
    HG_EXPECT(context, machine.transition(DeviceState::ProviderValidated));
    HG_EXPECT(context, machine.transition(DeviceState::ProviderOpened));
    HG_EXPECT(context, machine.transition(DeviceState::WorkLoopReady));
    HG_EXPECT(context, machine.transition(DeviceState::BusMasterDisabled));
    HG_EXPECT(context, machine.transition(DeviceState::PciSnapshotReady));
    HG_EXPECT(context, machine.transition(DeviceState::MemorySpaceEnabled));
    HG_EXPECT(context, machine.transition(DeviceState::Bar0Mapped));
    HG_EXPECT(context, machine.transition(DeviceState::IdentityKnown));
    HG_EXPECT(context, machine.transition(DeviceState::DiagnosticReady));
    HG_EXPECT(context, machine.transition(DeviceState::Registered));
    HG_EXPECT(context, machine.beginShutdown());
    HG_EXPECT(context, machine.transition(DeviceState::Quiesced));
    HG_EXPECT(context, machine.transition(DeviceState::ResourcesReleased));
    HG_EXPECT(context, machine.transition(DeviceState::Stopped));
    HG_EXPECT(context, machine.beginShutdown());
    HG_EXPECT(context, machine.state() == DeviceState::Stopped);

    for (DeviceState state : kStartupStates) {
        DeviceStateMachine stopping = machineAt(state);
        HG_EXPECT(context, stopping.state() == state);
        HG_EXPECT(context, stopping.beginShutdown());
        HG_EXPECT(context, stopping.state() == DeviceState::Stopping);
        HG_EXPECT(context, stopping.beginShutdown());
        HG_EXPECT(context, stopping.state() == DeviceState::Stopping);
    }

    DeviceStateMachine invalid;
    HG_EXPECT(context, !invalid.transition(DeviceState::ProviderOpened));
    HG_EXPECT(context, invalid.state() == DeviceState::Constructed);
    HG_EXPECT(context, invalid.firstError() == StartupError::InvalidTransition);
    invalid.preserveError(StartupError::None);
    HG_EXPECT(context, invalid.firstError() == StartupError::InvalidTransition);
    invalid.preserveError(StartupError::ProviderOpenFailed);
    HG_EXPECT(context, invalid.firstError() == StartupError::InvalidTransition);
    HG_EXPECT(context, invalid.beginShutdown());
    HG_EXPECT(context, invalid.state() == DeviceState::Stopping);

    DeviceStateMachine workLoopFailure = machineAt(DeviceState::ProviderOpened);
    workLoopFailure.preserveError(StartupError::WorkLoopCreationFailed);
    HG_EXPECT(context,
              workLoopFailure.firstError() == StartupError::WorkLoopCreationFailed);

    DeviceStateMachine lifecycleOnly;
    HG_EXPECT(context, lifecycleOnly.transition(DeviceState::SuperStarted));
    HG_EXPECT(context, lifecycleOnly.transition(DeviceState::ProviderValidated));
    HG_EXPECT(context, lifecycleOnly.transition(DeviceState::ProviderOpened));
    HG_EXPECT(context, lifecycleOnly.transition(DeviceState::WorkLoopReady));
    HG_EXPECT(context, lifecycleOnly.transitionLifecycleDiagnosticReady());
    HG_EXPECT(context, lifecycleOnly.state() == DeviceState::DiagnosticReady);
    HG_EXPECT(context, lifecycleOnly.transition(DeviceState::Registered));

    DeviceStateMachine invalidLifecycle;
    HG_EXPECT(context, !invalidLifecycle.transitionLifecycleDiagnosticReady());
    HG_EXPECT(context, invalidLifecycle.state() == DeviceState::Constructed);
    HG_EXPECT(context, invalidLifecycle.firstError() == StartupError::InvalidTransition);

    DeviceStateMachine pciSnapshot;
    HG_EXPECT(context, pciSnapshot.transition(DeviceState::SuperStarted));
    HG_EXPECT(context, pciSnapshot.transition(DeviceState::ProviderValidated));
    HG_EXPECT(context, pciSnapshot.transition(DeviceState::ProviderOpened));
    HG_EXPECT(context, pciSnapshot.transition(DeviceState::WorkLoopReady));
    HG_EXPECT(context, pciSnapshot.transition(DeviceState::BusMasterDisabled));
    HG_EXPECT(context, pciSnapshot.transition(DeviceState::PciSnapshotReady));
    HG_EXPECT(context, pciSnapshot.transitionPciSnapshotDiagnosticReady());
    HG_EXPECT(context, pciSnapshot.state() == DeviceState::DiagnosticReady);

    DeviceStateMachine invalidPciSnapshot;
    HG_EXPECT(context, !invalidPciSnapshot.transitionPciSnapshotDiagnosticReady());
    HG_EXPECT(context, invalidPciSnapshot.firstError() == StartupError::InvalidTransition);

    DeviceStateMachine backward = machineAt(DeviceState::IdentityKnown);
    HG_EXPECT(context, !backward.transition(DeviceState::Bar0Mapped));
    HG_EXPECT(context, backward.state() == DeviceState::IdentityKnown);

    DeviceStateMachine stopped;
    HG_EXPECT(context, stopped.beginShutdown());
    HG_EXPECT(context, stopped.transition(DeviceState::Quiesced));
    HG_EXPECT(context, stopped.transition(DeviceState::ResourcesReleased));
    HG_EXPECT(context, stopped.transition(DeviceState::Stopped));
    HG_EXPECT(context, stopped.transition(DeviceState::Stopped));
    HG_EXPECT(context, !stopped.transition(DeviceState::ResourcesReleased));

    return context.finish("DeviceStateTests");
}
