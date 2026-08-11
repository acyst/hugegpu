// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_STARTUPCONTROLLER_H
#define HUGEGPU_KEXT_DEVICE_STARTUPCONTROLLER_H

#include "kext/device/DeviceState.h"
#include "kext/device/StartupCleanup.h"
#include "kext/diagnostics/DiagnosticEventState.h"

#include <stdint.h>

namespace hugegpu {

enum class StartupMode : uint8_t {
    LifecycleOnly = 0,
    PciSnapshot,
    Bar0Identity,
};

class StartupPlatform {
public:
    virtual ~StartupPlatform() = default;

    virtual bool startSuperclass() = 0;
    virtual bool validateProvider() = 0;
    virtual bool openProvider() = 0;
    virtual bool createWorkLoop() = 0;
    virtual bool attachCommandGate() = 0;
    virtual bool disableBusMaster() = 0;
    virtual bool capturePciSnapshot() = 0;
    virtual bool enableMemorySpace(bool *changed) = 0;
    virtual bool mapBar0() = 0;
    virtual bool readIdentity() = 0;
    virtual bool publishDiagnosticSnapshot(
        StartupMode mode,
        DeviceState snapshotState,
        const DiagnosticEventSnapshot &events) = 0;
    virtual bool registerService() = 0;

    virtual bool withdrawService() = 0;
    virtual bool releaseDiagnosticSnapshot() = 0;
    virtual bool unmapBar0() = 0;
    virtual bool restoreMemorySpacePolicy() = 0;
    virtual bool verifyBusMasterDisabled() = 0;
    virtual bool removeCommandGate() = 0;
    virtual bool releaseWorkLoop() = 0;
    virtual bool closeProvider() = 0;
    virtual bool stopSuperclass() = 0;
};

class StartupController {
public:
    StartupController() = default;

    explicit StartupController(StartupPlatform &platform)
        : platform_(&platform)
    {
    }

    void setPlatform(StartupPlatform *platform)
    {
        platform_ = platform;
    }

    bool start(StartupMode mode);
    bool shutdown();

    DeviceState state() const
    {
        return stateMachine_.state();
    }

    StartupError firstError() const
    {
        return stateMachine_.firstError();
    }

    const StartupOwnership &ownership() const
    {
        return ownership_;
    }

    bool shutdownStarted() const
    {
        return shutdownStarted_;
    }

    bool shutdownComplete() const
    {
        return shutdownComplete_;
    }

    bool deviceSafetyUnverified() const
    {
        return deviceSafetyUnverified_;
    }

    DiagnosticEventSnapshot events() const
    {
        return eventState_.snapshot();
    }

    static EventId errorEventIdForTest(StartupError error)
    {
        return errorEventId(error);
    }

private:
    bool failStart(StartupError error);
    bool publishDiagnostics(StartupMode mode);
    bool executeCleanupAction(CleanupAction action);
    static bool cleanupMayContinueAfterFailure(CleanupAction action);
    void clearOwnership(CleanupAction action);
    bool hasCleanupObligations() const;
    static StartupMode normalizeMode(StartupMode mode);
    static EventId errorEventId(StartupError error);
    void recordError(StartupError error);

    StartupPlatform *platform_ = nullptr;
    DeviceStateMachine stateMachine_;
    DiagnosticEventState eventState_;
    StartupOwnership ownership_ = {};
    bool startAttempted_ = false;
    bool shutdownStarted_ = false;
    bool shutdownComplete_ = false;
    bool deviceSafetyUnverified_ = false;
};

} // namespace hugegpu

#endif
