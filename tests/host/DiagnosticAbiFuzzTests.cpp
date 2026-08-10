// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticAbiValidation.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace {

constexpr uint32_t kSeed = 0xa61b1f02U;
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
    uint8_t storage[129] = {};
    uint32_t random = kSeed;

    for (uint32_t iteration = 0; iteration < kIterations; iteration++) {
        for (size_t index = 0; index < sizeof(storage); index++) {
            storage[index] = static_cast<uint8_t>(nextRandom(random));
        }

        const size_t inputSize = nextRandom(random) % 129U;
        const size_t alignmentOffset = nextRandom(random) & 1U;
        uint32_t expectedSize = nextRandom(random);
        const void *input = (nextRandom(random) & 0x1fU) == 0
                                ? nullptr
                                : &storage[alignmentOffset];
        size_t validatedSize = inputSize;
        if ((iteration % 100U) == 0) {
            const HugeGpuDiagnosticHeader valid = {
                sizeof(HugeGpuDiagnosticHeader),
                HUGEGPU_DIAGNOSTIC_ABI_VERSION,
                0,
            };
            memcpy(&storage[alignmentOffset], &valid, sizeof(valid));
            expectedSize = sizeof(valid);
            validatedSize = sizeof(valid);
            input = &storage[alignmentOffset];
        }
        const hugegpu::DiagnosticAbiValidation status =
            hugegpu::validateDiagnosticHeader(input, validatedSize, expectedSize);

        if (status == hugegpu::DiagnosticAbiValidation::Valid) {
            HugeGpuDiagnosticHeader header = {};
            memcpy(&header, input, sizeof(header));
            HG_EXPECT(context, validatedSize == expectedSize);
            HG_EXPECT(context, header.size == expectedSize);
            HG_EXPECT(context, header.version == HUGEGPU_DIAGNOSTIC_ABI_VERSION);
            HG_EXPECT(context, header.reserved0 == 0);
        }
        if ((iteration % 100U) == 0) {
            HG_EXPECT(context, status == hugegpu::DiagnosticAbiValidation::Valid);
        }
    }

    return context.finish("DiagnosticAbiFuzzTests");
}
