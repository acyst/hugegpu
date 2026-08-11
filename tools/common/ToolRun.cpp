// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/ToolRun.h"

#include <chrono>

namespace hugegpu::tools {

ToolRunResult runBoundedQueries(DiagnosticTransport &transport,
                                uint32_t iterations,
                                uint32_t timeoutMs,
                                HugeGpuDiagnosticMode expectedMode)
{
    ToolRunResult result = {};
    const auto start = std::chrono::steady_clock::now();

    for (uint32_t iteration = 0; iteration < iterations; iteration++) {
        uint32_t protocolVersion = 0;
        uint64_t queriedBuildId = 0;
        const HugeGpuProtocolStatus versionStatus =
            transport.queryVersion(&protocolVersion, &queriedBuildId);
        if (versionStatus != kHugeGpuProtocolStatusSuccess) {
            result.failureReason = "version query failed";
            return result;
        }
        if (protocolVersion != HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION) {
            result.failureReason = "protocol version mismatch";
            return result;
        }
        result.driverBuildId = queriedBuildId;

        HugeGpuDiagnosticSnapshot snapshot = {};
        const HugeGpuProtocolStatus snapshotStatus =
            transport.querySnapshot(&snapshot);
        if (snapshotStatus != kHugeGpuProtocolStatusSuccess) {
            result.failureReason = "snapshot query failed";
            return result;
        }
        if (snapshot.mode != static_cast<uint32_t>(expectedMode)) {
            result.failureReason = "unexpected snapshot mode";
            return result;
        }

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start);
        if (timeoutMs != 0 &&
            elapsed.count() >= static_cast<int64_t>(timeoutMs)) {
            result.failureReason = "timeout budget exceeded";
            return result;
        }
    }

    result.succeeded = true;
    return result;
}

} // namespace hugegpu::tools
