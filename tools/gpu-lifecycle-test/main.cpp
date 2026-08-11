// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/DeferredTool.h"
#include "tools/common/DiagnosticTransport.h"
#include "tools/common/ToolJson.h"
#include "tools/common/ToolOptions.h"
#include "tools/common/ToolRun.h"

#if defined(__APPLE__)
#include "tools/common/IokitDiagnosticTransport.h"
#endif

int main(int argc, char **argv)
{
    const char *toolName = "gpu-lifecycle-test";
    hugegpu::tools::ToolOptions options;
    const hugegpu::tools::ParseStatus parse =
        hugegpu::tools::parseToolOptions(argc, argv, &options);
    if (parse != hugegpu::tools::ParseStatus::Ok) {
        fprintf(stderr, "%s: %s\n", toolName, hugegpu::tools::parseStatusName(parse));
        return 2;
    }
    if (options.showHelp) {
        hugeGpuToolUsage(toolName);
        return 0;
    }

#if defined(__APPLE__)
    hugegpu::tools::IokitDiagnosticTransport transport;
#else
    hugegpu::tools::UnavailableTransport transport;
#endif
    if (!transport.available()) {
        return hugeGpuDeferredTool(toolName,
                                   "LifecycleOnly IOKit service is not reachable",
                                   options);
    }

    const hugegpu::tools::ToolRunResult run =
        hugegpu::tools::runBoundedQueries(
            transport,
            options.iterations,
            options.timeoutMs,
            kHugeGpuDiagnosticModeLifecycleOnly);
    const hugegpu::tools::ToolResult result = {
        toolName,
        run.succeeded ? "passed" : "failed",
        run.failureReason,
        true,
        options.seed,
        options.iterations,
        options.timeoutMs,
        HUGEGPU_DIAGNOSTIC_ABI_VERSION,
        HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION,
        run.driverBuildId,
    };
    hugegpu::tools::writeToolResultJson(stdout, result);
    return run.succeeded ? 0 : 1;
}
