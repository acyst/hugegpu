// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticAbiValidation.h"

#include "kext/device/DeviceIdentity.h"
#include "kext/device/PciSnapshot.h"
#include "kext/device/SupportedDevices.h"
#include "kext/diagnostics/EventIds.h"

#include <string.h>

namespace hugegpu {
namespace {

bool pciIdentityIsZero(const HugeGpuPciIdentity &pci)
{
    return pci.vendorId == 0 && pci.deviceId == 0 && pci.subsystemVendorId == 0 &&
           pci.subsystemDeviceId == 0 && pci.revisionId == 0 &&
           pci.programmingInterface == 0 && pci.subclass == 0 && pci.baseClass == 0 &&
           pci.bus == 0 && pci.device == 0 && pci.function == 0;
}

bool decodedIdentityIsZero(const HugeGpuDeviceIdentity &identity)
{
    return identity.boot0 == 0 && identity.boot1 == 0 && identity.chipset == 0 &&
           identity.chipRevision == 0 && identity.identityFlags == 0;
}

bool isKnownOrZeroEventId(uint32_t eventId)
{
    return eventId == 0 || isKnownEventId(static_cast<EventId>(eventId));
}

} // namespace

DiagnosticAbiValidation validateDiagnosticHeader(const void *input,
                                                 size_t inputSize,
                                                 uint32_t expectedSize)
{
    if (input == nullptr) {
        return DiagnosticAbiValidation::NullInput;
    }
    if (inputSize < sizeof(HugeGpuDiagnosticHeader)) {
        return DiagnosticAbiValidation::Truncated;
    }

    HugeGpuDiagnosticHeader header = {};
    memcpy(&header, input, sizeof(header));
    if (header.version != HUGEGPU_DIAGNOSTIC_ABI_VERSION) {
        return DiagnosticAbiValidation::UnsupportedVersion;
    }
    if (header.size != expectedSize || inputSize != expectedSize) {
        return DiagnosticAbiValidation::SizeMismatch;
    }
    if (header.reserved0 != 0) {
        return DiagnosticAbiValidation::ReservedNotZero;
    }
    return DiagnosticAbiValidation::Valid;
}

DiagnosticAbiValidation validateDiagnosticSnapshot(
    const HugeGpuDiagnosticSnapshot &snapshot)
{
    const DiagnosticAbiValidation headerStatus =
        validateDiagnosticHeader(&snapshot, sizeof(snapshot), sizeof(snapshot));
    if (headerStatus != DiagnosticAbiValidation::Valid) {
        return headerStatus;
    }
    if (snapshot.mode > kHugeGpuDiagnosticModeBar0Identity) {
        return DiagnosticAbiValidation::InvalidMode;
    }
    if (!isKnownDeviceState(snapshot.deviceState)) {
        return DiagnosticAbiValidation::InvalidDeviceState;
    }
    if ((snapshot.firstEventId != 0 &&
         !isErrorEventId(static_cast<EventId>(snapshot.firstEventId))) ||
        !isKnownOrZeroEventId(snapshot.lastEventId)) {
        return DiagnosticAbiValidation::InvalidEventId;
    }
    if (snapshot.firstEventId == 0 && snapshot.suppressedErrorCount != 0) {
        return DiagnosticAbiValidation::InvalidEventState;
    }
    if (snapshot.reserved0 != 0 || snapshot.identity.pci.reserved0 != 0 ||
        snapshot.identity.reserved0 != 0) {
        return DiagnosticAbiValidation::ReservedNotZero;
    }
    for (uint64_t reserved : snapshot.reserved1) {
        if (reserved != 0) {
            return DiagnosticAbiValidation::ReservedNotZero;
        }
    }

    if (snapshot.identity.identityFlags != 0) {
        return DiagnosticAbiValidation::ReservedNotZero;
    }

    if (snapshot.mode == kHugeGpuDiagnosticModeLifecycleOnly) {
        if (snapshot.commandAtOpen != 0 || snapshot.commandAfterBusMasterDisable != 0 ||
            snapshot.commandAfterMemoryEnable != 0 || snapshot.bar0LengthBytes != 0 ||
            !pciIdentityIsZero(snapshot.identity.pci) ||
            !decodedIdentityIsZero(snapshot.identity)) {
            return DiagnosticAbiValidation::ModeDataNotZero;
        }
        return DiagnosticAbiValidation::Valid;
    }

    if ((snapshot.commandAfterBusMasterDisable & kPciCommandBusMaster) != 0) {
        return DiagnosticAbiValidation::BusMasterEnabled;
    }

    if (snapshot.mode == kHugeGpuDiagnosticModePciSnapshot) {
        if (snapshot.commandAfterMemoryEnable != 0 ||
            !decodedIdentityIsZero(snapshot.identity)) {
            return DiagnosticAbiValidation::ModeDataNotZero;
        }
        if (validateBusMasterDisableSequence(snapshot.commandAtOpen,
                                             snapshot.commandAfterBusMasterDisable) !=
            PciCommandValidation::Valid) {
            return DiagnosticAbiValidation::InvalidCommandSequence;
        }
        return DiagnosticAbiValidation::Valid;
    }

    const PciCommandSequence commandSequence = {
        snapshot.commandAtOpen,
        snapshot.commandAfterBusMasterDisable,
        snapshot.commandAfterMemoryEnable,
    };
    if (validatePciCommandSequence(commandSequence) != PciCommandValidation::Valid) {
        return DiagnosticAbiValidation::InvalidCommandSequence;
    }
    if (!barContainsRange(snapshot.bar0LengthBytes, 0, 8)) {
        return DiagnosticAbiValidation::InvalidBarRange;
    }

    const DeviceIdentity identity = {
        PciIdentityInput{
            snapshot.identity.pci.vendorId,
            snapshot.identity.pci.deviceId,
            snapshot.identity.pci.subsystemVendorId,
            snapshot.identity.pci.subsystemDeviceId,
            snapshot.identity.pci.revisionId,
            snapshot.identity.pci.programmingInterface,
            snapshot.identity.pci.subclass,
            snapshot.identity.pci.baseClass,
        },
        snapshot.identity.boot0,
        snapshot.identity.boot1,
        static_cast<TuringChipset>(snapshot.identity.chipset),
        snapshot.identity.chipRevision,
    };
    if (matchSupportedDevice(identity) != DeviceMatchStatus::Valid) {
        return DiagnosticAbiValidation::InvalidIdentity;
    }
    return DiagnosticAbiValidation::Valid;
}

} // namespace hugegpu
