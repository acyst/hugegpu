// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/PciSnapshot.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>
#include <stdint.h>

namespace {

constexpr uint32_t kSeed = 0x4b1d5eedU;
constexpr uint32_t kIterations = 10000U;

uint32_t nextRandom(uint32_t &state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;
    uint8_t config[4096] = {};
    uint32_t random = kSeed;

    for (uint32_t iteration = 0; iteration < kIterations; iteration++) {
        for (size_t index = 0; index < sizeof(config); index++) {
            config[index] = static_cast<uint8_t>(nextRandom(random));
        }

        const size_t standardSize = nextRandom(random) % 258U;
        const uint8_t standardOffset = static_cast<uint8_t>(nextRandom(random));
        const uint16_t standardLimit = static_cast<uint16_t>(nextRandom(random) % 66U);
        const hugegpu::CapabilityWalkResult standard =
            hugegpu::validateStandardCapabilityList(config,
                                                    standardSize,
                                                    standardOffset,
                                                    standardLimit);
        HG_EXPECT(context, standard.visitedCount <= standardLimit);
        HG_EXPECT(context, standard.visitedCount <= 64U);

        const size_t extendedSize = nextRandom(random) % 4098U;
        const uint16_t extendedOffset = static_cast<uint16_t>(nextRandom(random) & 0xfffU);
        const uint16_t extendedLimit = static_cast<uint16_t>(nextRandom(random) % 1026U);
        const hugegpu::CapabilityWalkResult extended =
            hugegpu::validateExtendedCapabilityList(config,
                                                    extendedSize,
                                                    extendedOffset,
                                                    extendedLimit);
        HG_EXPECT(context, extended.visitedCount <= extendedLimit);
        HG_EXPECT(context, extended.visitedCount <= 1024U);
    }

    return context.finish("PciSnapshotFuzzTests");
}
