// SPDX-License-Identifier: GPL-2.0-only
// Host mock test for the real kext/platform/MmioRegion.cpp read-guard logic
// against the mock-only IOKit shim. Covers bounds, alignment, allowlist, state
// gating, and map lifetime.

#include "kext/device/DeviceState.h"
#include "kext/platform/MmioRegion.h"
#include "tests/support/TestHarness.h"

#include <IOKit/IOMemoryDescriptor.h>
#include <IOKit/IOTypes.h>

#include <stdint.h>

using hugegpu::DeviceState;
using hugegpu::MmioReadStatus;
using hugegpu::MmioRegion;

namespace {

class FakeIOMemoryMap final : public IOMemoryMap {
public:
    explicit FakeIOMemoryMap(void *data)
        : data_(data)
    {
    }

    IOVirtualAddress getVirtualAddress() const override
    {
        return reinterpret_cast<IOVirtualAddress>(data_);
    }

private:
    void *data_;
};

class CountingIOMemoryMap final : public IOMemoryMap {
public:
    unsigned int releaseCount = 0;

    void release() override
    {
        releaseCount++;
    }
};

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    alignas(8) uint8_t buffer[16] = {};
    buffer[0] = 0x44;
    buffer[1] = 0x43;
    buffer[2] = 0x42;
    buffer[3] = 0x41;
    buffer[4] = 0x01;
    buffer[5] = 0x02;
    buffer[6] = 0x03;
    buffer[7] = 0x04;

    FakeIOMemoryMap map(buffer);
    MmioRegion region(&map, sizeof(buffer));
    uint32_t value = 0;

    HG_EXPECT(context,
              region.read32(0, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::Success);
    HG_EXPECT(context, value == UINT32_C(0x41424344));
    HG_EXPECT(context,
              region.read32(4, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::Success);
    HG_EXPECT(context, value == UINT32_C(0x04030201));

    HG_EXPECT(context,
              region.read32(1, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::Misaligned);
    HG_EXPECT(context,
              region.read32(0, DeviceState::Bar0Mapped, nullptr) ==
                  MmioReadStatus::NotMapped);
    HG_EXPECT(context,
              region.read32(sizeof(buffer), DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::OutOfBounds);
    HG_EXPECT(context,
              region.read32(0x4000, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::OutOfBounds);
    HG_EXPECT(context,
              region.read32(0xfffffffffffffffcULL, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::OutOfBounds);
    HG_EXPECT(context,
              region.read32(8, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::NotAllowlisted);
    HG_EXPECT(context,
              region.read32(0, DeviceState::WorkLoopReady, &value) ==
                  MmioReadStatus::NotAllowlisted);

    MmioRegion nullMapRegion(nullptr, 16);
    HG_EXPECT(context,
              nullMapRegion.read32(0, DeviceState::Bar0Mapped, &value) ==
                  MmioReadStatus::NotMapped);

    CountingIOMemoryMap countingMap;
    {
        MmioRegion counted(&countingMap, 16);
        HG_EXPECT(context, countingMap.releaseCount == 0);
    }
    HG_EXPECT(context, countingMap.releaseCount == 1);

    return context.finish("MmioRegionTests");
}
