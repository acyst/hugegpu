// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/PciSnapshot.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>
#include <stdint.h>

using hugegpu::BarDescriptor;
using hugegpu::CapabilityWalkResult;
using hugegpu::CapabilityWalkStatus;
using hugegpu::PciCommandSequence;
using hugegpu::PciCommandValidation;
using hugegpu::barContainsRange;
using hugegpu::validateBusMasterDisableSequence;
using hugegpu::validateBarDescriptor;
using hugegpu::validateExtendedCapabilityList;
using hugegpu::validatePciCommandSequence;
using hugegpu::validateStandardCapabilityList;

namespace {

void writeExtendedHeader(uint8_t *config,
                         uint16_t offset,
                         uint16_t capabilityId,
                         uint8_t version,
                         uint16_t nextOffset)
{
    const uint32_t header = capabilityId |
                            (static_cast<uint32_t>(version & 0x0fU) << 16) |
                            (static_cast<uint32_t>(nextOffset & 0x0fffU) << 20);
    config[offset] = static_cast<uint8_t>(header);
    config[offset + 1U] = static_cast<uint8_t>(header >> 8);
    config[offset + 2U] = static_cast<uint8_t>(header >> 16);
    config[offset + 3U] = static_cast<uint8_t>(header >> 24);
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0006, 0x0002, 0x0002}) ==
                  PciCommandValidation::Valid);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0006, 0x0006, 0x0002}) ==
                  PciCommandValidation::BusMasterStillEnabled);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0004, 0x0000, 0x0000}) ==
                  PciCommandValidation::MemorySpaceNotEnabled);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0005, 0x0001, 0x0002}) ==
                  PciCommandValidation::IoSpaceChanged);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0104, 0x0000, 0x0002}) ==
                  PciCommandValidation::UnexpectedCommandChange);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0004, 0x0002, 0x0002}) ==
                  PciCommandValidation::MemorySpaceChangedTooEarly);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0002, 0x0002, 0x0002}) ==
                  PciCommandValidation::Valid);
    HG_EXPECT(context,
              validatePciCommandSequence(PciCommandSequence{0x0007, 0x0003, 0x0003}) ==
                  PciCommandValidation::Valid);

    HG_EXPECT(context,
              validateBusMasterDisableSequence(0x0006, 0x0002) ==
                  PciCommandValidation::Valid);
    HG_EXPECT(context,
              validateBusMasterDisableSequence(0x0006, 0x0006) ==
                  PciCommandValidation::BusMasterStillEnabled);
    HG_EXPECT(context,
              validateBusMasterDisableSequence(0x0004, 0x0002) ==
                  PciCommandValidation::MemorySpaceChangedTooEarly);
    HG_EXPECT(context,
              validateBusMasterDisableSequence(0x0005, 0x0000) ==
                  PciCommandValidation::IoSpaceChanged);
    HG_EXPECT(context,
              validateBusMasterDisableSequence(0x0104, 0x0000) ==
                  PciCommandValidation::UnexpectedCommandChange);

    HG_EXPECT(context, validateBarDescriptor(BarDescriptor{0, 0x10, 1, 1, 0x1000}, 8));
    HG_EXPECT(context, !validateBarDescriptor(BarDescriptor{0, 0x10, 0, 1, 0x1000}, 8));
    HG_EXPECT(context, !validateBarDescriptor(BarDescriptor{0, 0x10, 1, 0, 0x1000}, 8));
    HG_EXPECT(context, !validateBarDescriptor(BarDescriptor{0, 0x10, 1, 1, 0}, 0));
    HG_EXPECT(context, !validateBarDescriptor(BarDescriptor{0, 0x10, 1, 1, 4}, 8));
    HG_EXPECT(context, barContainsRange(8, 0, 4));
    HG_EXPECT(context, barContainsRange(8, 4, 4));
    HG_EXPECT(context, !barContainsRange(8, 5, 4));
    HG_EXPECT(context, !barContainsRange(8, 8, 1));
    HG_EXPECT(context, !barContainsRange(8, 0, 0));
    HG_EXPECT(context, !barContainsRange(UINT64_MAX, UINT64_MAX - 1U, 4));
    HG_EXPECT(context, barContainsRange(UINT64_MAX, UINT64_MAX - 3U, 3));

    uint8_t config[256] = {};
    config[0x40] = 0x01;
    config[0x41] = 0x48;
    config[0x48] = 0x10;
    config[0x49] = 0;
    CapabilityWalkResult walk =
        validateStandardCapabilityList(config, sizeof(config), 0x40, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Valid);
    HG_EXPECT(context, walk.visitedCount == 2);

    config[0x49] = 0x40;
    walk = validateStandardCapabilityList(config, sizeof(config), 0x40, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Cycle);

    walk = validateStandardCapabilityList(config, sizeof(config), 0x41, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Misaligned);

    uint8_t shortConfig[0x41] = {};
    walk = validateStandardCapabilityList(shortConfig, sizeof(shortConfig), 0x40, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Truncated);

    config[0x40] = 0xfe;
    config[0x41] = 0;
    walk = validateStandardCapabilityList(config, sizeof(config), 0x40, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Valid);
    HG_EXPECT(context, walk.firstUnknownId == 0xfe);
    HG_EXPECT(context, walk.unknownCapabilityFound == 1);

    walk = validateStandardCapabilityList(nullptr, sizeof(config), 0x40, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::OutOfBounds);
    walk = validateStandardCapabilityList(nullptr, 0, 0, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Valid);
    walk = validateStandardCapabilityList(config, sizeof(config) + 1U, 0x40, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::OutOfBounds);
    walk = validateStandardCapabilityList(config, sizeof(config), 0x3c, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Truncated);

    config[0x40] = 0x01;
    config[0x41] = 0x44;
    config[0x44] = 0x05;
    config[0x45] = 0;
    walk = validateStandardCapabilityList(config, sizeof(config), 0x40, 1);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::TooManyEntries);
    HG_EXPECT(context, walk.visitedCount == 1);

    uint8_t extendedConfig[4096] = {};
    writeExtendedHeader(extendedConfig, 0x100, 0x0001, 1, 0x180);
    writeExtendedHeader(extendedConfig, 0x180, 0x0015, 1, 0);
    walk = validateExtendedCapabilityList(extendedConfig,
                                          sizeof(extendedConfig),
                                          0x100,
                                          16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Valid);
    HG_EXPECT(context, walk.visitedCount == 2);

    walk = validateExtendedCapabilityList(nullptr, 0, 0, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Valid);
    walk = validateExtendedCapabilityList(nullptr, sizeof(extendedConfig), 0x100, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::OutOfBounds);
    walk = validateExtendedCapabilityList(extendedConfig,
                                          sizeof(extendedConfig) + 1U,
                                          0x100,
                                          16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::OutOfBounds);
    walk = validateExtendedCapabilityList(extendedConfig,
                                          sizeof(extendedConfig),
                                          0x102,
                                          16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Misaligned);
    walk = validateExtendedCapabilityList(extendedConfig, 0x102, 0x100, 16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Truncated);

    writeExtendedHeader(extendedConfig, 0x100, 0x0001, 1, 0x180);
    writeExtendedHeader(extendedConfig, 0x180, 0x0015, 1, 0x100);
    walk = validateExtendedCapabilityList(extendedConfig,
                                          sizeof(extendedConfig),
                                          0x100,
                                          16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Cycle);

    writeExtendedHeader(extendedConfig, 0x100, 0x0001, 1, 0x180);
    writeExtendedHeader(extendedConfig, 0x180, 0x1234, 1, 0);
    walk = validateExtendedCapabilityList(extendedConfig,
                                          sizeof(extendedConfig),
                                          0x100,
                                          16);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::Valid);
    HG_EXPECT(context, walk.firstUnknownId == 0x1234);
    HG_EXPECT(context, walk.unknownCapabilityFound == 1);
    walk = validateExtendedCapabilityList(extendedConfig,
                                          sizeof(extendedConfig),
                                          0x100,
                                          1);
    HG_EXPECT(context, walk.status == CapabilityWalkStatus::TooManyEntries);
    HG_EXPECT(context, walk.visitedCount == 1);

    return context.finish("PciSnapshotValidationTests");
}
