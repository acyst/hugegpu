// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_NVIDIAGPUSERVICE_H
#define HUGEGPU_KEXT_NVIDIAGPUSERVICE_H

#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>

#include "kext/device/DeviceState.h"
#include "kext/device/StartupController.h"
#include "kext/platform/KextStartupPlatform.h"

class DiagnosticUserClient;
class IOService;

class NvidiaGpuService : public IOService {
    OSDeclareDefaultStructors(NvidiaGpuService);

public:
    bool start(IOService *provider) override;
    void stop(IOService *provider) override;
    bool willTerminate(IOService *provider, IOOptionBits options) override;
    bool didTerminate(IOService *provider,
                      IOOptionBits options,
                      bool *defer) override;
    void systemWillShutdown(IOOptionBits specifier) override;
    void free() override;

    // Diagnostic UserClient boundary (docs/07 Section 7). Exactly one
    // connection of type HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC is allowed.
    IOReturn newUserClient(task_t owningTask,
                           void *securityID,
                           UInt32 type,
                           OSDictionary *properties,
                           IOUserClient **handler) override;
    void releaseUserClient(DiagnosticUserClient *client);

    // Superclass balancing helpers invoked by the KDK StartupPlatform adapter
    // (KextStartupPlatform::startSuperclass/stopSuperclass). The controller
    // decides exactly once whether these run.
    bool startSuperclass();
    bool stopSuperclass();

    // Test-visible diagnostic accessors used by host mock tests and, on the
    // target, by the driver-state diagnostic query.
    hugegpu::DeviceState deviceState() const;
    bool shutdownComplete() const;
    bool snapshotPublished() const;
    const hugegpu::DiagnosticSnapshotStore &diagnosticSnapshotStore() const;

private:
    hugegpu::KextStartupPlatform platform_;
    hugegpu::StartupController controller_;
    IOService *provider_ = nullptr;
    DiagnosticUserClient *userClient_ = nullptr;
};

#endif
