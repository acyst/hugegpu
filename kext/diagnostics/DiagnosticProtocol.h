// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICPROTOCOL_H
#define HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICPROTOCOL_H

#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "shared/abi/ProtocolAbi.h"

#include <stddef.h>
#include <stdint.h>

namespace hugegpu {

class DiagnosticProtocol {
public:
    DiagnosticProtocol(const DiagnosticSnapshotStore &store, uint64_t driverBuildId)
        : store_(store), driverBuildId_(driverBuildId)
    {
    }

    HugeGpuProtocolStatus version(HugeGpuProtocolVersionResponse *response) const;
    HugeGpuProtocolStatus snapshot(HugeGpuProtocolSnapshotResponse *response) const;
    HugeGpuProtocolStatus driverState(HugeGpuProtocolDriverStateResponse *response) const;
    HugeGpuProtocolStatus health(HugeGpuProtocolHealthResponse *response) const;

    HugeGpuProtocolStatus dispatch(const void *request,
                                   size_t requestSize,
                                   void *response,
                                   size_t responseCapacity) const;

    static bool isValidSelector(HugeGpuProtocolSelector selector);
    static size_t responseSizeForSelector(HugeGpuProtocolSelector selector);

private:
    const DiagnosticSnapshotStore &store_;
    uint64_t driverBuildId_;
};

} // namespace hugegpu

#endif
