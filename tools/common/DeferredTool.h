// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TOOLS_COMMON_DEFERREDTOOL_H
#define HUGEGPU_TOOLS_COMMON_DEFERREDTOOL_H

#include "shared/abi/DiagnosticAbi.h"
#include "shared/abi/ProtocolAbi.h"
#include "tools/common/ToolJson.h"
#include "tools/common/ToolOptions.h"

#include <stdio.h>

inline int hugeGpuDeferredTool(const char *toolName,
                               const char *purpose,
                               const hugegpu::tools::ToolOptions &options)
{
    fprintf(stderr, "%s: deferred: %s\n", toolName, purpose);

    const hugegpu::tools::ToolResult result = {
        toolName,
        "deferred",
        purpose,
        false,
        options.seed,
        options.iterations,
        options.timeoutMs,
        HUGEGPU_DIAGNOSTIC_ABI_VERSION,
        HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION,
        0,
    };
    hugegpu::tools::writeToolResultJson(stdout, result);
    return 2;
}

inline void hugeGpuToolUsage(const char *toolName)
{
    printf("Usage: %s [--iterations N] [--timeout-ms N] [--seed N] "
           "[--json PATH] [--help]\n",
           toolName);
    printf("  --iterations N   bounded iterations (1..100000)\n");
    printf("  --timeout-ms N   bounded timeout in milliseconds (0..600000)\n");
    printf("  --seed N         deterministic test seed\n");
    printf("  --json PATH      write JSON result to PATH instead of stdout\n");
    printf("  --help           show this help and exit\n");
}

#endif
