// SPDX-License-Identifier: GPL-2.0-only
#include "kext/NvidiaGpuService.h"

#include "kext/diagnostics/DiagnosticUserClient.h"

#define super IOService

// The real IOKit macro declares and defines the complete constructor/meta-class
// surface. The member objects are bound to this service in start(), after the
// standard IOKit construction phase has completed.
OSDefineMetaClassAndStructors(NvidiaGpuService, IOService);

bool NvidiaGpuService::start(IOService *provider)
{
    if (provider == nullptr || provider_ != nullptr) {
        return false;
    }
    provider_ = provider;
    platform_.setService(this);
    controller_.setPlatform(&platform_);
    platform_.setProvider(provider);

    // The current development personality is LifecycleOnly. The PciSnapshot
    // and Bar0Identity personalities remain gated on the KDK command/status
    // and BAR mapping audits (docs/01 section 26.3, docs/05 section 9).
    if (!controller_.start(hugegpu::StartupMode::LifecycleOnly)) {
        provider_ = nullptr;
        return false;
    }
    return true;
}

bool NvidiaGpuService::startSuperclass()
{
    return super::start(provider_);
}

bool NvidiaGpuService::stopSuperclass()
{
    super::stop(provider_);
    return true;
}

void NvidiaGpuService::stop(IOService *provider)
{
    (void)provider;
    controller_.shutdown();
}

bool NvidiaGpuService::willTerminate(IOService *provider, IOOptionBits options)
{
    controller_.shutdown();
    return super::willTerminate(provider, options);
}

bool NvidiaGpuService::didTerminate(IOService *provider,
                                    IOOptionBits options,
                                    bool *defer)
{
    controller_.shutdown();
    if (defer != nullptr) {
        *defer = false;
    }
    return super::didTerminate(provider, options, defer);
}

void NvidiaGpuService::systemWillShutdown(IOOptionBits specifier)
{
    controller_.shutdown();
    super::systemWillShutdown(specifier);
}

void NvidiaGpuService::free()
{
    controller_.shutdown();
    super::free();
}

hugegpu::DeviceState NvidiaGpuService::deviceState() const
{
    return controller_.state();
}

bool NvidiaGpuService::shutdownComplete() const
{
    return controller_.shutdownComplete();
}

bool NvidiaGpuService::snapshotPublished() const
{
    return platform_.snapshotStore().published();
}

const hugegpu::DiagnosticSnapshotStore &NvidiaGpuService::diagnosticSnapshotStore() const
{
    return platform_.snapshotStore();
}

IOReturn NvidiaGpuService::newUserClient(task_t owningTask,
                                         void *securityID,
                                         UInt32 type,
                                         OSDictionary *properties,
                                         IOUserClient **handler)
{
    if (handler == nullptr) {
        return kIOReturnBadArgument;
    }
    *handler = nullptr;

    if (type != HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC) {
        return kIOReturnBadArgument;
    }
    if (userClient_ != nullptr) {
        return kIOReturnExclusiveAccess;
    }

    DiagnosticUserClient *client = new DiagnosticUserClient;
    if (client == nullptr ||
        !client->initWithTask(owningTask, securityID, type, properties)) {
        if (client != nullptr) {
            client->release();
        }
        return kIOReturnNoMemory;
    }
    client->setService(this);
    client->setStore(&platform_.snapshotStore(), hugegpu::kKextDriverBuildId);

    // The +1 from new transfers to the caller through *handler; the service
    // stores only the pointer for the single-client check. clientClose clears
    // it before IOKit releases the object (docs/07 Section 13.6).
    userClient_ = client;
    *handler = client;
    return kIOReturnSuccess;
}

void NvidiaGpuService::releaseUserClient(DiagnosticUserClient *client)
{
    if (userClient_ == client) {
        userClient_ = nullptr;
    }
}
