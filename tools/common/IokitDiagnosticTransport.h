// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TOOLS_COMMON_IOKITDIAGNOSTICTRANSPORT_H
#define HUGEGPU_TOOLS_COMMON_IOKITDIAGNOSTICTRANSPORT_H

// User-space IOKit transport for the diagnostic protocol (docs/07 Section 7).
// It finds the published HugeGpuKext service by IOClass and bundle identifier,
// opens one connection of type HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC, and issues
// the single dispatch external method
// (HUGEGPU_USERCLIENT_METHOD_DISPATCH) with the protocol selector in the
// request body (docs/07 Section 13.4).
//
// macOS-only: the implementation file is compiled only on APPLE platforms.
// On other platforms the class is declared but never instantiated, so the
// portable host library and sanitizer builds are unaffected
// (docs/07 Section 13.7).

#include "shared/abi/DiagnosticAbi.h"
#include "shared/abi/ProtocolAbi.h"
#include "tools/common/DiagnosticTransport.h"

#if defined(__APPLE__)
#include <IOKit/IOKitLib.h>
#endif

namespace hugegpu::tools {

class IokitDiagnosticTransport final : public DiagnosticTransport {
public:
    IokitDiagnosticTransport();
    ~IokitDiagnosticTransport() override;

    bool available() const override;
    HugeGpuProtocolStatus queryVersion(uint32_t *protocolVersion,
                                       uint64_t *driverBuildId) override;
    HugeGpuProtocolStatus querySnapshot(HugeGpuDiagnosticSnapshot *snapshot) override;

private:
    HugeGpuProtocolStatus call(HugeGpuProtocolSelector selector,
                               void *response,
                               size_t responseSize) const;

#if defined(__APPLE__)
    io_service_t service_ = MACH_PORT_NULL;
    io_connect_t connection_ = 0;
#endif
};

} // namespace hugegpu::tools

#endif
