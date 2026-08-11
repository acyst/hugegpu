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
typedef uint32_t UInt32;
typedef uint16_t UInt16;
typedef uint8_t UInt8;

// Mach task port used by IOService::newUserClient. The shim never dereferences
// it; the shape follows xnu mach/error.h and IOKit/IOService.h.
typedef void *task_t;

// Values match IOKit/IOReturn.h (sys_iokit 0x38, sub_iokit_common 0).
constexpr IOReturn kIOReturnSuccess = 0;
constexpr IOReturn kIOReturnError = static_cast<int32_t>(0xe00002bcU);
constexpr IOReturn kIOReturnNoMemory = static_cast<int32_t>(0xe00002bdU);
constexpr IOReturn kIOReturnBadArgument = static_cast<int32_t>(0xe00002c2U);
constexpr IOReturn kIOReturnExclusiveAccess = static_cast<int32_t>(0xe00002c5U);
constexpr IOReturn kIOReturnUnsupported = static_cast<int32_t>(0xe00002c7U);

#endif
