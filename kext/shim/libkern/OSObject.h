// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_LIBKERN_OSOBJECT_H
#define HUGEGPU_SHIM_LIBKERN_OSOBJECT_H

// Mock-only stand-in for the libkern OSObject/refcount model, the
// OSDeclareDefaultStructors / OSDefineMetaClassAndStructors macros, and
// OSDynamicCast.
//
// Host mock build only. See kext/shim/IOKit/IOTypes.h for the scope and
// verification caveat. The integer shimClassTag() is a mock-only substitute for
// the IOKit meta-class used by OSDynamicCast; it is not a KDK API. Integer tags
// (not string-literal pointer comparison) keep OSDynamicCast deterministic
// across optimization and sanitizer builds.
//
// Reference for the type shapes: xnu/libkern/libkern/OSObject.h and
// xnu/libkern/c++/OSMetaClass.h.

#include "kext/shim/IOKit/IOTypes.h"

#include <stdint.h>

#define OSDeclareDefaultStructors(className)
#define OSDefineMetaClassAndStructors(className, superClassName)

enum ShimClassTag : uint32_t {
    kShimTagOSObject = 0,
    kShimTagIOService,
    kShimTagIOPCIDevice,
    kShimTagIOWorkLoop,
    kShimTagIOCommandGate,
    kShimTagIOMemoryMap,
    kShimTagIOMemoryDescriptor,
};

class OSObject {
public:
    virtual ~OSObject() = default;

    virtual uint32_t shimClassTag() const
    {
        return kShimTagOSObject;
    }

    virtual void retain()
    {
        retainCount_++;
    }

    virtual void release()
    {
        if (retainCount_ > 0) {
            retainCount_--;
            if (retainCount_ == 0) {
                delete this;
            }
        }
    }

private:
    unsigned int retainCount_ = 1;
};

template <typename T>
T *OSDynamicCastImpl(OSObject *object)
{
    if (object == nullptr) {
        return nullptr;
    }
    if (object->shimClassTag() == T::shimClassTagStatic()) {
        return static_cast<T *>(object);
    }
    return nullptr;
}

#define OSDynamicCast(type, inst) (::OSDynamicCastImpl<type>((inst)))

#endif
