// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/IokitDiagnosticTransport.h"

#if defined(__APPLE__)

#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

namespace {
constexpr char kHugeGpuServiceClass[] = "NvidiaGpuService";
}

namespace hugegpu::tools {

IokitDiagnosticTransport::IokitDiagnosticTransport()
{
    CFMutableDictionaryRef matching = IOServiceMatching(kHugeGpuServiceClass);
    if (matching == nullptr) {
        return;
    }
    CFDictionarySetValue(matching,
                         kCFBundleIdentifierKey,
                         CFSTR("org.hugegpu.driver.HugeGpuKext"));

    // IOServiceGetMatchingService consumes the dictionary reference.
    service_ = IOServiceGetMatchingService(kIOMainPortDefault, matching);
    if (service_ == MACH_PORT_NULL) {
        return;
    }

    const kern_return_t result = IOServiceOpen(
        service_,
        mach_task_self(),
        HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC,
        &connection_);
    if (result != kIOReturnSuccess) {
        IOObjectRelease(service_);
        service_ = MACH_PORT_NULL;
        connection_ = 0;
    }
}

IokitDiagnosticTransport::~IokitDiagnosticTransport()
{
    if (connection_ != 0) {
        IOServiceClose(connection_);
        connection_ = 0;
    }
    if (service_ != MACH_PORT_NULL) {
        IOObjectRelease(service_);
        service_ = MACH_PORT_NULL;
    }
}

bool IokitDiagnosticTransport::available() const
{
    return connection_ != 0;
}

HugeGpuProtocolStatus IokitDiagnosticTransport::call(
    HugeGpuProtocolSelector selector,
    void *response,
    size_t responseSize) const
{
    if (connection_ == 0 || response == nullptr) {
        return kHugeGpuProtocolStatusOffline;
    }

    HugeGpuDiagnosticRequest request = {};
    request.header.size = sizeof(request);
    request.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    request.selector = selector;

    size_t outputSize = responseSize;
    const kern_return_t result = IOConnectCallStructMethod(
        connection_,
        HUGEGPU_USERCLIENT_METHOD_DISPATCH,
        &request,
        sizeof(request),
        response,
        &outputSize);
    if (result != kIOReturnSuccess) {
        return kHugeGpuProtocolStatusOffline;
    }
    if (outputSize < sizeof(HugeGpuDiagnosticResponseHeader)) {
        return kHugeGpuProtocolStatusTruncatedRequest;
    }
    return static_cast<HugeGpuDiagnosticResponseHeader *>(response)->status;
}

HugeGpuProtocolStatus IokitDiagnosticTransport::queryVersion(
    uint32_t *protocolVersion,
    uint64_t *driverBuildId)
{
    HugeGpuProtocolVersionResponse response = {};
    const HugeGpuProtocolStatus status = call(
        kHugeGpuProtocolSelectorVersion, &response, sizeof(response));
    if (status == kHugeGpuProtocolStatusSuccess) {
        if (protocolVersion != nullptr) {
            *protocolVersion = response.protocolVersion;
        }
        if (driverBuildId != nullptr) {
            *driverBuildId = response.driverBuildId;
        }
    }
    return status;
}

HugeGpuProtocolStatus IokitDiagnosticTransport::querySnapshot(
    HugeGpuDiagnosticSnapshot *snapshot)
{
    HugeGpuProtocolSnapshotResponse response = {};
    const HugeGpuProtocolStatus status = call(
        kHugeGpuProtocolSelectorSnapshot, &response, sizeof(response));
    if (status == kHugeGpuProtocolStatusSuccess && snapshot != nullptr) {
        *snapshot = response.snapshot;
    }
    return status;
}

} // namespace hugegpu::tools

#endif // defined(__APPLE__)
