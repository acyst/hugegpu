// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_STARTUPCLEANUP_H
#define HUGEGPU_KEXT_DEVICE_STARTUPCLEANUP_H

#include <stddef.h>
#include <stdint.h>

namespace hugegpu {

struct StartupOwnership {
    bool superStarted;
    bool providerOpened;
    bool workLoopCreated;
    bool commandGateAttached;
    bool busMasterVerificationRequired;
    bool busMasterDisableVerified;
    bool memorySpaceChanged;
    bool bar0Mapped;
    bool diagnosticSnapshotPublished;
    bool serviceRegistered;
};

enum class CleanupAction : uint8_t {
    WithdrawService = 0,
    ReleaseDiagnosticSnapshot,
    UnmapBar0,
    RestoreMemorySpacePolicy,
    VerifyBusMasterDisabled,
    RemoveCommandGate,
    ReleaseWorkLoop,
    CloseProvider,
    BalanceSuperStop,
};

struct CleanupPlan {
    CleanupAction actions[9];
    size_t count;
};

CleanupPlan makeCleanupPlan(const StartupOwnership &ownership);

class CleanupTracker {
public:
    explicit CleanupTracker(const StartupOwnership &ownership)
        : ownership_(ownership)
    {
    }

    CleanupPlan beginShutdown()
    {
        if (shutdownStarted_) {
            return CleanupPlan{};
        }
        shutdownStarted_ = true;
        return makeCleanupPlan(ownership_);
    }

private:
    StartupOwnership ownership_;
    bool shutdownStarted_ = false;
};

} // namespace hugegpu

#endif
