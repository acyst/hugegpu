// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOUSERCLIENT_H
#define HUGEGPU_SHIM_IOKIT_IOUSERCLIENT_H

// Mock-only stand-in for the IOUserClient surface exercised by the Kext
// diagnostic UserClient. Host mock build only; see kext/shim/IOKit/IOTypes.h
// for the verification caveat.
//
// The real IOUserClient is declared abstract with
// OSDeclareAbstractStructorsWithDispatch (xnu/iokit/IOKit/IOUserClient.h:190).
// The shim keeps only the override signatures the project class uses:
// initWithTask, clientClose, and externalMethod with the structure
// in/out argument fields (IOUserClient.h:134-143, 222, 313, 322). The
// IOExternalMethodDispatch2022 fields (allowAsync, checkEntitlement) are not
// part of the classic override shape and are deliberately absent here;
// docs/07 Section 13.5 records the classic-override decision.
//
// Reference: xnu/iokit/IOKit/IOUserClient.h.

#include "kext/shim/IOKit/IOService.h"

class OSDictionary;

struct IOExternalMethodArguments {
    uint32_t version;
    uint32_t selector;
    const void *structureInput;
    uint32_t structureInputSize;
    void *structureOutput;
    uint32_t structureOutputSize;
};

constexpr uint32_t kIOExternalMethodArgumentsCurrentVersion = 2;

typedef IOReturn (*IOExternalMethodAction)(OSObject *target,
                                           void *reference,
                                           IOExternalMethodArguments *arguments);

struct IOExternalMethodDispatch {
    IOExternalMethodAction function;
    uint32_t checkScalarInputCount;
    uint32_t checkStructureInputSize;
    uint32_t checkScalarOutputCount;
    uint32_t checkStructureOutputSize;
};

class IOUserClient : public IOService {
public:
    inline static OSMetaClass gMetaClass = {};

    IOUserClient() = default;

    explicit IOUserClient(const OSMetaClass *metaClass)
        : IOService(metaClass)
    {
    }

    static constexpr ShimClassTag shimClassTagStatic()
    {
        return kShimTagIOUserClient;
    }

    uint32_t shimClassTag() const override
    {
        return kShimTagIOUserClient;
    }

    const OSMetaClass *getMetaClass() const override
    {
        return &gMetaClass;
    }

    virtual bool initWithTask(task_t owningTask,
                              void *securityID,
                              UInt32 type,
                              OSDictionary *properties)
    {
        (void)owningTask;
        (void)securityID;
        (void)type;
        (void)properties;
        return true;
    }

    virtual IOReturn clientClose()
    {
        return kIOReturnSuccess;
    }

    virtual IOReturn externalMethod(uint32_t selector,
                                    IOExternalMethodArguments *arguments,
                                    IOExternalMethodDispatch *dispatch = nullptr,
                                    OSObject *target = nullptr,
                                    void *reference = nullptr)
    {
        (void)selector;
        (void)arguments;
        (void)dispatch;
        (void)target;
        (void)reference;
        return kIOReturnUnsupported;
    }
};

#endif
