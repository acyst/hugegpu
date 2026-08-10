// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TESTS_MOCK_MOCKSTARTUPPLATFORM_H
#define HUGEGPU_TESTS_MOCK_MOCKSTARTUPPLATFORM_H

#include "kext/device/StartupController.h"

#include <stddef.h>
#include <stdint.h>

namespace hugegpu::test {

enum class PlatformOperation : uint8_t {
    None = 0,
    StartSuperclass,
    ValidateProvider,
    OpenProvider,
    CreateWorkLoop,
    AttachCommandGate,
    DisableBusMaster,
    CapturePciSnapshot,
    EnableMemorySpace,
    MapBar0,
    ReadIdentity,
    PublishDiagnosticSnapshot,
    RegisterService,
    WithdrawService,
    ReleaseDiagnosticSnapshot,
    UnmapBar0,
    RestoreMemorySpacePolicy,
    VerifyBusMasterDisabled,
    RemoveCommandGate,
    ReleaseWorkLoop,
    CloseProvider,
    StopSuperclass,
};

class MockStartupPlatform final : public StartupPlatform {
public:
    static constexpr size_t kMaximumCalls = 32;

    bool startSuperclass() override
    {
        return record(PlatformOperation::StartSuperclass);
    }

    bool validateProvider() override
    {
        return record(PlatformOperation::ValidateProvider);
    }

    bool openProvider() override
    {
        return record(PlatformOperation::OpenProvider);
    }

    bool createWorkLoop() override
    {
        return record(PlatformOperation::CreateWorkLoop);
    }

    bool attachCommandGate() override
    {
        return record(PlatformOperation::AttachCommandGate);
    }

    bool disableBusMaster() override
    {
        return record(PlatformOperation::DisableBusMaster);
    }

    bool capturePciSnapshot() override
    {
        return record(PlatformOperation::CapturePciSnapshot);
    }

    bool enableMemorySpace(bool *changed) override
    {
        if (changed == nullptr) {
            return false;
        }
        *changed = memorySpaceChanged;
        return record(PlatformOperation::EnableMemorySpace);
    }

    bool mapBar0() override
    {
        return record(PlatformOperation::MapBar0);
    }

    bool readIdentity() override
    {
        return record(PlatformOperation::ReadIdentity);
    }

    bool publishDiagnosticSnapshot(
        StartupMode mode,
        DeviceState snapshotState,
        const DiagnosticEventSnapshot &events) override
    {
        publishedMode = mode;
        publishedState = snapshotState;
        publishedEvents = events;
        return record(PlatformOperation::PublishDiagnosticSnapshot);
    }

    bool registerService() override
    {
        return record(PlatformOperation::RegisterService);
    }

    bool withdrawService() override
    {
        return record(PlatformOperation::WithdrawService);
    }

    bool releaseDiagnosticSnapshot() override
    {
        return record(PlatformOperation::ReleaseDiagnosticSnapshot);
    }

    bool unmapBar0() override
    {
        return record(PlatformOperation::UnmapBar0);
    }

    bool restoreMemorySpacePolicy() override
    {
        return record(PlatformOperation::RestoreMemorySpacePolicy);
    }

    bool verifyBusMasterDisabled() override
    {
        return record(PlatformOperation::VerifyBusMasterDisabled);
    }

    bool removeCommandGate() override
    {
        return record(PlatformOperation::RemoveCommandGate);
    }

    bool releaseWorkLoop() override
    {
        return record(PlatformOperation::ReleaseWorkLoop);
    }

    bool closeProvider() override
    {
        return record(PlatformOperation::CloseProvider);
    }

    bool stopSuperclass() override
    {
        return record(PlatformOperation::StopSuperclass);
    }

    void failAt(PlatformOperation operation)
    {
        failureOperation = operation;
    }

    void failAlsoAt(PlatformOperation operation)
    {
        secondaryFailureOperation = operation;
    }

    void clearFailures()
    {
        failureOperation = PlatformOperation::None;
        secondaryFailureOperation = PlatformOperation::None;
    }

    bool called(PlatformOperation operation) const
    {
        return callCount(operation) != 0;
    }

    size_t callCount(PlatformOperation operation) const
    {
        size_t count = 0;
        for (size_t index = 0; index < callCount_; index++) {
            if (calls_[index] == operation) {
                count++;
            }
        }
        return count;
    }

    PlatformOperation callAt(size_t index) const
    {
        return index < callCount_ ? calls_[index] : PlatformOperation::None;
    }

    size_t totalCalls() const
    {
        return callCount_;
    }

    bool memorySpaceChanged = true;
    StartupMode publishedMode = StartupMode::LifecycleOnly;
    DeviceState publishedState = DeviceState::Constructed;
    DiagnosticEventSnapshot publishedEvents = {};

private:
    bool record(PlatformOperation operation)
    {
        if (callCount_ < kMaximumCalls) {
            calls_[callCount_++] = operation;
        }
        return operation != failureOperation && operation != secondaryFailureOperation;
    }

    PlatformOperation calls_[kMaximumCalls] = {};
    size_t callCount_ = 0;
    PlatformOperation failureOperation = PlatformOperation::None;
    PlatformOperation secondaryFailureOperation = PlatformOperation::None;
};

} // namespace hugegpu::test

#endif
