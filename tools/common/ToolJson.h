// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TOOLS_COMMON_TOOLJSON_H
#define HUGEGPU_TOOLS_COMMON_TOOLJSON_H

#include <stdint.h>
#include <stdio.h>

namespace hugegpu::tools {

struct ToolResult {
    const char *tool;
    const char *status;
    const char *reason;
    bool hardwareAccess;
    uint64_t seed;
    uint32_t iterations;
    uint32_t timeoutMs;
    uint32_t abiVersion;
    uint32_t protocolVersion;
    uint64_t driverBuildId;
};

void writeToolResultJson(FILE *output, const ToolResult &result);

} // namespace hugegpu::tools

#endif
