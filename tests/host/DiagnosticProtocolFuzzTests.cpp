// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticProtocol.h"
#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

using hugegpu::DiagnosticProtocol;
using hugegpu::DiagnosticSnapshotInput;
using hugegpu::DiagnosticSnapshotStore;
using hugegpu::DiagnosticSnapshotStoreStatus;
using hugegpu::DeviceState;
using hugegpu::DiagnosticEventState;
using hugegpu::EventId;
using hugegpu::PciCommandSequence;
using hugegpu::buildDiagnosticSnapshot;

namespace {

constexpr uint32_t kSeed = 0x5eedcafeU;
constexpr uint32_t kIterations = 20000U;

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

    DiagnosticEventState events;
    events.recordTransition(EventId::StartEntered, DeviceState::Constructed);
    events.recordError(EventId::ProviderOpenFailed, DeviceState::ProviderValidated);

    const DiagnosticSnapshotInput input = {
        kHugeGpuDiagnosticModeLifecycleOnly,
        DeviceState::DiagnosticReady,
        events.snapshot(),
        PciCommandSequence{},
        HugeGpuDeviceIdentity{},
        0,
        UINT64_C(0xabc),
    };
    HugeGpuDiagnosticSnapshot snapshot = {};
    buildDiagnosticSnapshot(input, &snapshot);

    DiagnosticSnapshotStore store;
    store.publish(snapshot);
    const DiagnosticProtocol protocol(store, UINT64_C(0xabc));

    uint8_t requestBuffer[64] = {};
    uint8_t responseBuffer[256] = {};
    uint32_t random = kSeed;

    for (uint32_t iteration = 0; iteration < kIterations; iteration++) {
        const size_t requestSize = nextRandom(random) % 32U;
        for (size_t index = 0; index < requestSize; index++) {
            requestBuffer[index] = static_cast<uint8_t>(nextRandom(random));
        }

        const size_t responseCapacity = nextRandom(random) % 64U;
        memset(responseBuffer, 0xcc, sizeof(responseBuffer));
        const HugeGpuProtocolStatus status = protocol.dispatch(
            requestBuffer, requestSize, responseBuffer, responseCapacity);

        const HugeGpuProtocolStatus kValidStatuses[] = {
            kHugeGpuProtocolStatusSuccess,
            kHugeGpuProtocolStatusNullInput,
            kHugeGpuProtocolStatusTruncatedRequest,
            kHugeGpuProtocolStatusUnsupportedVersion,
            kHugeGpuProtocolStatusSizeMismatch,
            kHugeGpuProtocolStatusReservedNotZero,
            kHugeGpuProtocolStatusInvalidSelector,
            kHugeGpuProtocolStatusInsufficientResponse,
        };
        bool statusKnown = false;
        for (uint32_t valid : kValidStatuses) {
            if (status == valid) {
                statusKnown = true;
                break;
            }
        }
        HG_EXPECT(context, statusKnown);

        if (responseCapacity >= 16U && status != kHugeGpuProtocolStatusNullInput) {
            HugeGpuDiagnosticResponseHeader header = {};
            memcpy(&header, responseBuffer, sizeof(header));
            HG_EXPECT(context, header.header.size == 16U);
            HG_EXPECT(context, header.header.version == HUGEGPU_DIAGNOSTIC_ABI_VERSION);
            HG_EXPECT(context, header.header.reserved0 == 0);
            HG_EXPECT(context, header.status == status);
            HG_EXPECT(context, header.reserved0 == 0);
        }
        HG_EXPECT(context, store.online());
        HG_EXPECT(context, store.published());
    }

    return context.finish("DiagnosticProtocolFuzzTests");
}
