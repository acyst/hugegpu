// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOSERVICE_H
#define HUGEGPU_SHIM_IOKIT_IOSERVICE_H

// Mock-only stand-in for the IOService lifecycle surface exercised by
// kext/NvidiaGpuService.*. Host mock build only; see kext/shim/IOKit/IOTypes.h
// for the verification caveat.
//
// Reference: xnu/iokit/IOKit/IOService.h.

#include "kext/shim/libkern/OSObject.h"

class IOUserClient;
class OSDictionary;

class IOService : public OSObject {
public:
    inline static OSMetaClass gMetaClass = {};

    IOService() = default;

    explicit IOService(const OSMetaClass *metaClass)
    {
        (void)metaClass;
    }

    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOService;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOService;
    }

    const OSMetaClass *getMetaClass() const override
    {
        return &gMetaClass;
    }

    virtual bool start(IOService *provider)
    {
        (void)provider;
        return true;
    }

    virtual void stop(IOService *provider)
    {
        (void)provider;
    }

    virtual bool willTerminate(IOService *provider, IOOptionBits options)
    {
        (void)provider;
        (void)options;
        return true;
    }

    virtual bool didTerminate(IOService *provider,
                              IOOptionBits options,
                              bool *defer)
    {
        (void)provider;
        (void)options;
        if (defer != nullptr) {
            *defer = false;
        }
        return true;
    }

    virtual void systemWillShutdown(IOOptionBits specifier)
    {
        (void)specifier;
    }

    virtual void free()
    {
    }

    virtual void registerService()
    {
    }

    virtual IOReturn newUserClient(task_t owningTask,
                                   void *securityID,
                                   UInt32 type,
                                   OSDictionary *properties,
                                   IOUserClient **handler)
    {
        (void)owningTask;
        (void)securityID;
        (void)type;
        (void)properties;
        if (handler != nullptr) {
            *handler = nullptr;
        }
        return kIOReturnUnsupported;
    }
};

#endif
