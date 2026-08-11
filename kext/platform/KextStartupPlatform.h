// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_PLATFORM_KEXTSTARTUPPLATFORM_H
#define HUGEGPU_KEXT_PLATFORM_KEXTSTARTUPPLATFORM_H

#include "kext/device/StartupController.h"
#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "kext/platform/PciDevice.h"

#include <stdint.h>

class IOCommandGate;
class IOPCIDevice;
class IOService;
class IOWorkLoop;
class NvidiaGpuService;

namespace hugegpu {

// Driver build identifier recorded in published diagnostic snapshots. ASCII
// "HGP0100" encodes the current 0.1.0 development build tag. This is a
// project constant, not a KDK value.
constexpr uint64_t kKextDriverBuildId = UINT64_C(0x4847503030313030);

// KDK StartupPlatform adapter: the only IOKit-touching implementation of the
// portable StartupPlatform interface. The StartupController owns all state
// transitions, ownership, and cleanup order; this adapter performs no policy
// decisions (docs/05-kdk-configuration-and-platform-bringup.md section 8).
//
// LifecycleOnly operations are implemented concretely. The PCI command-mutation
// and BAR0/identity operations remain fail-closed until the KDK command/status
// and BAR mapping paths are audited (docs/01-kext-skeleton-and-startup.md
// section 26.3 and docs/05 section 9). The LifecycleOnly startup path never
// calls them.
class KextStartupPlatform final : public StartupPlatform {
public:
    KextStartupPlatform() = default;

    explicit KextStartupPlatform(NvidiaGpuService *service)
        : service_(service)
    {
    }

    void setService(NvidiaGpuService *service)
    {
        service_ = service;
    }

    void setProvider(IOService *provider)
    {
        provider_ = provider;
    }

    bool startSuperclass() override;
    bool validateProvider() override;
    bool openProvider() override;
    bool createWorkLoop() override;
    bool attachCommandGate() override;
    bool disableBusMaster() override;
    bool capturePciSnapshot() override;
    bool enableMemorySpace(bool *changed) override;
    bool mapBar0() override;
    bool readIdentity() override;
    bool publishDiagnosticSnapshot(StartupMode mode,
                                   DeviceState snapshotState,
                                   const DiagnosticEventSnapshot &events) override;
    bool registerService() override;

    bool withdrawService() override;
    bool releaseDiagnosticSnapshot() override;
    bool unmapBar0() override;
    bool restoreMemorySpacePolicy() override;
    bool verifyBusMasterDisabled() override;
    bool removeCommandGate() override;
    bool releaseWorkLoop() override;
    bool closeProvider() override;
    bool stopSuperclass() override;

    // Test-visible accessor for host mock tests and hardware diagnostic tools.
    const DiagnosticSnapshotStore &snapshotStore() const
    {
        return snapshotStore_;
    }

private:
    NvidiaGpuService *service_ = nullptr;
    IOService *provider_ = nullptr;
    IOPCIDevice *pciDevice_ = nullptr;
    PciDevice pci_;
    IOWorkLoop *workLoop_ = nullptr;
    IOCommandGate *commandGate_ = nullptr;
    bool commandGateAttached_ = false;
    DiagnosticSnapshotStore snapshotStore_;
};

} // namespace hugegpu

#endif
