// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/ToolJson.h"

namespace hugegpu::tools {
namespace {

void writeEscapedString(FILE *output, const char *text)
{
    fputc('"', output);
    for (const char *cursor = text; cursor != nullptr && *cursor != '\0'; cursor++) {
        switch (*cursor) {
        case '"':
            fputs("\\\"", output);
            break;
        case '\\':
            fputs("\\\\", output);
            break;
        case '\n':
            fputs("\\n", output);
            break;
        case '\r':
            fputs("\\r", output);
            break;
        case '\t':
            fputs("\\t", output);
            break;
        default:
            if (static_cast<unsigned char>(*cursor) < 0x20) {
                fprintf(output, "\\u%04x", static_cast<unsigned int>(*cursor));
            } else {
                fputc(*cursor, output);
            }
            break;
        }
    }
    fputc('"', output);
}

} // namespace

void writeToolResultJson(FILE *output, const ToolResult &result)
{
    fprintf(output, "{\n");
    fprintf(output, "  \"tool\": ");
    writeEscapedString(output, result.tool);
    fprintf(output, ",\n");
    fprintf(output, "  \"status\": ");
    writeEscapedString(output, result.status);
    fprintf(output, ",\n");
    fprintf(output, "  \"reason\": ");
    writeEscapedString(output, result.reason);
    fprintf(output, ",\n");
    fprintf(output, "  \"hardware_access\": %s,\n",
            result.hardwareAccess ? "true" : "false");
    fprintf(output, "  \"seed\": %llu,\n",
            static_cast<unsigned long long>(result.seed));
    fprintf(output, "  \"iterations\": %u,\n", result.iterations);
    fprintf(output, "  \"timeout_ms\": %u,\n", result.timeoutMs);
    fprintf(output, "  \"abi_version\": %u,\n", result.abiVersion);
    fprintf(output, "  \"protocol_version\": %u,\n", result.protocolVersion);
    fprintf(output, "  \"driver_build_id\": %llu\n",
            static_cast<unsigned long long>(result.driverBuildId));
    fprintf(output, "}\n");
}

} // namespace hugegpu::tools
