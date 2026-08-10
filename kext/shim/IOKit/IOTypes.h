// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOTYPES_H
#define HUGEGPU_SHIM_IOKIT_IOTYPES_H

// Mock-only stand-in for the IOKit fundamental types used by the Kext sources.
//
// This directory is compiled ONLY by the host mock build target
// (hugegpu_kext_shimmed). It is a compile/link shim for host tests and is
// never a substitute for the target KDK headers. Every declaration is an
// unverified KDK API candidate and must be confirmed against the installed
// KDK before the Kext build (docs/05-kdk-configuration-and-platform-bringup.md
// section 9). The shim intentionally implements the smallest surface the Kext
// sources use; it does not claim to model real IOKit behavior.
//
// Reference for the type shapes: xnu/iokit/IOKit/IOTypes.h.

#include <stdint.h>

typedef int32_t IOReturn;
typedef uint32_t IOOptionBits;
typedef uint64_t IOByteCount;
typedef uint64_t IOVirtualAddress;
typedef uint64_t mach_vm_address_t;

constexpr IOReturn kIOReturnSuccess = 0;

#endif
