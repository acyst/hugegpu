// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/StartupCleanup.h"
#include "tests/mock/MockPciDevice.h"
#include "tests/support/TestHarness.h"

using hugegpu::CleanupAction;
using hugegpu::CleanupPlan;
using hugegpu::CleanupTracker;
using hugegpu::StartupOwnership;

namespace {

constexpr CleanupAction kFullCleanupOrder[] = {
    CleanupAction::WithdrawService,
    CleanupAction::ReleaseDiagnosticSnapshot,
    CleanupAction::UnmapBar0,
    CleanupAction::RestoreMemorySpacePolicy,
    CleanupAction::VerifyBusMasterDisabled,
    CleanupAction::RemoveCommandGate,
    CleanupAction::ReleaseWorkLoop,
    CleanupAction::CloseProvider,
    CleanupAction::BalanceSuperStop,
};

bool actionAt(const CleanupPlan &plan, size_t index, CleanupAction expected)
{
    return index < plan.count && plan.actions[index] == expected;
}

StartupOwnership ownershipPrefix(size_t count)
{
    StartupOwnership ownership = {};
    bool *fields[] = {
        &ownership.superStarted,
        &ownership.providerOpened,
        &ownership.workLoopCreated,
        &ownership.commandGateAttached,
        &ownership.busMasterVerificationRequired,
        &ownership.memorySpaceChanged,
        &ownership.bar0Mapped,
        &ownership.diagnosticSnapshotPublished,
        &ownership.serviceRegistered,
    };
    for (size_t index = 0; index < count; index++) {
        *fields[index] = true;
    }
    return ownership;
}

struct CleanupExecution {
    size_t actionCount = 0;
    size_t providerCloseCount = 0;
    size_t bar0UnmapCount = 0;
    size_t memoryPolicyCount = 0;
    size_t busMasterRestoreCount = 0;
};

void executePlan(const CleanupPlan &plan, CleanupExecution &execution)
{
    for (size_t index = 0; index < plan.count; index++) {
        execution.actionCount++;
        switch (plan.actions[index]) {
        case CleanupAction::CloseProvider:
            execution.providerCloseCount++;
            break;
        case CleanupAction::UnmapBar0:
            execution.bar0UnmapCount++;
            break;
        case CleanupAction::RestoreMemorySpacePolicy:
            execution.memoryPolicyCount++;
            break;
        default:
            break;
        }
    }
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    StartupOwnership full = ownershipPrefix(9);
    full.busMasterDisableVerified = true;
    const CleanupPlan plan = hugegpu::makeCleanupPlan(full);
    HG_EXPECT(context, plan.count == 9);
    HG_EXPECT(context, actionAt(plan, 0, CleanupAction::WithdrawService));
    HG_EXPECT(context, actionAt(plan, 1, CleanupAction::ReleaseDiagnosticSnapshot));
    HG_EXPECT(context, actionAt(plan, 2, CleanupAction::UnmapBar0));
    HG_EXPECT(context, actionAt(plan, 3, CleanupAction::RestoreMemorySpacePolicy));
    HG_EXPECT(context, actionAt(plan, 4, CleanupAction::VerifyBusMasterDisabled));
    HG_EXPECT(context, actionAt(plan, 5, CleanupAction::RemoveCommandGate));
    HG_EXPECT(context, actionAt(plan, 6, CleanupAction::ReleaseWorkLoop));
    HG_EXPECT(context, actionAt(plan, 7, CleanupAction::CloseProvider));
    HG_EXPECT(context, actionAt(plan, 8, CleanupAction::BalanceSuperStop));

    for (size_t acquired = 0; acquired <= 9; acquired++) {
        hugegpu::test::MockPciDevice device;
        device.ownership = ownershipPrefix(acquired);
        CleanupTracker prefixTracker(device.ownership);
        const CleanupPlan prefixPlan = prefixTracker.beginShutdown();
        HG_EXPECT(context, prefixPlan.count == acquired);
        for (size_t action = 0; action < acquired; action++) {
            const size_t expected = 9U - acquired + action;
            HG_EXPECT(context, prefixPlan.actions[action] == kFullCleanupOrder[expected]);
        }

        CleanupExecution execution;
        executePlan(prefixPlan, execution);
        executePlan(prefixTracker.beginShutdown(), execution);
        HG_EXPECT(context, execution.actionCount == acquired);
        HG_EXPECT(context, execution.providerCloseCount == (acquired >= 2U ? 1U : 0U));
        HG_EXPECT(context, execution.bar0UnmapCount == (acquired >= 7U ? 1U : 0U));
        HG_EXPECT(context, execution.memoryPolicyCount == (acquired >= 6U ? 1U : 0U));
        HG_EXPECT(context, execution.busMasterRestoreCount == 0);
    }

    StartupOwnership mapFailed = ownershipPrefix(6);
    mapFailed.busMasterDisableVerified = true;
    const CleanupPlan partial = hugegpu::makeCleanupPlan(mapFailed);
    HG_EXPECT(context, partial.count == 6);
    HG_EXPECT(context, actionAt(partial, 0, CleanupAction::RestoreMemorySpacePolicy));
    HG_EXPECT(context, actionAt(partial, 1, CleanupAction::VerifyBusMasterDisabled));
    HG_EXPECT(context, actionAt(partial, 5, CleanupAction::BalanceSuperStop));

    CleanupTracker tracker(full);
    const CleanupPlan first = tracker.beginShutdown();
    const CleanupPlan repeated = tracker.beginShutdown();
    HG_EXPECT(context, first.count == 9);
    HG_EXPECT(context, repeated.count == 0);

    CleanupTracker emptyTracker(StartupOwnership{});
    HG_EXPECT(context, emptyTracker.beginShutdown().count == 0);
    HG_EXPECT(context, emptyTracker.beginShutdown().count == 0);

    return context.finish("StartupCleanupTests");
}
