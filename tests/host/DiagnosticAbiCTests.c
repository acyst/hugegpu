// SPDX-License-Identifier: GPL-2.0-only
#include "shared/abi/DiagnosticAbi.h"

int main(void)
{
    struct HugeGpuDiagnosticSnapshot snapshot = {0};
    HugeGpuDiagnosticMode mode = kHugeGpuDiagnosticModeLifecycleOnly;

    return snapshot.header.reserved0 == 0 && snapshot.reserved1[3] == 0 && mode == 0 ? 0 : 1;
}
