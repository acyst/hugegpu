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
//
// ADR 0001 (docs/adr/0001-kdk-compile-probe-and-io-kit-macro-alignment.md)
// records that the macro expansion below must match the real
// libkern/c++/OSMetaClass.h shapes so that the host/mock build and the real
// KDK build enforce the same constraints. The real
// OSDeclareDefaultStructors declares the default constructor className(void);
// the real OSDefineMetaClass defines the primary constructor
// className(const OSMetaClass*) with body : super(meta) { }; the real
// OSDefineMetaClassAndStructors additionally defines MetaClass::alloc() and
// the default constructor body. The shim must do the same so that code which
// compiles against the shim also compiles against the real headers.

#include "kext/shim/IOKit/IOTypes.h"

#include <stddef.h>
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

// OSDeclareDefaultStructors mirrors the real libkern/c++/OSMetaClass.h:1776
// expansion: it injects the nested MetaClass type, the gMetaClass static, the
// primary constructor className(const OSMetaClass*), the virtual destructor,
// getMetaClass(), the default constructor className(void), and operator
// new/delete. The private/public/protected transitions match the real macro so
// that an explicit className() declaration in the same header would collide
// the same way it collides against the real headers.
//
// The real macro leaves the privacy state as 'protected:' at the end; this
// shim does the same. Callers that need public access after the macro must
// add 'public:' explicitly.
#define OSDeclareDefaultStructors(className) \
    private: \
    static const OSMetaClass *const superClass; \
    public: \
    static const OSMetaClass *const metaClass; \
    static class MetaClass : public OSMetaClass { \
    public: \
        MetaClass(); \
        virtual OSObject *alloc() const override; \
    } gMetaClass; \
    friend class className ::MetaClass; \
    virtual const OSMetaClass *getMetaClass() const override; \
    protected: \
    className(const OSMetaClass *); \
    virtual ~className() override; \
    public: \
    className(void); \
    static void *operator new(size_t size); \
    protected: \
    static void operator delete(void *mem, size_t size); \
    protected:

// OSDefineMetaClass mirrors the real libkern/c++/OSMetaClass.h:2074. It
// defines gMetaClass, the metaClass/superClass statics, the primary
// constructor className(const OSMetaClass*) with body : super(meta) { }, the
// destructor, getMetaClass(), the MetaClass constructor, and operator
// new/delete. It does NOT define the default ctor body or MetaClass::alloc();
// those come from OSDefineMetaClassAndStructors via OSDefineBasicStructors.
#define OSDefineMetaClass(className, superClassName) \
    className ::MetaClass className ::gMetaClass; \
    const OSMetaClass *const className ::metaClass = &className ::gMetaClass; \
    const OSMetaClass *const className ::superClass = &superClassName ::gMetaClass; \
    className ::className(const OSMetaClass *meta) \
    : superClassName(meta) { } \
    className ::~className() { } \
    const OSMetaClass *className ::getMetaClass() const \
    { return &gMetaClass; } \
    className ::MetaClass::MetaClass() \
    : OSMetaClass() { } \
    void *className ::operator new(size_t size) \
    { return OSObject::operator new(size); } \
    void className ::operator delete(void *mem, size_t size) \
    { OSObject::operator delete(mem, size); }

// OSDefineMetaClassAndStructors mirrors the real
// libkern/c++/OSMetaClass.h:2099. It is OSDefineMetaClass plus
// OSDefineBasicStructors, which defines MetaClass::alloc() returning
// `new className` and the default constructor body
// `className() : superClassName(&gMetaClass) { gMetaClass.instanceConstructed(); }`.
#define OSDefineMetaClassAndStructors(className, superClassName) \
    OSDefineMetaClass(className, superClassName) \
    OSObject *className ::MetaClass::alloc() const \
    { return new className; } \
    className ::className() \
    : superClassName(&gMetaClass) { gMetaClass.instanceConstructed(); }

enum ShimClassTag : uint32_t {
    kShimTagOSObject = 0,
    kShimTagIOService,
    kShimTagIOPCIDevice,
    kShimTagIOWorkLoop,
    kShimTagIOCommandGate,
    kShimTagIOMemoryMap,
    kShimTagIOMemoryDescriptor,
    kShimTagIOUserClient,
};

class OSObject {
public:
    virtual ~OSObject() = default;

    virtual const OSMetaClass *getMetaClass() const
    {
        return nullptr;
    }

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

    static void *operator new(size_t size)
    {
        return __builtin_operator_new(size);
    }

    static void operator delete(void *mem, size_t size)
    {
        (void)size;
        __builtin_operator_delete(mem);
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
