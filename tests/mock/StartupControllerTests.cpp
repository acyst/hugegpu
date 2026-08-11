// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/StartupController.h"
#include "tests/mock/MockStartupPlatform.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>

using hugegpu::DeviceState;
using hugegpu::StartupController;
using hugegpu::StartupError;
using hugegpu::StartupMode;
using hugegpu::test::MockStartupPlatform;
using hugegpu::test::PlatformOperation;

namespace {

struct FailureCase {
    PlatformOperation operation;
    StartupError error;
    const PlatformOperation *cleanup;
    size_t cleanupCount;
};

constexpr PlatformOperation kSuperCleanup[] = {
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kProviderCleanup[] = {
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kWorkLoopCleanup[] = {
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kGateCleanup[] = {
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kBusMasterCleanup[] = {
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kMemoryCleanup[] = {
    PlatformOperation::RestoreMemorySpacePolicy,
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kBar0Cleanup[] = {
    PlatformOperation::UnmapBar0,
    PlatformOperation::RestoreMemorySpacePolicy,
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kDiagnosticCleanup[] = {
    PlatformOperation::ReleaseDiagnosticSnapshot,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kPciDiagnosticCleanup[] = {
    PlatformOperation::ReleaseDiagnosticSnapshot,
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kBar0DiagnosticCleanup[] = {
    PlatformOperation::ReleaseDiagnosticSnapshot,
    PlatformOperation::UnmapBar0,
    PlatformOperation::RestoreMemorySpacePolicy,
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kLifecycleSuccessCleanup[] = {
    PlatformOperation::WithdrawService,
    PlatformOperation::ReleaseDiagnosticSnapshot,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kPciSuccessCleanup[] = {
    PlatformOperation::WithdrawService,
    PlatformOperation::ReleaseDiagnosticSnapshot,
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};
constexpr PlatformOperation kBar0SuccessCleanup[] = {
    PlatformOperation::WithdrawService,
    PlatformOperation::ReleaseDiagnosticSnapshot,
    PlatformOperation::UnmapBar0,
    PlatformOperation::RestoreMemorySpacePolicy,
    PlatformOperation::VerifyBusMasterDisabled,
    PlatformOperation::RemoveCommandGate,
    PlatformOperation::ReleaseWorkLoop,
    PlatformOperation::CloseProvider,
    PlatformOperation::StopSuperclass,
};

constexpr FailureCase kCommonFailures[] = {
    {PlatformOperation::StartSuperclass,
     StartupError::SuperStartFailed,
     nullptr,
     0},
    {PlatformOperation::ValidateProvider,
     StartupError::ProviderValidationFailed,
     kSuperCleanup,
     sizeof(kSuperCleanup) / sizeof(kSuperCleanup[0])},
    {PlatformOperation::OpenProvider,
     StartupError::ProviderOpenFailed,
     kSuperCleanup,
     sizeof(kSuperCleanup) / sizeof(kSuperCleanup[0])},
    {PlatformOperation::CreateWorkLoop,
     StartupError::WorkLoopCreationFailed,
     kProviderCleanup,
     sizeof(kProviderCleanup) / sizeof(kProviderCleanup[0])},
    {PlatformOperation::AttachCommandGate,
     StartupError::CommandGateCreationFailed,
     kWorkLoopCleanup,
     sizeof(kWorkLoopCleanup) / sizeof(kWorkLoopCleanup[0])},
};

constexpr FailureCase kPciFailures[] = {
    {PlatformOperation::DisableBusMaster,
     StartupError::BusMasterDisableFailed,
     kBusMasterCleanup,
     sizeof(kBusMasterCleanup) / sizeof(kBusMasterCleanup[0])},
    {PlatformOperation::CapturePciSnapshot,
     StartupError::PciSnapshotRejected,
     kBusMasterCleanup,
     sizeof(kBusMasterCleanup) / sizeof(kBusMasterCleanup[0])},
};

constexpr FailureCase kBar0Failures[] = {
    {PlatformOperation::EnableMemorySpace,
     StartupError::MemorySpaceEnableFailed,
     kMemoryCleanup,
     sizeof(kMemoryCleanup) / sizeof(kMemoryCleanup[0])},
    {PlatformOperation::MapBar0,
     StartupError::Bar0MapFailed,
     kMemoryCleanup,
     sizeof(kMemoryCleanup) / sizeof(kMemoryCleanup[0])},
    {PlatformOperation::ReadIdentity,
     StartupError::IdentityInvalid,
     kBar0Cleanup,
     sizeof(kBar0Cleanup) / sizeof(kBar0Cleanup[0])},
};

bool ownershipIsClear(const hugegpu::StartupOwnership &ownership)
{
    return !ownership.superStarted && !ownership.providerOpened &&
           !ownership.workLoopCreated && !ownership.commandGateAttached &&
           !ownership.busMasterVerificationRequired &&
           !ownership.busMasterDisableVerified && !ownership.memorySpaceChanged &&
           !ownership.bar0Mapped && !ownership.diagnosticSnapshotPublished &&
           !ownership.serviceRegistered;
}

void expectShutdownTail(hugegpu::test::TestContext &context,
                        const MockStartupPlatform &platform,
                        const PlatformOperation *expected,
                        size_t expectedCount)
{
    HG_EXPECT(context, platform.totalCalls() >= expectedCount);
    const size_t start = platform.totalCalls() - expectedCount;
    for (size_t index = 0; index < expectedCount; index++) {
        HG_EXPECT(context, platform.callAt(start + index) == expected[index]);
    }
}

void expectFailure(hugegpu::test::TestContext &context,
                   StartupMode mode,
                   const FailureCase &failure)
{
    MockStartupPlatform platform;
    platform.failAt(failure.operation);
    StartupController controller(platform);

    HG_EXPECT(context, !controller.start(mode));
    HG_EXPECT(context, controller.firstError() == failure.error);
    HG_EXPECT(context,
              controller.events().firstErrorEventId ==
                  static_cast<uint32_t>(
                      StartupController::errorEventIdForTest(failure.error)));
    if (failure.operation == PlatformOperation::StartSuperclass) {
        HG_EXPECT(context, controller.state() == DeviceState::Constructed);
        HG_EXPECT(context, !controller.shutdownStarted());
    } else {
        HG_EXPECT(context, controller.state() == DeviceState::Stopped);
        HG_EXPECT(context, controller.shutdownComplete());
        HG_EXPECT(context, ownershipIsClear(controller.ownership()));
    }
    expectShutdownTail(context,
                       platform,
                       failure.cleanup,
                       failure.cleanupCount);

    const size_t callsAfterFailure = platform.totalCalls();
    HG_EXPECT(context, controller.shutdown() == controller.shutdownComplete());
    if (controller.shutdownStarted()) {
        HG_EXPECT(context, platform.totalCalls() == callsAfterFailure);
    }
}

void testSuccessfulMode(hugegpu::test::TestContext &context, StartupMode mode)
{
    MockStartupPlatform platform;
    StartupController controller(platform);

    HG_EXPECT(context, controller.start(mode));
    HG_EXPECT(context, controller.state() == DeviceState::Registered);
    HG_EXPECT(context, controller.firstError() == StartupError::None);
    HG_EXPECT(context, platform.publishedMode == mode);
    HG_EXPECT(context, platform.publishedState == DeviceState::DiagnosticReady);
    HG_EXPECT(context, platform.publishedEvents.firstErrorEventId == 0);
    if (mode == StartupMode::LifecycleOnly) {
        HG_EXPECT(context,
                  platform.publishedEvents.lastEventId ==
                      static_cast<uint32_t>(hugegpu::EventId::WorkLoopReady));
    } else if (mode == StartupMode::PciSnapshot) {
        HG_EXPECT(context,
                  platform.publishedEvents.lastEventId ==
                      static_cast<uint32_t>(hugegpu::EventId::PciSnapshotCompleted));
    } else {
        HG_EXPECT(context,
                  platform.publishedEvents.lastEventId ==
                      static_cast<uint32_t>(hugegpu::EventId::IdentityReadCompleted));
    }
    const hugegpu::DiagnosticEventSnapshot publishedEvents = platform.publishedEvents;
    HG_EXPECT(context, !controller.start(mode));
    HG_EXPECT(context, controller.firstError() == StartupError::InvalidTransition);

    if (mode == StartupMode::LifecycleOnly) {
        HG_EXPECT(context, !platform.called(PlatformOperation::DisableBusMaster));
        HG_EXPECT(context, !platform.called(PlatformOperation::CapturePciSnapshot));
        HG_EXPECT(context, !platform.called(PlatformOperation::EnableMemorySpace));
        HG_EXPECT(context, !platform.called(PlatformOperation::MapBar0));
        HG_EXPECT(context, !platform.called(PlatformOperation::ReadIdentity));
    } else if (mode == StartupMode::PciSnapshot) {
        HG_EXPECT(context, platform.called(PlatformOperation::DisableBusMaster));
        HG_EXPECT(context, platform.called(PlatformOperation::CapturePciSnapshot));
        HG_EXPECT(context, !platform.called(PlatformOperation::EnableMemorySpace));
        HG_EXPECT(context, !platform.called(PlatformOperation::MapBar0));
        HG_EXPECT(context, !platform.called(PlatformOperation::ReadIdentity));
    } else {
        HG_EXPECT(context, platform.called(PlatformOperation::DisableBusMaster));
        HG_EXPECT(context, platform.called(PlatformOperation::CapturePciSnapshot));
        HG_EXPECT(context, platform.called(PlatformOperation::EnableMemorySpace));
        HG_EXPECT(context, platform.called(PlatformOperation::MapBar0));
        HG_EXPECT(context, platform.called(PlatformOperation::ReadIdentity));
    }

    HG_EXPECT(context, controller.shutdown());
    HG_EXPECT(context, controller.state() == DeviceState::Stopped);
    HG_EXPECT(context, controller.shutdownComplete());
    HG_EXPECT(context, ownershipIsClear(controller.ownership()));
    HG_EXPECT(context,
              controller.events().lastEventId ==
                  static_cast<uint32_t>(hugegpu::EventId::ShutdownCompleted));
    HG_EXPECT(context,
              platform.publishedEvents.lastEventId == publishedEvents.lastEventId);
    HG_EXPECT(context,
              platform.publishedEvents.firstErrorEventId ==
                  publishedEvents.firstErrorEventId);
    if (mode == StartupMode::LifecycleOnly) {
        expectShutdownTail(context,
                           platform,
                           kLifecycleSuccessCleanup,
                           sizeof(kLifecycleSuccessCleanup) /
                               sizeof(kLifecycleSuccessCleanup[0]));
    } else if (mode == StartupMode::PciSnapshot) {
        expectShutdownTail(context,
                           platform,
                           kPciSuccessCleanup,
                           sizeof(kPciSuccessCleanup) /
                               sizeof(kPciSuccessCleanup[0]));
    } else {
        expectShutdownTail(context,
                           platform,
                           kBar0SuccessCleanup,
                           sizeof(kBar0SuccessCleanup) /
                               sizeof(kBar0SuccessCleanup[0]));
    }
    const size_t callsAfterShutdown = platform.totalCalls();
    HG_EXPECT(context, controller.shutdown());
    HG_EXPECT(context, platform.totalCalls() == callsAfterShutdown);
}

void expectCleanupRetry(hugegpu::test::TestContext &context,
                        PlatformOperation failureOperation,
                        size_t expectedFirstAttemptActions)
{
    MockStartupPlatform platform;
    StartupController controller(platform);
    HG_EXPECT(context, controller.start(StartupMode::Bar0Identity));
    platform.failAt(failureOperation);

    const size_t callsBeforeShutdown = platform.totalCalls();
    HG_EXPECT(context, !controller.shutdown());
    HG_EXPECT(context, controller.state() == DeviceState::Quiesced);
    HG_EXPECT(context, controller.firstError() == StartupError::CleanupFailed);
    HG_EXPECT(context, !controller.shutdownComplete());
    HG_EXPECT(context,
              platform.totalCalls() == callsBeforeShutdown + expectedFirstAttemptActions);
    HG_EXPECT(context, platform.callCount(failureOperation) == 1);

    platform.clearFailures();
    const size_t callsBeforeRetry = platform.totalCalls();
    HG_EXPECT(context, controller.shutdown());
    HG_EXPECT(context, controller.state() == DeviceState::Stopped);
    HG_EXPECT(context, ownershipIsClear(controller.ownership()));
    HG_EXPECT(context, platform.totalCalls() > callsBeforeRetry);
    HG_EXPECT(context, platform.callAt(callsBeforeRetry) == failureOperation);
    HG_EXPECT(context, platform.callCount(failureOperation) == 2);
}

void testUnboundControllerFailsClosed(hugegpu::test::TestContext &context)
{
    StartupController controller;

    HG_EXPECT(context, !controller.start(StartupMode::LifecycleOnly));
    HG_EXPECT(context, controller.state() == DeviceState::Constructed);
    HG_EXPECT(context, controller.firstError() == StartupError::InvalidTransition);
    HG_EXPECT(context, !controller.shutdownStarted());
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    testUnboundControllerFailsClosed(context);
    testSuccessfulMode(context, StartupMode::LifecycleOnly);
    testSuccessfulMode(context, StartupMode::PciSnapshot);
    testSuccessfulMode(context, StartupMode::Bar0Identity);

    for (const FailureCase &failure : kCommonFailures) {
        expectFailure(context, StartupMode::Bar0Identity, failure);
    }
    for (const FailureCase &failure : kPciFailures) {
        expectFailure(context, StartupMode::PciSnapshot, failure);
    }
    for (const FailureCase &failure : kBar0Failures) {
        expectFailure(context, StartupMode::Bar0Identity, failure);
    }

    constexpr FailureCase kLifecyclePublishFailure = {
        PlatformOperation::PublishDiagnosticSnapshot,
        StartupError::DiagnosticPublishFailed,
        kGateCleanup,
        sizeof(kGateCleanup) / sizeof(kGateCleanup[0]),
    };
    expectFailure(context, StartupMode::LifecycleOnly, kLifecyclePublishFailure);
    constexpr FailureCase kLifecycleRegisterFailure = {
        PlatformOperation::RegisterService,
        StartupError::ServiceRegistrationFailed,
        kDiagnosticCleanup,
        sizeof(kDiagnosticCleanup) / sizeof(kDiagnosticCleanup[0]),
    };
    expectFailure(context, StartupMode::LifecycleOnly, kLifecycleRegisterFailure);
    constexpr FailureCase kPciPublishFailure = {
        PlatformOperation::PublishDiagnosticSnapshot,
        StartupError::DiagnosticPublishFailed,
        kBusMasterCleanup,
        sizeof(kBusMasterCleanup) / sizeof(kBusMasterCleanup[0]),
    };
    expectFailure(context, StartupMode::PciSnapshot, kPciPublishFailure);
    constexpr FailureCase kPciRegisterFailure = {
        PlatformOperation::RegisterService,
        StartupError::ServiceRegistrationFailed,
        kPciDiagnosticCleanup,
        sizeof(kPciDiagnosticCleanup) / sizeof(kPciDiagnosticCleanup[0]),
    };
    expectFailure(context, StartupMode::PciSnapshot, kPciRegisterFailure);
    constexpr FailureCase kBar0PublishFailure = {
        PlatformOperation::PublishDiagnosticSnapshot,
        StartupError::DiagnosticPublishFailed,
        kBar0Cleanup,
        sizeof(kBar0Cleanup) / sizeof(kBar0Cleanup[0]),
    };
    expectFailure(context, StartupMode::Bar0Identity, kBar0PublishFailure);
    constexpr FailureCase kBar0RegisterFailure = {
        PlatformOperation::RegisterService,
        StartupError::ServiceRegistrationFailed,
        kBar0DiagnosticCleanup,
        sizeof(kBar0DiagnosticCleanup) / sizeof(kBar0DiagnosticCleanup[0]),
    };
    expectFailure(context, StartupMode::Bar0Identity, kBar0RegisterFailure);

    MockStartupPlatform bar0Platform;
    StartupController bar0Controller(bar0Platform);
    HG_EXPECT(context, bar0Controller.start(StartupMode::Bar0Identity));
    HG_EXPECT(context, bar0Controller.shutdown());
    expectShutdownTail(context,
                       bar0Platform,
                       kBar0SuccessCleanup,
                       sizeof(kBar0SuccessCleanup) /
                           sizeof(kBar0SuccessCleanup[0]));

    MockStartupPlatform unchangedMemoryPlatform;
    unchangedMemoryPlatform.memorySpaceChanged = false;
    StartupController unchangedMemoryController(unchangedMemoryPlatform);
    HG_EXPECT(context, unchangedMemoryController.start(StartupMode::Bar0Identity));
    HG_EXPECT(context, unchangedMemoryController.shutdown());
    HG_EXPECT(context,
              !unchangedMemoryPlatform.called(
                  PlatformOperation::RestoreMemorySpacePolicy));

    MockStartupPlatform cleanupFailurePlatform;
    StartupController cleanupFailureController(cleanupFailurePlatform);
    HG_EXPECT(context, cleanupFailureController.start(StartupMode::Bar0Identity));
    cleanupFailurePlatform.failAt(PlatformOperation::VerifyBusMasterDisabled);
    HG_EXPECT(context, !cleanupFailureController.shutdown());
    HG_EXPECT(context, cleanupFailureController.state() == DeviceState::ResourcesReleased);
    HG_EXPECT(context,
              cleanupFailureController.firstError() ==
                  StartupError::BusMasterShutdownUnverified);
    HG_EXPECT(context, !cleanupFailureController.shutdownComplete());
    HG_EXPECT(context, cleanupFailureController.deviceSafetyUnverified());
    HG_EXPECT(context, ownershipIsClear(cleanupFailureController.ownership()));
    HG_EXPECT(context, !cleanupFailureController.shutdown());
    HG_EXPECT(context,
              cleanupFailurePlatform.callCount(
                  PlatformOperation::VerifyBusMasterDisabled) == 1);

    MockStartupPlatform unknownModePlatform;
    StartupController unknownModeController(unknownModePlatform);
    HG_EXPECT(context,
              unknownModeController.start(static_cast<StartupMode>(0xffU)));
    HG_EXPECT(context,
              unknownModePlatform.publishedMode == StartupMode::LifecycleOnly);
    HG_EXPECT(context, !unknownModePlatform.called(PlatformOperation::DisableBusMaster));
    HG_EXPECT(context, unknownModeController.shutdown());

    struct CleanupFailureCase {
        PlatformOperation operation;
        size_t attemptedActions;
    };
    constexpr CleanupFailureCase kCleanupFailures[] = {
        {PlatformOperation::WithdrawService, 1},
        {PlatformOperation::ReleaseDiagnosticSnapshot, 9},
        {PlatformOperation::UnmapBar0, 3},
        {PlatformOperation::RestoreMemorySpacePolicy, 4},
        {PlatformOperation::RemoveCommandGate, 6},
        {PlatformOperation::ReleaseWorkLoop, 7},
        {PlatformOperation::CloseProvider, 8},
        {PlatformOperation::StopSuperclass, 9},
    };
    for (const CleanupFailureCase &failure : kCleanupFailures) {
        expectCleanupRetry(context, failure.operation, failure.attemptedActions);
    }

    MockStartupPlatform preservedErrorPlatform;
    preservedErrorPlatform.failAt(PlatformOperation::ReadIdentity);
    preservedErrorPlatform.failAlsoAt(PlatformOperation::UnmapBar0);
    StartupController preservedErrorController(preservedErrorPlatform);
    HG_EXPECT(context, !preservedErrorController.start(StartupMode::Bar0Identity));
    HG_EXPECT(context, preservedErrorController.firstError() == StartupError::IdentityInvalid);
    HG_EXPECT(context, preservedErrorController.state() == DeviceState::Quiesced);
    HG_EXPECT(context, !preservedErrorPlatform.called(PlatformOperation::StopSuperclass));
    preservedErrorPlatform.clearFailures();
    HG_EXPECT(context, preservedErrorController.shutdown());
    HG_EXPECT(context, preservedErrorController.firstError() == StartupError::IdentityInvalid);
    HG_EXPECT(context, preservedErrorController.state() == DeviceState::Stopped);

    return context.finish("StartupControllerTests");
}
