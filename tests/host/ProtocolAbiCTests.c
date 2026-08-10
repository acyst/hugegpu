// SPDX-License-Identifier: GPL-2.0-only
#include "shared/abi/ProtocolAbi.h"

int main(void)
{
    struct HugeGpuDiagnosticRequest request = {0};
    struct HugeGpuProtocolSnapshotResponse snapshot = {0};

    request.header.size = sizeof(request);
    request.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;

    return request.header.size == 16 &&
                   request.selector == 0 &&
                   request.reserved0 == 0 &&
                   snapshot.header.header.size == 0 &&
                   snapshot.header.status == 0 &&
                   HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION == 1U
               ? 0
               : 1;
}
