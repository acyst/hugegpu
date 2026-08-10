// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/DeferredTool.h"
#include "tools/common/DiagnosticTransport.h"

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

    hugegpu::tools::UnavailableTransport transport;
    if (!transport.available()) {
        return hugeGpuDeferredTool(toolName,
                                   "LifecycleOnly IOKit transport is not implemented",
                                   options);
    }
    return 0;
}
