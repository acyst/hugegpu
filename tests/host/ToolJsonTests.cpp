// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/ToolJson.h"
#include "tests/support/TestHarness.h"

#include <stdio.h>
#include <string.h>

using hugegpu::tools::ToolResult;
using hugegpu::tools::writeToolResultJson;

int main()
{
    hugegpu::test::TestContext context;

    const ToolResult result = {
        "gpu-pci-snapshot",
        "deferred",
        "transport unavailable",
        false,
        UINT64_C(0x5eed),
        10,
        500,
        1,
        1,
        UINT64_C(0xabc),
    };

    FILE *file = tmpfile();
    HG_EXPECT(context, file != nullptr);
    if (file == nullptr) {
        return context.finish("ToolJsonTests");
    }
    writeToolResultJson(file, result);

    fflush(file);
    rewind(file);
    char buffer[1024] = {};
    const size_t read = fread(buffer, 1, sizeof(buffer) - 1U, file);
    fclose(file);
    HG_EXPECT(context, read > 0);

    HG_EXPECT(context, strstr(buffer, "\"tool\": \"gpu-pci-snapshot\"") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"status\": \"deferred\"") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"hardware_access\": false") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"seed\": 24301") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"iterations\": 10") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"timeout_ms\": 500") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"abi_version\": 1") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"protocol_version\": 1") != nullptr);
    HG_EXPECT(context, strstr(buffer, "\"driver_build_id\": 2748") != nullptr);

    return context.finish("ToolJsonTests");
}
