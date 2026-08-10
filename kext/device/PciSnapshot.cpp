// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/PciSnapshot.h"

namespace hugegpu {

PciCommandValidation validateBusMasterDisableSequence(uint16_t commandAtOpen,
                                                      uint16_t commandAfterDisable)
{
    if ((commandAfterDisable & kPciCommandBusMaster) != 0) {
        return PciCommandValidation::BusMasterStillEnabled;
    }

    const uint16_t nonBusMasterMask = static_cast<uint16_t>(~kPciCommandBusMaster);
    if ((commandAtOpen & nonBusMasterMask) !=
        (commandAfterDisable & nonBusMasterMask)) {
        if ((commandAtOpen & kPciCommandMemorySpace) !=
            (commandAfterDisable & kPciCommandMemorySpace)) {
            return PciCommandValidation::MemorySpaceChangedTooEarly;
        }
        if ((commandAtOpen & kPciCommandIoSpace) !=
            (commandAfterDisable & kPciCommandIoSpace)) {
            return PciCommandValidation::IoSpaceChanged;
        }
        return PciCommandValidation::UnexpectedCommandChange;
    }
    return PciCommandValidation::Valid;
}

PciCommandValidation validatePciCommandSequence(const PciCommandSequence &sequence)
{
    const PciCommandValidation disableStatus = validateBusMasterDisableSequence(
        sequence.commandAtOpen, sequence.commandAfterBusMasterDisable);
    if (disableStatus != PciCommandValidation::Valid) {
        return disableStatus;
    }
    if ((sequence.commandAfterMemoryEnable & kPciCommandBusMaster) != 0) {
        return PciCommandValidation::BusMasterStillEnabled;
    }

    if ((sequence.commandAfterMemoryEnable & kPciCommandMemorySpace) == 0) {
        return PciCommandValidation::MemorySpaceNotEnabled;
    }

    const uint16_t intendedMask = kPciCommandBusMaster | kPciCommandMemorySpace;
    const uint16_t initialOther = sequence.commandAtOpen & ~intendedMask;
    const uint16_t disabledOther = sequence.commandAfterBusMasterDisable & ~intendedMask;
    const uint16_t enabledOther = sequence.commandAfterMemoryEnable & ~intendedMask;

    if ((sequence.commandAtOpen & kPciCommandIoSpace) !=
            (sequence.commandAfterMemoryEnable & kPciCommandIoSpace)) {
        return PciCommandValidation::IoSpaceChanged;
    }

    if (initialOther != disabledOther || disabledOther != enabledOther) {
        return PciCommandValidation::UnexpectedCommandChange;
    }

    return PciCommandValidation::Valid;
}

bool validateBarDescriptor(const BarDescriptor &bar, uint64_t minimumLengthBytes)
{
    return bar.isMemory != 0 && bar.isMappable != 0 && bar.lengthBytes != 0 &&
           bar.lengthBytes >= minimumLengthBytes;
}

bool barContainsRange(uint64_t lengthBytes, uint64_t offsetBytes, uint64_t widthBytes)
{
    return widthBytes != 0 && offsetBytes <= lengthBytes &&
           widthBytes <= lengthBytes - offsetBytes;
}

CapabilityWalkResult validateStandardCapabilityList(const uint8_t *config,
                                                    size_t configSize,
                                                    uint8_t firstOffset,
                                                    uint16_t maximumEntries)
{
    CapabilityWalkResult result = {CapabilityWalkStatus::Valid, 0, 0, 0, 0};
    if (firstOffset == 0) {
        return result;
    }
    if (config == nullptr || configSize > 256) {
        result.status = CapabilityWalkStatus::OutOfBounds;
        return result;
    }

    bool visited[64] = {};
    uint8_t offset = firstOffset;
    while (offset != 0) {
        if ((offset & 0x03U) != 0) {
            result.status = CapabilityWalkStatus::Misaligned;
            return result;
        }
        if (offset < 0x40U || static_cast<size_t>(offset) + 2U > configSize) {
            result.status = CapabilityWalkStatus::Truncated;
            return result;
        }
        if (result.visitedCount >= maximumEntries) {
            result.status = CapabilityWalkStatus::TooManyEntries;
            return result;
        }

        const uint8_t slot = static_cast<uint8_t>(offset >> 2);
        if (visited[slot]) {
            result.status = CapabilityWalkStatus::Cycle;
            return result;
        }
        visited[slot] = true;
        result.visitedCount++;

        const uint8_t capabilityId = config[offset];
        switch (capabilityId) {
        case 0x01: // Power management
        case 0x05: // MSI
        case 0x10: // PCI Express
        case 0x11: // MSI-X
            break;
        default:
            if (result.unknownCapabilityFound == 0) {
                result.firstUnknownId = capabilityId;
                result.unknownCapabilityFound = 1;
            }
            break;
        }
        offset = config[offset + 1U];
    }

    return result;
}

CapabilityWalkResult validateExtendedCapabilityList(const uint8_t *config,
                                                    size_t configSize,
                                                    uint16_t firstOffset,
                                                    uint16_t maximumEntries)
{
    CapabilityWalkResult result = {CapabilityWalkStatus::Valid, 0, 0, 0, 0};
    if (firstOffset == 0) {
        return result;
    }
    if (config == nullptr || configSize > 4096) {
        result.status = CapabilityWalkStatus::OutOfBounds;
        return result;
    }

    uint64_t visited[16] = {};
    uint16_t offset = firstOffset;
    while (offset != 0) {
        if ((offset & 0x03U) != 0) {
            result.status = CapabilityWalkStatus::Misaligned;
            return result;
        }
        if (offset < 0x100U || static_cast<size_t>(offset) + 4U > configSize) {
            result.status = CapabilityWalkStatus::Truncated;
            return result;
        }
        if (result.visitedCount >= maximumEntries) {
            result.status = CapabilityWalkStatus::TooManyEntries;
            return result;
        }

        const uint16_t slot = static_cast<uint16_t>(offset >> 2);
        const uint16_t word = static_cast<uint16_t>(slot >> 6);
        const uint64_t bit = UINT64_C(1) << (slot & 0x3fU);
        if ((visited[word] & bit) != 0) {
            result.status = CapabilityWalkStatus::Cycle;
            return result;
        }
        visited[word] |= bit;
        result.visitedCount++;

        // Source-confirmed: IOPCIConfigurator::findPCICapability decodes the
        // extended ID from bits 15:0 and the next offset from bits 31:20.
        const uint32_t header = static_cast<uint32_t>(config[offset]) |
                                (static_cast<uint32_t>(config[offset + 1U]) << 8) |
                                (static_cast<uint32_t>(config[offset + 2U]) << 16) |
                                (static_cast<uint32_t>(config[offset + 3U]) << 24);
        const uint16_t capabilityId = static_cast<uint16_t>(header & 0xffffU);
        switch (capabilityId) {
        case 0x0001: // Advanced Error Reporting
        case 0x000d: // Access Control Services
        case 0x000e: // Alternative Routing-ID Interpretation
        case 0x000f: // Address Translation Services
        case 0x0013: // Page Request Interface
        case 0x0015: // Resizable BAR
        case 0x001b: // Process Address Space ID
            break;
        default:
            if (result.unknownCapabilityFound == 0) {
                result.firstUnknownId = capabilityId;
                result.unknownCapabilityFound = 1;
            }
            break;
        }
        offset = static_cast<uint16_t>((header >> 20) & 0xfffU);
    }

    return result;
}

} // namespace hugegpu
