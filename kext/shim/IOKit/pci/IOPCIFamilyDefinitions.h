// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_PCI_IOPCIFAMILYDEFINITIONS_H
#define HUGEGPU_SHIM_IOKIT_PCI_IOPCIFAMILYDEFINITIONS_H

// Mock-only stand-in for the PCI configuration-space offset constants used by
// the Kext sources. Values are public PCI-SIG configuration offsets. On the
// target KDK these resolve to the IOPCIDevice.h enum members kIOPCIConfig*.
//
// Reference: iopcifamily/IOKit/pci/IOPCIDevice.h (PCI Config Registers enum).

#include <stdint.h>

constexpr uint8_t kIOPCIConfigVendorID = 0x00;
constexpr uint8_t kIOPCIConfigCommand = 0x04;
constexpr uint8_t kIOPCIConfigBaseAddress0 = 0x10;

#endif
