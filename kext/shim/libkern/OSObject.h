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

class OSObject;

// Mock stand-in for the OSMetaClass runtime-type bookkeeping used by the
// OSDefineMetaClass macro family. instanceConstructed/instanceDestructed are
// no-ops; alloc() returns null by default and is overridden per class.
class OSMetaClass {
public:
    virtual ~OSMetaClass() = default;

    virtual OSObject *alloc() const
    {
        return nullptr;
    }

    void instanceConstructed() const
    {
    }

    void instanceDestructed() const
    {
    }
};

// OSDeclareDefaultStructors injects the meta-class instance (gMetaClass) and
// its nested MetaClass type, mirroring the shape of the real xnu macro. The
// constructor of the declaring class (NvidiaGpuService) initializes its
// superclass with &gMetaClass and calls instanceConstructed(), matching the
// SDK macro-generated default constructor.
#define OSDeclareDefaultStructors(className) \
    public: \
    static class MetaClass : public OSMetaClass { \
    public: \
        MetaClass() = default; \
        OSObject *alloc() const override; \
    } gMetaClass;

#define OSDefineMetaClassAndStructors(className, superClassName) \
    className::MetaClass className::gMetaClass;

#define OSDefineMetaClass(className, superClassName) \
    className::MetaClass className::gMetaClass;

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
