// SPDX-License-Identifier: GPL-2.0-only
#include "kext/NvidiaGpuService.h"

#define super IOService

// OSDefineMetaClass rather than OSDefineMetaClassAndStructors because this
// class has a custom constructor. The AndStructors form also defines the
// default constructor (xnu libkern/c++/OSMetaClass.h, OSDefineBasicStructors),
// which would collide with the explicit definition below. alloc() and the
// constructor are therefore defined manually in the shape the AndStructors
// macro would generate.
OSDefineMetaClass(NvidiaGpuService, IOService);

OSObject *NvidiaGpuService::MetaClass::alloc() const
{
    return new NvidiaGpuService;
}

NvidiaGpuService::NvidiaGpuService()
    : super(&gMetaClass), platform_(this), controller_(platform_)
{
    gMetaClass.instanceConstructed();
}

bool NvidiaGpuService::start(IOService *provider)
{
    if (provider == nullptr || provider_ != nullptr) {
        return false;
    }
    provider_ = provider;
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
