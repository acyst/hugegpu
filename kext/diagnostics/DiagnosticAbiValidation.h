// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICABIVALIDATION_H
#define HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICABIVALIDATION_H

#include "shared/abi/DiagnosticAbi.h"

#include <stddef.h>
#include <stdint.h>

namespace hugegpu {

enum class DiagnosticAbiValidation : uint8_t {
    Valid = 0,
    NullInput,
    Truncated,
    SizeMismatch,
    UnsupportedVersion,
    ReservedNotZero,
    InvalidMode,
    InvalidDeviceState,
    InvalidEventId,
    InvalidEventState,
    ModeDataNotZero,
    BusMasterEnabled,
    InvalidCommandSequence,
    InvalidBarRange,
    InvalidIdentity,
};

DiagnosticAbiValidation validateDiagnosticHeader(const void *input,
                                                 size_t inputSize,
                                                 uint32_t expectedSize);
DiagnosticAbiValidation validateDiagnosticSnapshot(
    const HugeGpuDiagnosticSnapshot &snapshot);

} // namespace hugegpu

#endif
