// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/StartupCleanup.h"

namespace hugegpu {
namespace {

void append(CleanupPlan &plan, CleanupAction action)
{
    if (plan.count < sizeof(plan.actions) / sizeof(plan.actions[0])) {
        plan.actions[plan.count++] = action;
    }
}

} // namespace

CleanupPlan makeCleanupPlan(const StartupOwnership &ownership)
{
    CleanupPlan plan = {};

    if (ownership.serviceRegistered) {
        append(plan, CleanupAction::WithdrawService);
    }
    if (ownership.diagnosticSnapshotPublished) {
        append(plan, CleanupAction::ReleaseDiagnosticSnapshot);
    }
    if (ownership.bar0Mapped) {
        append(plan, CleanupAction::UnmapBar0);
    }
    if (ownership.memorySpaceChanged) {
        append(plan, CleanupAction::RestoreMemorySpacePolicy);
    }
    if (ownership.busMasterVerificationRequired) {
        append(plan, CleanupAction::VerifyBusMasterDisabled);
    }
    if (ownership.commandGateAttached) {
        append(plan, CleanupAction::RemoveCommandGate);
    }
    if (ownership.workLoopCreated) {
        append(plan, CleanupAction::ReleaseWorkLoop);
    }
    if (ownership.providerOpened) {
        append(plan, CleanupAction::CloseProvider);
    }
    if (ownership.superStarted) {
        append(plan, CleanupAction::BalanceSuperStop);
    }

    return plan;
}

} // namespace hugegpu
