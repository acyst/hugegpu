// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHARED_ABI_PROTOCOLABI_H
#define HUGEGPU_SHARED_ABI_PROTOCOLABI_H

#include <stddef.h>
#include <stdint.h>

#include "shared/abi/DiagnosticAbi.h"

#define HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION 1U

// UserClient connection type and external-method selector for the diagnostic
// boundary. The outer method selector is fixed to the single dispatch entry;
// the protocol selector is validated inside the request body by
// DiagnosticProtocol::dispatch (docs/07 Section 13.4).
#define HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC 0U
#define HUGEGPU_USERCLIENT_METHOD_DISPATCH 0U

typedef uint32_t HugeGpuProtocolStatus;
enum {
    kHugeGpuProtocolStatusSuccess = 0,
    kHugeGpuProtocolStatusNullInput = 1,
    kHugeGpuProtocolStatusTruncatedRequest = 2,
    kHugeGpuProtocolStatusUnsupportedVersion = 3,
    kHugeGpuProtocolStatusSizeMismatch = 4,
    kHugeGpuProtocolStatusReservedNotZero = 5,
    kHugeGpuProtocolStatusInvalidSelector = 6,
    kHugeGpuProtocolStatusInsufficientResponse = 7,
    kHugeGpuProtocolStatusNotPublished = 8,
    kHugeGpuProtocolStatusOffline = 9,
};

typedef uint32_t HugeGpuProtocolSelector;
enum {
    kHugeGpuProtocolSelectorVersion = 0,
    kHugeGpuProtocolSelectorSnapshot = 1,
    kHugeGpuProtocolSelectorDriverState = 2,
    kHugeGpuProtocolSelectorHealthCheck = 3,
};

struct HugeGpuDiagnosticRequest {
    struct HugeGpuDiagnosticHeader header;
    uint32_t selector;
    uint32_t reserved0;
};

struct HugeGpuDiagnosticResponseHeader {
    struct HugeGpuDiagnosticHeader header;
    uint32_t status;
    uint32_t reserved0;
};

struct HugeGpuProtocolVersionResponse {
    struct HugeGpuDiagnosticResponseHeader header;
    uint32_t protocolVersion;
    uint32_t reserved0;
    uint64_t driverBuildId;
};

struct HugeGpuProtocolSnapshotResponse {
    struct HugeGpuDiagnosticResponseHeader header;
    struct HugeGpuDiagnosticSnapshot snapshot;
};

struct HugeGpuProtocolDriverStateResponse {
    struct HugeGpuDiagnosticResponseHeader header;
    uint32_t deviceState;
    uint32_t mode;
    uint64_t generation;
};

struct HugeGpuProtocolHealthResponse {
    struct HugeGpuDiagnosticResponseHeader header;
};

#if defined(__cplusplus)
static_assert(sizeof(HugeGpuDiagnosticRequest) == 16, "Request ABI drift");
static_assert(sizeof(HugeGpuDiagnosticResponseHeader) == 16, "Response header ABI drift");
static_assert(sizeof(HugeGpuProtocolVersionResponse) == 32, "Version response ABI drift");
static_assert(sizeof(HugeGpuProtocolSnapshotResponse) == 136,
              "Snapshot response ABI drift");
static_assert(sizeof(HugeGpuProtocolDriverStateResponse) == 32,
              "Driver state response ABI drift");
static_assert(sizeof(HugeGpuProtocolHealthResponse) == 16, "Health response ABI drift");
static_assert(offsetof(HugeGpuProtocolSnapshotResponse, snapshot) == 16,
              "Snapshot payload ABI drift");
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(struct HugeGpuDiagnosticRequest) == 16, "Request ABI drift");
_Static_assert(sizeof(struct HugeGpuDiagnosticResponseHeader) == 16,
               "Response header ABI drift");
_Static_assert(sizeof(struct HugeGpuProtocolVersionResponse) == 32,
               "Version response ABI drift");
_Static_assert(sizeof(struct HugeGpuProtocolSnapshotResponse) == 136,
               "Snapshot response ABI drift");
_Static_assert(sizeof(struct HugeGpuProtocolDriverStateResponse) == 32,
               "Driver state response ABI drift");
_Static_assert(sizeof(struct HugeGpuProtocolHealthResponse) == 16,
               "Health response ABI drift");
_Static_assert(offsetof(struct HugeGpuProtocolSnapshotResponse, snapshot) == 16,
               "Snapshot payload ABI drift");
#endif

#endif
