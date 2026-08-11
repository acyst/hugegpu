// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticUserClient.h"

#include "kext/NvidiaGpuService.h"
#include "kext/diagnostics/DiagnosticProtocol.h"
#include "kext/platform/KextStartupPlatform.h"

#define super IOUserClient

OSDefineMetaClassAndStructors(DiagnosticUserClient, IOUserClient);

bool DiagnosticUserClient::initWithTask(task_t owningTask,
                                        void *securityID,
                                        UInt32 type,
                                        OSDictionary *properties)
{
    // The classic IOKit pattern requires calling super. All four parameters
    // are intentionally unused: the connection is created by
    // NvidiaGpuService::newUserClient with the type already validated, and
    // the lowest-security default grants no entitlement checks
    // (docs/07 Section 13.5).
    if (!super::initWithTask(owningTask, securityID, type, properties)) {
        return false;
    }
    return true;
}

IOReturn DiagnosticUserClient::clientClose()
{
    // Clear the service-side single-client reference while this object is
    // still alive (IOKit holds a reference during clientClose). The service
    // holds no additional retain (docs/07 Section 13.6).
    if (service_ != nullptr) {
        service_->releaseUserClient(this);
        service_ = nullptr;
    }
    return kIOReturnSuccess;
}

IOReturn DiagnosticUserClient::externalMethod(
    uint32_t selector,
    IOExternalMethodArguments *arguments,
    IOExternalMethodDispatch *dispatch,
    OSObject *target,
    void *reference)
{
    (void)dispatch;
    (void)target;
    (void)reference;

    if (selector != HUGEGPU_USERCLIENT_METHOD_DISPATCH) {
        return kIOReturnBadArgument;
    }
    if (arguments == nullptr || arguments->structureOutput == nullptr ||
        store_ == nullptr) {
        return kIOReturnBadArgument;
    }

    // The store and build ID are immutable for the life of the service; the
    // protocol object is cheap and carries no state of its own.
    const hugegpu::DiagnosticProtocol protocol(*store_, driverBuildId_);
    const HugeGpuProtocolStatus status = protocol.dispatch(
        arguments->structureInput,
        arguments->structureInputSize,
        arguments->structureOutput,
        arguments->structureOutputSize);

    // Protocol-level errors are encoded in the response header by the dispatch
    // core; marshalling itself succeeded, so the call returns success.
    (void)status;
    return kIOReturnSuccess;
}

void DiagnosticUserClient::setStore(
    const hugegpu::DiagnosticSnapshotStore *store,
    uint64_t driverBuildId)
{
    store_ = store;
    driverBuildId_ = driverBuildId;
}

void DiagnosticUserClient::setService(NvidiaGpuService *service)
{
    service_ = service;
}
