// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TOOLS_COMMON_DIAGNOSTICTRANSPORT_H
#define HUGEGPU_TOOLS_COMMON_DIAGNOSTICTRANSPORT_H

#include "shared/abi/DiagnosticAbi.h"
#include "shared/abi/ProtocolAbi.h"

#include <stdint.h>

namespace hugegpu::tools {

class DiagnosticTransport {
public:
    virtual ~DiagnosticTransport() = default;

    virtual bool available() const = 0;
    virtual HugeGpuProtocolStatus queryVersion(uint32_t *protocolVersion,
                                               uint64_t *driverBuildId) = 0;
    virtual HugeGpuProtocolStatus querySnapshot(HugeGpuDiagnosticSnapshot *snapshot) = 0;
};

class UnavailableTransport final : public DiagnosticTransport {
public:
    bool available() const override
    {
        return false;
    }

    HugeGpuProtocolStatus queryVersion(uint32_t *, uint64_t *) override
    {
        return kHugeGpuProtocolStatusOffline;
    }

    HugeGpuProtocolStatus querySnapshot(HugeGpuDiagnosticSnapshot *) override
    {
        return kHugeGpuProtocolStatusOffline;
    }
};

} // namespace hugegpu::tools

#endif
