// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_DEVICESTATE_H
#define HUGEGPU_KEXT_DEVICE_DEVICESTATE_H

#include <stdint.h>

namespace hugegpu {

enum class DeviceState : uint16_t {
    Constructed = 0,
    SuperStarted,
    ProviderValidated,
    ProviderOpened,
    WorkLoopReady,
    BusMasterDisabled,
    PciSnapshotReady,
    MemorySpaceEnabled,
    Bar0Mapped,
    IdentityKnown,
    DiagnosticReady,
    Registered,
    Stopping,
    Quiesced,
    ResourcesReleased,
    Stopped,
};

enum class StartupError : uint16_t {
    None = 0,
    InvalidTransition,
    SuperStartFailed,
    ProviderValidationFailed,
    ProviderOpenFailed,
    WorkLoopCreationFailed,
    CommandGateCreationFailed,
    BusMasterDisableFailed,
    PciSnapshotRejected,
    MemorySpaceEnableFailed,
    Bar0MapFailed,
    IdentityInvalid,
    DiagnosticPublishFailed,
    ServiceRegistrationFailed,
    CleanupFailed,
    BusMasterShutdownUnverified,
};

constexpr bool isStartupState(DeviceState state)
{
    return state >= DeviceState::Constructed && state <= DeviceState::Registered;
}

constexpr bool isShutdownState(DeviceState state)
{
    return state >= DeviceState::Stopping && state <= DeviceState::Stopped;
}

constexpr bool isKnownDeviceState(uint32_t state)
{
    return state <= static_cast<uint32_t>(DeviceState::Stopped);
}

constexpr bool canTransition(DeviceState from, DeviceState to)
{
    if (isStartupState(from)) {
        if (to == DeviceState::Stopping) {
            return true;
        }
        return static_cast<uint16_t>(to) == static_cast<uint16_t>(from) + 1;
    }

    if (isShutdownState(from)) {
        if (from == DeviceState::Stopped && to == DeviceState::Stopped) {
            return true;
        }
        return static_cast<uint16_t>(to) == static_cast<uint16_t>(from) + 1;
    }

    return false;
}

class DeviceStateMachine {
public:
    DeviceState state() const
    {
        return state_;
    }

    StartupError firstError() const
    {
        return firstError_;
    }

    bool transition(DeviceState next)
    {
        if (!canTransition(state_, next)) {
            preserveError(StartupError::InvalidTransition);
            return false;
        }
        state_ = next;
        return true;
    }

    bool beginShutdown()
    {
        if (isShutdownState(state_)) {
            return true;
        }
        return transition(DeviceState::Stopping);
    }

    bool transitionLifecycleDiagnosticReady()
    {
        if (state_ != DeviceState::WorkLoopReady) {
            preserveError(StartupError::InvalidTransition);
            return false;
        }
        state_ = DeviceState::DiagnosticReady;
        return true;
    }

    bool transitionPciSnapshotDiagnosticReady()
    {
        if (state_ != DeviceState::PciSnapshotReady) {
            preserveError(StartupError::InvalidTransition);
            return false;
        }
        state_ = DeviceState::DiagnosticReady;
        return true;
    }

    void preserveError(StartupError error)
    {
        if (firstError_ == StartupError::None && error != StartupError::None) {
            firstError_ = error;
        }
    }

private:
    DeviceState state_ = DeviceState::Constructed;
    StartupError firstError_ = StartupError::None;
};

} // namespace hugegpu

#endif
