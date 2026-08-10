// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DEVICE_PCISNAPSHOT_H
#define HUGEGPU_KEXT_DEVICE_PCISNAPSHOT_H

#include <stddef.h>
#include <stdint.h>

namespace hugegpu {

constexpr uint16_t kPciCommandIoSpace = 1U << 0;
constexpr uint16_t kPciCommandMemorySpace = 1U << 1;
constexpr uint16_t kPciCommandBusMaster = 1U << 2;

struct PciCommandSequence {
    uint16_t commandAtOpen;
    uint16_t commandAfterBusMasterDisable;
    uint16_t commandAfterMemoryEnable;
};

enum class PciCommandValidation : uint8_t {
    Valid = 0,
    BusMasterStillEnabled,
    MemorySpaceNotEnabled,
    MemorySpaceChangedTooEarly,
    IoSpaceChanged,
    UnexpectedCommandChange,
};

PciCommandValidation validateBusMasterDisableSequence(uint16_t commandAtOpen,
                                                      uint16_t commandAfterDisable);
PciCommandValidation validatePciCommandSequence(const PciCommandSequence &sequence);

struct BarDescriptor {
    uint8_t resourceIndex;
    uint8_t configRegister;
    uint8_t isMemory;
    uint8_t isMappable;
    uint64_t lengthBytes;
};

bool validateBarDescriptor(const BarDescriptor &bar, uint64_t minimumLengthBytes);
bool barContainsRange(uint64_t lengthBytes, uint64_t offsetBytes, uint64_t widthBytes);

enum class CapabilityWalkStatus : uint8_t {
    Valid = 0,
    OutOfBounds,
    Misaligned,
    Cycle,
    Truncated,
    TooManyEntries,
};

struct CapabilityWalkResult {
    CapabilityWalkStatus status;
    uint8_t unknownCapabilityFound;
    uint16_t visitedCount;
    uint16_t firstUnknownId;
    uint16_t reserved1;
};

CapabilityWalkResult validateStandardCapabilityList(const uint8_t *config,
                                                    size_t configSize,
                                                    uint8_t firstOffset,
                                                    uint16_t maximumEntries);

CapabilityWalkResult validateExtendedCapabilityList(const uint8_t *config,
                                                    size_t configSize,
                                                    uint16_t firstOffset,
                                                    uint16_t maximumEntries);

} // namespace hugegpu

#endif
