// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticProtocol.h"
#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

using hugegpu::DeviceState;
using hugegpu::DiagnosticEventSnapshot;
using hugegpu::DiagnosticEventState;
using hugegpu::DiagnosticProtocol;
using hugegpu::DiagnosticSnapshotInput;
using hugegpu::DiagnosticSnapshotStore;
using hugegpu::DiagnosticSnapshotStoreStatus;
using hugegpu::EventId;
using hugegpu::PciCommandSequence;
using hugegpu::buildDiagnosticSnapshot;

namespace {

HugeGpuDiagnosticSnapshot validSnapshot(uint64_t driverBuildId)
{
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
        driverBuildId,
    };
    HugeGpuDiagnosticSnapshot snapshot = {};
    buildDiagnosticSnapshot(input, &snapshot);
    return snapshot;
}

HugeGpuDiagnosticRequest makeRequest(HugeGpuProtocolSelector selector)
{
    HugeGpuDiagnosticRequest request = {};
    request.header.size = sizeof(request);
    request.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    request.selector = selector;
    return request;
}

bool responseHeaderConsistent(const HugeGpuDiagnosticResponseHeader &header,
                              HugeGpuProtocolStatus status,
                              size_t expectedSize)
{
    return header.header.size == expectedSize &&
           header.header.version == HUGEGPU_DIAGNOSTIC_ABI_VERSION &&
           header.header.reserved0 == 0 && header.status == status &&
           header.reserved0 == 0;
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    HG_EXPECT(context, HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION == 1U);
    HG_EXPECT(context, sizeof(HugeGpuDiagnosticRequest) == 16);
    HG_EXPECT(context, sizeof(HugeGpuDiagnosticResponseHeader) == 16);
    HG_EXPECT(context, sizeof(HugeGpuProtocolVersionResponse) == 32);
    HG_EXPECT(context, sizeof(HugeGpuProtocolSnapshotResponse) == 136);
    HG_EXPECT(context, sizeof(HugeGpuProtocolDriverStateResponse) == 32);
    HG_EXPECT(context, sizeof(HugeGpuProtocolHealthResponse) == 16);

    HG_EXPECT(context, DiagnosticProtocol::isValidSelector(kHugeGpuProtocolSelectorVersion));
    HG_EXPECT(context, DiagnosticProtocol::isValidSelector(kHugeGpuProtocolSelectorSnapshot));
    HG_EXPECT(context, DiagnosticProtocol::isValidSelector(kHugeGpuProtocolSelectorDriverState));
    HG_EXPECT(context, DiagnosticProtocol::isValidSelector(kHugeGpuProtocolSelectorHealthCheck));
    HG_EXPECT(context,
              !DiagnosticProtocol::isValidSelector(kHugeGpuProtocolSelectorHealthCheck + 1U));
    HG_EXPECT(context,
              DiagnosticProtocol::responseSizeForSelector(kHugeGpuProtocolSelectorSnapshot) == 136);
    HG_EXPECT(context, DiagnosticProtocol::responseSizeForSelector(0xdeadbeefU) == 0);

    DiagnosticSnapshotStore store;
    const uint64_t buildId = UINT64_C(0x0ddba11);
    const DiagnosticProtocol protocol(store, buildId);

    HugeGpuProtocolVersionResponse versionResponse = {};
    HG_EXPECT(context,
              protocol.version(&versionResponse) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              responseHeaderConsistent(versionResponse.header,
                                       kHugeGpuProtocolStatusSuccess,
                                       sizeof(versionResponse)));
    HG_EXPECT(context, versionResponse.protocolVersion == 1U);
    HG_EXPECT(context, versionResponse.driverBuildId == buildId);
    HG_EXPECT(context,
              protocol.version(nullptr) == kHugeGpuProtocolStatusNullInput);

    HugeGpuProtocolHealthResponse healthResponse = {};
    HG_EXPECT(context,
              protocol.health(&healthResponse) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, healthResponse.header.status == kHugeGpuProtocolStatusSuccess);

    HugeGpuProtocolSnapshotResponse snapshotResponse = {};
    HG_EXPECT(context,
              protocol.snapshot(&snapshotResponse) ==
                  kHugeGpuProtocolStatusNotPublished);
    HG_EXPECT(context,
              snapshotResponse.header.status == kHugeGpuProtocolStatusNotPublished);

    HugeGpuProtocolDriverStateResponse stateResponse = {};
    HG_EXPECT(context,
              protocol.driverState(&stateResponse) ==
                  kHugeGpuProtocolStatusNotPublished);
    HG_EXPECT(context,
              stateResponse.header.status == kHugeGpuProtocolStatusNotPublished);

    const HugeGpuDiagnosticSnapshot published = validSnapshot(buildId);
    HG_EXPECT(context,
              store.publish(published) == DiagnosticSnapshotStoreStatus::Success);

    HG_EXPECT(context,
              protocol.snapshot(&snapshotResponse) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              snapshotResponse.header.status == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, memcmp(&snapshotResponse.snapshot, &published, sizeof(published)) == 0);
    const HugeGpuDiagnosticSnapshot firstQuery = snapshotResponse.snapshot;

    HG_EXPECT(context,
              protocol.driverState(&stateResponse) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, stateResponse.deviceState == published.deviceState);
    HG_EXPECT(context, stateResponse.mode == published.mode);
    HG_EXPECT(context, stateResponse.generation == 1);

    HG_EXPECT(context, protocol.snapshot(&snapshotResponse) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              memcmp(&snapshotResponse.snapshot, &firstQuery, sizeof(firstQuery)) == 0);

    const uint8_t requestBytes[16] = {};
    HG_EXPECT(context,
              protocol.snapshot(nullptr) == kHugeGpuProtocolStatusNullInput);
    HG_EXPECT(context,
              protocol.dispatch(nullptr, 0, &healthResponse, sizeof(healthResponse)) ==
                  kHugeGpuProtocolStatusNullInput);
    HG_EXPECT(context,
              protocol.dispatch(requestBytes, 8, &healthResponse, sizeof(healthResponse)) ==
                  kHugeGpuProtocolStatusTruncatedRequest);
    HG_EXPECT(context,
              healthResponse.header.status == kHugeGpuProtocolStatusTruncatedRequest);

    HugeGpuDiagnosticRequest request = makeRequest(kHugeGpuProtocolSelectorVersion);
    HugeGpuProtocolVersionResponse dispatchVersion = {};
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchVersion,
                                sizeof(dispatchVersion)) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, dispatchVersion.protocolVersion == 1U);
    HG_EXPECT(context, dispatchVersion.driverBuildId == buildId);

    request = makeRequest(kHugeGpuProtocolSelectorSnapshot);
    HugeGpuProtocolSnapshotResponse dispatchSnapshot = {};
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchSnapshot,
                                sizeof(dispatchSnapshot)) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              memcmp(&dispatchSnapshot.snapshot, &published, sizeof(published)) == 0);

    request = makeRequest(kHugeGpuProtocolSelectorDriverState);
    HugeGpuProtocolDriverStateResponse dispatchState = {};
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchState,
                                sizeof(dispatchState)) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, dispatchState.generation == 1);

    request = makeRequest(kHugeGpuProtocolSelectorHealthCheck);
    HugeGpuProtocolHealthResponse dispatchHealth = {};
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchHealth,
                                sizeof(dispatchHealth)) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, dispatchHealth.header.status == kHugeGpuProtocolStatusSuccess);

    request = makeRequest(kHugeGpuProtocolSelectorHealthCheck + 1U);
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchHealth,
                                sizeof(dispatchHealth)) ==
                  kHugeGpuProtocolStatusInvalidSelector);
    HG_EXPECT(context, dispatchHealth.header.status == kHugeGpuProtocolStatusInvalidSelector);

    request = makeRequest(kHugeGpuProtocolSelectorHealthCheck);
    request.header.version++;
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchHealth,
                                sizeof(dispatchHealth)) ==
                  kHugeGpuProtocolStatusUnsupportedVersion);

    request = makeRequest(kHugeGpuProtocolSelectorHealthCheck);
    request.header.size++;
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchHealth,
                                sizeof(dispatchHealth)) ==
                  kHugeGpuProtocolStatusSizeMismatch);

    request = makeRequest(kHugeGpuProtocolSelectorHealthCheck);
    request.header.reserved0 = 1;
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchHealth,
                                sizeof(dispatchHealth)) ==
                  kHugeGpuProtocolStatusReservedNotZero);

    request = makeRequest(kHugeGpuProtocolSelectorHealthCheck);
    request.reserved0 = 1;
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                &dispatchHealth,
                                sizeof(dispatchHealth)) ==
                  kHugeGpuProtocolStatusReservedNotZero);

    request = makeRequest(kHugeGpuProtocolSelectorSnapshot);
    uint8_t smallResponse[16] = {};
    HG_EXPECT(context,
              protocol.dispatch(&request,
                                sizeof(request),
                                smallResponse,
                                sizeof(smallResponse)) ==
                  kHugeGpuProtocolStatusInsufficientResponse);

    uint8_t unalignedRequest[sizeof(request) + 1U] = {};
    request = makeRequest(kHugeGpuProtocolSelectorVersion);
    memcpy(&unalignedRequest[1], &request, sizeof(request));
    HugeGpuProtocolVersionResponse unalignedVersion = {};
    HG_EXPECT(context,
              protocol.dispatch(&unalignedRequest[1],
                                sizeof(request),
                                &unalignedVersion,
                                sizeof(unalignedVersion)) == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, unalignedVersion.driverBuildId == buildId);

    uint8_t oversizedRequest[sizeof(request) + 16U] = {};
    memcpy(oversizedRequest, &request, sizeof(request));
    HG_EXPECT(context,
              protocol.dispatch(oversizedRequest,
                                sizeof(oversizedRequest),
                                &unalignedVersion,
                                sizeof(unalignedVersion)) ==
                  kHugeGpuProtocolStatusSizeMismatch);

    store.withdraw();
    HG_EXPECT(context,
              protocol.health(&healthResponse) == kHugeGpuProtocolStatusOffline);
    HG_EXPECT(context, healthResponse.header.status == kHugeGpuProtocolStatusOffline);
    HG_EXPECT(context,
              protocol.snapshot(&snapshotResponse) == kHugeGpuProtocolStatusOffline);
    HG_EXPECT(context,
              protocol.driverState(&stateResponse) == kHugeGpuProtocolStatusOffline);
    HG_EXPECT(context,
              protocol.version(&versionResponse) == kHugeGpuProtocolStatusSuccess);

    return context.finish("DiagnosticProtocolTests");
}
