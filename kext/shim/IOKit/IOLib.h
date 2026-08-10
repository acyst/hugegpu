// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_IOLIB_H
#define HUGEGPU_SHIM_IOKIT_IOLIB_H

// Mock-only stand-in for the IOLib surface used by kext/platform/MmioRegion.cpp.
// Host mock build only; see kext/shim/IOKit/IOTypes.h for the caveat.
//
// Reference: xnu/iokit/IOKit/IOLib.h.

#include "kext/shim/IOKit/IOTypes.h"
#include "kext/shim/libkern/OSObject.h"

#endif
