// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICSNAPSHOT_H
#define HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICSNAPSHOT_H

#include "kext/device/DeviceState.h"
#include "kext/device/PciSnapshot.h"
#include "kext/diagnostics/DiagnosticAbiValidation.h"
#include "kext/diagnostics/DiagnosticEventState.h"
#include "shared/abi/DiagnosticAbi.h"

#include <stdint.h>

namespace hugegpu {

struct DiagnosticSnapshotInput {
    uint32_t mode;
    DeviceState deviceState;
    DiagnosticEventSnapshot events;
    PciCommandSequence commandSequence;
    HugeGpuDeviceIdentity identity;
    uint64_t bar0LengthBytes;
    uint64_t driverBuildId;
};

DiagnosticAbiValidation buildDiagnosticSnapshot(
    const DiagnosticSnapshotInput &input,
    HugeGpuDiagnosticSnapshot *output);
bool nextDiagnosticSnapshotGeneration(uint64_t currentGeneration,
                                      uint64_t *nextGeneration);

enum class DiagnosticSnapshotStoreStatus : uint8_t {
    Success = 0,
    NullOutput,
    NotPublished,
    Offline,
    InvalidSnapshot,
    GenerationExhausted,
};

class DiagnosticSnapshotStore {
public:
    DiagnosticSnapshotStoreStatus publish(const HugeGpuDiagnosticSnapshot &snapshot);
    DiagnosticSnapshotStoreStatus query(HugeGpuDiagnosticSnapshot *output) const;
    void withdraw();
    void release();

    bool published() const
    {
        return published_;
    }

    bool online() const
    {
        return online_;
    }

    uint64_t generation() const
    {
        return generation_;
    }

private:
    HugeGpuDiagnosticSnapshot snapshot_ = {};
    uint64_t generation_ = 0;
    bool published_ = false;
    bool online_ = true;
};

} // namespace hugegpu

#endif
