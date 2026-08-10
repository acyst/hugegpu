// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHARED_ABI_DIAGNOSTICABI_H
#define HUGEGPU_SHARED_ABI_DIAGNOSTICABI_H

#include <stddef.h>
#include <stdint.h>

#define HUGEGPU_DIAGNOSTIC_ABI_VERSION 1U

typedef uint32_t HugeGpuDiagnosticMode;
enum {
    kHugeGpuDiagnosticModeLifecycleOnly = 0,
    kHugeGpuDiagnosticModePciSnapshot = 1,
    kHugeGpuDiagnosticModeBar0Identity = 2,
};

struct HugeGpuDiagnosticHeader {
    uint32_t size;
    uint16_t version;
    uint16_t reserved0;
};

struct HugeGpuPciIdentity {
    uint16_t vendorId;
    uint16_t deviceId;
    uint16_t subsystemVendorId;
    uint16_t subsystemDeviceId;
    uint8_t revisionId;
    uint8_t programmingInterface;
    uint8_t subclass;
    uint8_t baseClass;
    uint8_t bus;
    uint8_t device;
    uint8_t function;
    uint8_t reserved0;
};

struct HugeGpuDeviceIdentity {
    struct HugeGpuPciIdentity pci;
    uint32_t boot0;
    uint32_t boot1;
    uint16_t chipset;
    uint8_t chipRevision;
    uint8_t identityFlags;
    uint32_t reserved0;
};

struct HugeGpuDiagnosticSnapshot {
    struct HugeGpuDiagnosticHeader header;
    uint32_t mode;
    uint32_t deviceState;
    uint32_t firstEventId;
    uint32_t lastEventId;
    uint32_t suppressedErrorCount;
    uint16_t commandAtOpen;
    uint16_t commandAfterBusMasterDisable;
    uint16_t commandAfterMemoryEnable;
    uint16_t reserved0;
    struct HugeGpuDeviceIdentity identity;
    uint64_t bar0LengthBytes;
    uint64_t driverBuildId;
    uint64_t reserved1[4];
};

#if defined(__cplusplus)
static_assert(sizeof(HugeGpuDiagnosticHeader) == 8, "Diagnostic header ABI drift");
static_assert(sizeof(HugeGpuPciIdentity) == 16, "PCI identity ABI drift");
static_assert(sizeof(HugeGpuDeviceIdentity) == 32, "Device identity ABI drift");
static_assert(sizeof(HugeGpuDiagnosticSnapshot) == 120, "Snapshot ABI drift");
static_assert(offsetof(HugeGpuDiagnosticSnapshot, mode) == 8, "Mode ABI drift");
static_assert(offsetof(HugeGpuDiagnosticSnapshot, identity) == 36,
              "Identity ABI drift");
static_assert(offsetof(HugeGpuDiagnosticSnapshot, bar0LengthBytes) == 72,
              "BAR0 length ABI drift");
static_assert(offsetof(HugeGpuDiagnosticSnapshot, reserved1) == 88,
              "Reserved ABI drift");
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(struct HugeGpuDiagnosticHeader) == 8, "Diagnostic header ABI drift");
_Static_assert(sizeof(struct HugeGpuPciIdentity) == 16, "PCI identity ABI drift");
_Static_assert(sizeof(struct HugeGpuDeviceIdentity) == 32, "Device identity ABI drift");
_Static_assert(sizeof(struct HugeGpuDiagnosticSnapshot) == 120, "Snapshot ABI drift");
_Static_assert(offsetof(struct HugeGpuDiagnosticSnapshot, mode) == 8, "Mode ABI drift");
_Static_assert(offsetof(struct HugeGpuDiagnosticSnapshot, identity) == 36,
               "Identity ABI drift");
_Static_assert(offsetof(struct HugeGpuDiagnosticSnapshot, bar0LengthBytes) == 72,
               "BAR0 length ABI drift");
_Static_assert(offsetof(struct HugeGpuDiagnosticSnapshot, reserved1) == 88,
               "Reserved ABI drift");
#endif

#endif
