// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICUSERCLIENT_H
#define HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICUSERCLIENT_H

#include <IOKit/IOUserClient.h>

#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "shared/abi/ProtocolAbi.h"

class NvidiaGpuService;

// Read-only diagnostic IOUserClient (docs/07 Section 7). It exposes exactly
// the four protocol selectors through a single external-method entry point
// (HUGEGPU_USERCLIENT_METHOD_DISPATCH); all parsing and validation happens in
// the IOKit-free DiagnosticProtocol core. No selector can reach MMIO, PCI
// config, DMA, interrupt, firmware, or BAR state.
//
// The store is owned by KextStartupPlatform (member of NvidiaGpuService);
// IOKit closes clients before IOService::free, so the store outlives the
// client (docs/07 Section 13.6).
class DiagnosticUserClient final : public IOUserClient {
    OSDeclareDefaultStructors(DiagnosticUserClient);

public:
    bool initWithTask(task_t owningTask,
                      void *securityID,
                      UInt32 type,
                      OSDictionary *properties) override;
    IOReturn clientClose() override;
    IOReturn externalMethod(uint32_t selector,
                            IOExternalMethodArguments *arguments,
                            IOExternalMethodDispatch *dispatch,
                            OSObject *target,
                            void *reference) override;

    // Bound once in NvidiaGpuService::newUserClient before the handler is
    // returned; both are null until then.
    void setStore(const hugegpu::DiagnosticSnapshotStore *store,
                  uint64_t driverBuildId);
    void setService(NvidiaGpuService *service);

private:
    const hugegpu::DiagnosticSnapshotStore *store_ = nullptr;
    uint64_t driverBuildId_ = 0;
    NvidiaGpuService *service_ = nullptr;
};

#endif
