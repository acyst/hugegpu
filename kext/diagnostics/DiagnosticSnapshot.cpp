// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticSnapshot.h"

#include <stdint.h>

namespace hugegpu {

DiagnosticAbiValidation buildDiagnosticSnapshot(
    const DiagnosticSnapshotInput &input,
    HugeGpuDiagnosticSnapshot *output)
{
    if (output == nullptr) {
        return DiagnosticAbiValidation::NullInput;
    }
    if ((input.events.firstErrorEventId == 0 &&
         (input.events.suppressedErrorCount != 0 ||
          input.events.firstErrorDeviceState != 0)) ||
        (input.events.firstErrorEventId != 0 &&
         !isKnownDeviceState(input.events.firstErrorDeviceState))) {
        return DiagnosticAbiValidation::InvalidEventState;
    }

    HugeGpuDiagnosticSnapshot candidate = {};
    candidate.header.size = sizeof(candidate);
    candidate.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    candidate.mode = input.mode;
    candidate.deviceState = static_cast<uint32_t>(input.deviceState);
    candidate.firstEventId = input.events.firstErrorEventId;
    candidate.lastEventId = input.events.lastEventId;
    candidate.suppressedErrorCount = input.events.suppressedErrorCount;
    candidate.commandAtOpen = input.commandSequence.commandAtOpen;
    candidate.commandAfterBusMasterDisable =
        input.commandSequence.commandAfterBusMasterDisable;
    candidate.commandAfterMemoryEnable = input.commandSequence.commandAfterMemoryEnable;
    candidate.identity = input.identity;
    candidate.bar0LengthBytes = input.bar0LengthBytes;
    candidate.driverBuildId = input.driverBuildId;

    const DiagnosticAbiValidation validation = validateDiagnosticSnapshot(candidate);
    if (validation != DiagnosticAbiValidation::Valid) {
        return validation;
    }
    *output = candidate;
    return DiagnosticAbiValidation::Valid;
}

bool nextDiagnosticSnapshotGeneration(uint64_t currentGeneration,
                                      uint64_t *nextGeneration)
{
    if (nextGeneration == nullptr || currentGeneration == UINT64_MAX) {
        return false;
    }
    *nextGeneration = currentGeneration + 1U;
    return true;
}

DiagnosticSnapshotStoreStatus DiagnosticSnapshotStore::publish(
    const HugeGpuDiagnosticSnapshot &snapshot)
{
    if (!online_) {
        return DiagnosticSnapshotStoreStatus::Offline;
    }
    if (validateDiagnosticSnapshot(snapshot) != DiagnosticAbiValidation::Valid) {
        return DiagnosticSnapshotStoreStatus::InvalidSnapshot;
    }
    uint64_t nextGeneration = 0;
    if (!nextDiagnosticSnapshotGeneration(generation_, &nextGeneration)) {
        return DiagnosticSnapshotStoreStatus::GenerationExhausted;
    }

    snapshot_ = snapshot;
    generation_ = nextGeneration;
    published_ = true;
    return DiagnosticSnapshotStoreStatus::Success;
}

DiagnosticSnapshotStoreStatus DiagnosticSnapshotStore::query(
    HugeGpuDiagnosticSnapshot *output) const
{
    if (output == nullptr) {
        return DiagnosticSnapshotStoreStatus::NullOutput;
    }
    if (!online_) {
        return DiagnosticSnapshotStoreStatus::Offline;
    }
    if (!published_) {
        return DiagnosticSnapshotStoreStatus::NotPublished;
    }

    *output = snapshot_;
    return DiagnosticSnapshotStoreStatus::Success;
}

void DiagnosticSnapshotStore::withdraw()
{
    online_ = false;
}

void DiagnosticSnapshotStore::release()
{
    snapshot_ = {};
    published_ = false;
}

} // namespace hugegpu
