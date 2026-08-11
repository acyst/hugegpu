// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/StartupController.h"

namespace hugegpu {

bool StartupController::start(StartupMode mode)
{
    if (platform_ == nullptr || startAttempted_ ||
        stateMachine_.state() != DeviceState::Constructed) {
        stateMachine_.preserveError(StartupError::InvalidTransition);
        return false;
    }
    startAttempted_ = true;
    mode = normalizeMode(mode);
    eventState_.recordTransition(EventId::StartEntered, DeviceState::Constructed);

    if (!platform_->startSuperclass()) {
        stateMachine_.preserveError(StartupError::SuperStartFailed);
        recordError(StartupError::SuperStartFailed);
        return false;
    }
    ownership_.superStarted = true;
    if (!stateMachine_.transition(DeviceState::SuperStarted)) {
        return failStart(StartupError::None);
    }

    if (!platform_->validateProvider()) {
        return failStart(StartupError::ProviderValidationFailed);
    }
    if (!stateMachine_.transition(DeviceState::ProviderValidated)) {
        return failStart(StartupError::None);
    }

    if (!platform_->openProvider()) {
        return failStart(StartupError::ProviderOpenFailed);
    }
    ownership_.providerOpened = true;
    if (!stateMachine_.transition(DeviceState::ProviderOpened)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::ProviderOpened, DeviceState::ProviderOpened);

    if (!platform_->createWorkLoop()) {
        return failStart(StartupError::WorkLoopCreationFailed);
    }
    ownership_.workLoopCreated = true;
    if (!platform_->attachCommandGate()) {
        return failStart(StartupError::CommandGateCreationFailed);
    }
    ownership_.commandGateAttached = true;
    if (!stateMachine_.transition(DeviceState::WorkLoopReady)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::WorkLoopReady, DeviceState::WorkLoopReady);

    if (mode == StartupMode::LifecycleOnly) {
        return publishDiagnostics(mode);
    }

    ownership_.busMasterVerificationRequired = true;
    if (!platform_->disableBusMaster()) {
        return failStart(StartupError::BusMasterDisableFailed);
    }
    ownership_.busMasterDisableVerified = true;
    if (!stateMachine_.transition(DeviceState::BusMasterDisabled)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::BusMasterDisableVerified,
                                 DeviceState::BusMasterDisabled);

    if (!platform_->capturePciSnapshot()) {
        return failStart(StartupError::PciSnapshotRejected);
    }
    if (!stateMachine_.transition(DeviceState::PciSnapshotReady)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::PciSnapshotCompleted,
                                 DeviceState::PciSnapshotReady);

    if (mode == StartupMode::PciSnapshot) {
        return publishDiagnostics(mode);
    }

    bool memorySpaceChanged = false;
    const bool memorySpaceEnabled =
        platform_->enableMemorySpace(&memorySpaceChanged);
    ownership_.memorySpaceChanged = memorySpaceChanged;
    if (!memorySpaceEnabled) {
        return failStart(StartupError::MemorySpaceEnableFailed);
    }
    if (!stateMachine_.transition(DeviceState::MemorySpaceEnabled)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::MemorySpaceEnableVerified,
                                 DeviceState::MemorySpaceEnabled);

    if (!platform_->mapBar0()) {
        return failStart(StartupError::Bar0MapFailed);
    }
    ownership_.bar0Mapped = true;
    if (!stateMachine_.transition(DeviceState::Bar0Mapped)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::Bar0MapCompleted, DeviceState::Bar0Mapped);

    if (!platform_->readIdentity()) {
        return failStart(StartupError::IdentityInvalid);
    }
    if (!stateMachine_.transition(DeviceState::IdentityKnown)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::IdentityReadCompleted,
                                 DeviceState::IdentityKnown);
    return publishDiagnostics(mode);
}

bool StartupController::publishDiagnostics(StartupMode mode)
{
    if (!platform_->publishDiagnosticSnapshot(mode,
                                              DeviceState::DiagnosticReady,
                                              eventState_.snapshot())) {
        return failStart(StartupError::DiagnosticPublishFailed);
    }
    ownership_.diagnosticSnapshotPublished = true;

    bool transitioned = false;
    if (mode == StartupMode::LifecycleOnly) {
        transitioned = stateMachine_.transitionLifecycleDiagnosticReady();
    } else if (mode == StartupMode::PciSnapshot) {
        transitioned = stateMachine_.transitionPciSnapshotDiagnosticReady();
    } else {
        transitioned = stateMachine_.transition(DeviceState::DiagnosticReady);
    }
    if (!transitioned) {
        return failStart(StartupError::None);
    }

    if (!platform_->registerService()) {
        return failStart(StartupError::ServiceRegistrationFailed);
    }
    ownership_.serviceRegistered = true;
    eventState_.recordTransition(EventId::ServiceRegistered,
                                 DeviceState::DiagnosticReady);
    if (!stateMachine_.transition(DeviceState::Registered)) {
        return failStart(StartupError::None);
    }
    eventState_.recordTransition(EventId::StartCompleted, DeviceState::Registered);
    return true;
}

bool StartupController::failStart(StartupError error)
{
    stateMachine_.preserveError(error);
    recordError(error);
    shutdown();
    return false;
}

bool StartupController::shutdown()
{
    if (shutdownComplete_) {
        return shutdownComplete_;
    }
    if (stateMachine_.state() == DeviceState::ResourcesReleased) {
        return false;
    }
    if (!shutdownStarted_) {
        shutdownStarted_ = true;
        if (!stateMachine_.beginShutdown()) {
            return false;
        }
        eventState_.recordTransition(EventId::ShutdownEntered, DeviceState::Stopping);
        if (!stateMachine_.transition(DeviceState::Quiesced)) {
            return false;
        }
    }

    bool cleanupSucceeded = true;
    const CleanupPlan plan = makeCleanupPlan(ownership_);
    for (size_t index = 0; index < plan.count; index++) {
        const CleanupAction action = plan.actions[index];
        if (executeCleanupAction(action)) {
            clearOwnership(action);
        } else {
            cleanupSucceeded = false;
            if (action == CleanupAction::VerifyBusMasterDisabled) {
                stateMachine_.preserveError(StartupError::BusMasterShutdownUnverified);
                recordError(StartupError::BusMasterShutdownUnverified);
                deviceSafetyUnverified_ = true;
                clearOwnership(action);
            } else {
                stateMachine_.preserveError(StartupError::CleanupFailed);
                recordError(StartupError::CleanupFailed);
            }
            if (!cleanupMayContinueAfterFailure(action)) {
                break;
            }
        }
    }

    if (hasCleanupObligations()) {
        return false;
    }
    if (!stateMachine_.transition(DeviceState::ResourcesReleased)) {
        return false;
    }
    if (!cleanupSucceeded || deviceSafetyUnverified_) {
        return false;
    }
    if (!stateMachine_.transition(DeviceState::Stopped)) {
        return false;
    }
    eventState_.recordTransition(EventId::ShutdownCompleted, DeviceState::Stopped);
    shutdownComplete_ = true;
    return true;
}

bool StartupController::executeCleanupAction(CleanupAction action)
{
    switch (action) {
    case CleanupAction::WithdrawService:
        return platform_->withdrawService();
    case CleanupAction::ReleaseDiagnosticSnapshot:
        return platform_->releaseDiagnosticSnapshot();
    case CleanupAction::UnmapBar0:
        return platform_->unmapBar0();
    case CleanupAction::RestoreMemorySpacePolicy:
        return platform_->restoreMemorySpacePolicy();
    case CleanupAction::VerifyBusMasterDisabled:
        return platform_->verifyBusMasterDisabled();
    case CleanupAction::RemoveCommandGate:
        return platform_->removeCommandGate();
    case CleanupAction::ReleaseWorkLoop:
        return platform_->releaseWorkLoop();
    case CleanupAction::CloseProvider:
        return platform_->closeProvider();
    case CleanupAction::BalanceSuperStop:
        return platform_->stopSuperclass();
    }
    return false;
}

bool StartupController::cleanupMayContinueAfterFailure(CleanupAction action)
{
    return action == CleanupAction::ReleaseDiagnosticSnapshot ||
           action == CleanupAction::VerifyBusMasterDisabled;
}

void StartupController::clearOwnership(CleanupAction action)
{
    switch (action) {
    case CleanupAction::WithdrawService:
        ownership_.serviceRegistered = false;
        break;
    case CleanupAction::ReleaseDiagnosticSnapshot:
        ownership_.diagnosticSnapshotPublished = false;
        break;
    case CleanupAction::UnmapBar0:
        ownership_.bar0Mapped = false;
        break;
    case CleanupAction::RestoreMemorySpacePolicy:
        ownership_.memorySpaceChanged = false;
        break;
    case CleanupAction::VerifyBusMasterDisabled:
        ownership_.busMasterVerificationRequired = false;
        ownership_.busMasterDisableVerified = false;
        break;
    case CleanupAction::RemoveCommandGate:
        ownership_.commandGateAttached = false;
        break;
    case CleanupAction::ReleaseWorkLoop:
        ownership_.workLoopCreated = false;
        break;
    case CleanupAction::CloseProvider:
        ownership_.providerOpened = false;
        break;
    case CleanupAction::BalanceSuperStop:
        ownership_.superStarted = false;
        break;
    }
}

bool StartupController::hasCleanupObligations() const
{
    return ownership_.superStarted || ownership_.providerOpened ||
           ownership_.workLoopCreated || ownership_.commandGateAttached ||
           ownership_.busMasterVerificationRequired ||
           ownership_.busMasterDisableVerified || ownership_.memorySpaceChanged ||
           ownership_.bar0Mapped || ownership_.diagnosticSnapshotPublished ||
           ownership_.serviceRegistered;
}

StartupMode StartupController::normalizeMode(StartupMode mode)
{
    switch (mode) {
    case StartupMode::LifecycleOnly:
    case StartupMode::PciSnapshot:
    case StartupMode::Bar0Identity:
        return mode;
    }
    return StartupMode::LifecycleOnly;
}

EventId StartupController::errorEventId(StartupError error)
{
    switch (error) {
    case StartupError::SuperStartFailed:
        return EventId::SuperStartFailed;
    case StartupError::ProviderValidationFailed:
        return EventId::ProviderValidationFailed;
    case StartupError::ProviderOpenFailed:
        return EventId::ProviderOpenFailed;
    case StartupError::WorkLoopCreationFailed:
        return EventId::WorkLoopCreationFailed;
    case StartupError::CommandGateCreationFailed:
        return EventId::CommandGateCreationFailed;
    case StartupError::BusMasterDisableFailed:
        return EventId::BusMasterDisableFailed;
    case StartupError::PciSnapshotRejected:
        return EventId::PciSnapshotRejected;
    case StartupError::MemorySpaceEnableFailed:
        return EventId::MemorySpaceEnableFailed;
    case StartupError::Bar0MapFailed:
        return EventId::Bar0MapFailed;
    case StartupError::IdentityInvalid:
        return EventId::IdentityReadFailed;
    case StartupError::DiagnosticPublishFailed:
        return EventId::DiagnosticPublishFailed;
    case StartupError::ServiceRegistrationFailed:
        return EventId::ServiceRegistrationFailed;
    case StartupError::BusMasterShutdownUnverified:
        return EventId::CleanupBusMasterUnverified;
    case StartupError::CleanupFailed:
        return EventId::CleanupFailed;
    case StartupError::InvalidTransition:
    case StartupError::None:
        return EventId::InternalInvariantFailed;
    }
    return EventId::InternalInvariantFailed;
}

void StartupController::recordError(StartupError error)
{
    eventState_.recordError(errorEventId(error), stateMachine_.state());
}

} // namespace hugegpu
