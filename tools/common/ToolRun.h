// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TOOLS_COMMON_TOOLRUN_H
#define HUGEGPU_TOOLS_COMMON_TOOLRUN_H

// Bounded version+snapshot query loop shared by the hardware tools
// (docs/07 Section 7.2 and 20.5-20.7). The transport is injected so the loop
// logic is host-testable; platform transports implement DiagnosticTransport.

#include "shared/abi/DiagnosticAbi.h"
#include "shared/abi/ProtocolAbi.h"
#include "tools/common/DiagnosticTransport.h"

#include <stdint.h>

namespace hugegpu::tools {

struct ToolRunResult {
    bool succeeded = false;
    const char *failureReason = nullptr;
    uint64_t driverBuildId = 0;
};

// Runs `iterations` version+snapshot query pairs through `transport` with a
// total time budget of `timeoutMs` milliseconds (0 disables the budget). Each
// query must succeed, the protocol version must match, and the snapshot mode
// must equal `expectedMode`. The first failure is returned; the reason string
// is a static literal and remains valid.
ToolRunResult runBoundedQueries(DiagnosticTransport &transport,
                                uint32_t iterations,
                                uint32_t timeoutMs,
                                HugeGpuDiagnosticMode expectedMode);

} // namespace hugegpu::tools

#endif
