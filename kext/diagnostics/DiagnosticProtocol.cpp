// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticProtocol.h"

#include <string.h>

namespace hugegpu {
namespace {

void initResponseHeader(HugeGpuDiagnosticResponseHeader &header, size_t size)
{
    memset(&header, 0, sizeof(header));
    header.header.size = static_cast<uint32_t>(size);
    header.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
}

void writeErrorResponse(HugeGpuProtocolStatus status,
                        void *response,
                        size_t responseCapacity)
{
    if (response == nullptr ||
        responseCapacity < sizeof(HugeGpuDiagnosticResponseHeader)) {
        return;
    }
    HugeGpuDiagnosticResponseHeader header = {};
    initResponseHeader(header, sizeof(header));
    header.status = status;
    memcpy(response, &header, sizeof(header));
}

} // namespace

size_t DiagnosticProtocol::responseSizeForSelector(HugeGpuProtocolSelector selector)
{
    switch (selector) {
    case kHugeGpuProtocolSelectorVersion:
        return sizeof(HugeGpuProtocolVersionResponse);
    case kHugeGpuProtocolSelectorSnapshot:
        return sizeof(HugeGpuProtocolSnapshotResponse);
    case kHugeGpuProtocolSelectorDriverState:
        return sizeof(HugeGpuProtocolDriverStateResponse);
    case kHugeGpuProtocolSelectorHealthCheck:
        return sizeof(HugeGpuProtocolHealthResponse);
    }
    return 0;
}

bool DiagnosticProtocol::isValidSelector(HugeGpuProtocolSelector selector)
{
    return responseSizeForSelector(selector) != 0;
}

HugeGpuProtocolStatus DiagnosticProtocol::version(
    HugeGpuProtocolVersionResponse *response) const
{
    if (response == nullptr) {
        return kHugeGpuProtocolStatusNullInput;
    }
    initResponseHeader(response->header, sizeof(*response));
    response->header.status = kHugeGpuProtocolStatusSuccess;
    response->protocolVersion = HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION;
    response->driverBuildId = driverBuildId_;
    return kHugeGpuProtocolStatusSuccess;
}

HugeGpuProtocolStatus DiagnosticProtocol::snapshot(
    HugeGpuProtocolSnapshotResponse *response) const
{
    if (response == nullptr) {
        return kHugeGpuProtocolStatusNullInput;
    }
    initResponseHeader(response->header, sizeof(*response));
    if (!store_.online()) {
        response->header.status = kHugeGpuProtocolStatusOffline;
        return kHugeGpuProtocolStatusOffline;
    }
    if (!store_.published()) {
        response->header.status = kHugeGpuProtocolStatusNotPublished;
        return kHugeGpuProtocolStatusNotPublished;
    }
    const DiagnosticSnapshotStoreStatus status = store_.query(&response->snapshot);
    if (status != DiagnosticSnapshotStoreStatus::Success) {
        response->header.status = kHugeGpuProtocolStatusNotPublished;
        return kHugeGpuProtocolStatusNotPublished;
    }
    response->header.status = kHugeGpuProtocolStatusSuccess;
    return kHugeGpuProtocolStatusSuccess;
}

HugeGpuProtocolStatus DiagnosticProtocol::driverState(
    HugeGpuProtocolDriverStateResponse *response) const
{
    if (response == nullptr) {
        return kHugeGpuProtocolStatusNullInput;
    }
    initResponseHeader(response->header, sizeof(*response));
    if (!store_.online()) {
        response->header.status = kHugeGpuProtocolStatusOffline;
        return kHugeGpuProtocolStatusOffline;
    }
    if (!store_.published()) {
        response->header.status = kHugeGpuProtocolStatusNotPublished;
        return kHugeGpuProtocolStatusNotPublished;
    }

    HugeGpuDiagnosticSnapshot current = {};
    const DiagnosticSnapshotStoreStatus status = store_.query(&current);
    if (status != DiagnosticSnapshotStoreStatus::Success) {
        response->header.status = kHugeGpuProtocolStatusNotPublished;
        return kHugeGpuProtocolStatusNotPublished;
    }
    response->deviceState = current.deviceState;
    response->mode = current.mode;
    response->generation = store_.generation();
    response->header.status = kHugeGpuProtocolStatusSuccess;
    return kHugeGpuProtocolStatusSuccess;
}

HugeGpuProtocolStatus DiagnosticProtocol::health(
    HugeGpuProtocolHealthResponse *response) const
{
    if (response == nullptr) {
        return kHugeGpuProtocolStatusNullInput;
    }
    initResponseHeader(response->header, sizeof(*response));
    if (!store_.online()) {
        response->header.status = kHugeGpuProtocolStatusOffline;
        return kHugeGpuProtocolStatusOffline;
    }
    response->header.status = kHugeGpuProtocolStatusSuccess;
    return kHugeGpuProtocolStatusSuccess;
}

HugeGpuProtocolStatus DiagnosticProtocol::dispatch(const void *request,
                                                   size_t requestSize,
                                                   void *response,
                                                   size_t responseCapacity) const
{
    if (request == nullptr || response == nullptr) {
        writeErrorResponse(kHugeGpuProtocolStatusNullInput, response, responseCapacity);
        return kHugeGpuProtocolStatusNullInput;
    }
    if (requestSize < sizeof(HugeGpuDiagnosticRequest)) {
        writeErrorResponse(kHugeGpuProtocolStatusTruncatedRequest,
                           response,
                           responseCapacity);
        return kHugeGpuProtocolStatusTruncatedRequest;
    }

    HugeGpuDiagnosticRequest parsed = {};
    memcpy(&parsed, request, sizeof(parsed));
    const DiagnosticAbiValidation headerValidation = validateDiagnosticHeader(
        &parsed, requestSize, sizeof(HugeGpuDiagnosticRequest));
    HugeGpuProtocolStatus errorStatus = kHugeGpuProtocolStatusTruncatedRequest;
    if (headerValidation == DiagnosticAbiValidation::UnsupportedVersion) {
        errorStatus = kHugeGpuProtocolStatusUnsupportedVersion;
    } else if (headerValidation == DiagnosticAbiValidation::SizeMismatch) {
        errorStatus = kHugeGpuProtocolStatusSizeMismatch;
    } else if (headerValidation == DiagnosticAbiValidation::ReservedNotZero) {
        errorStatus = kHugeGpuProtocolStatusReservedNotZero;
    }
    if (headerValidation != DiagnosticAbiValidation::Valid) {
        writeErrorResponse(errorStatus, response, responseCapacity);
        return errorStatus;
    }
    if (parsed.reserved0 != 0) {
        writeErrorResponse(kHugeGpuProtocolStatusReservedNotZero,
                           response,
                           responseCapacity);
        return kHugeGpuProtocolStatusReservedNotZero;
    }
    if (!isValidSelector(parsed.selector)) {
        writeErrorResponse(kHugeGpuProtocolStatusInvalidSelector,
                           response,
                           responseCapacity);
        return kHugeGpuProtocolStatusInvalidSelector;
    }

    const size_t required = responseSizeForSelector(parsed.selector);
    if (responseCapacity < required) {
        writeErrorResponse(kHugeGpuProtocolStatusInsufficientResponse,
                           response,
                           responseCapacity);
        return kHugeGpuProtocolStatusInsufficientResponse;
    }

    memset(response, 0, required);
    switch (parsed.selector) {
    case kHugeGpuProtocolSelectorVersion:
        return version(static_cast<HugeGpuProtocolVersionResponse *>(response));
    case kHugeGpuProtocolSelectorSnapshot:
        return snapshot(static_cast<HugeGpuProtocolSnapshotResponse *>(response));
    case kHugeGpuProtocolSelectorDriverState:
        return driverState(static_cast<HugeGpuProtocolDriverStateResponse *>(response));
    case kHugeGpuProtocolSelectorHealthCheck:
        return health(static_cast<HugeGpuProtocolHealthResponse *>(response));
    }
    writeErrorResponse(kHugeGpuProtocolStatusInvalidSelector, response, responseCapacity);
    return kHugeGpuProtocolStatusInvalidSelector;
}

} // namespace hugegpu
