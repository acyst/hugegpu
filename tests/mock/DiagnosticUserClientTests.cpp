// SPDX-License-Identifier: GPL-2.0-only
// Host mock test for the real DiagnosticUserClient + NvidiaGpuService
// newUserClient boundary. It drives the actual Kext classes through the
// mock-only IOKit shim, exercising the single dispatch entry point, request
// validation, snapshot/offline behavior, single-client enforcement, and
// clientClose re-entry.

#include "kext/NvidiaGpuService.h"
#include "kext/diagnostics/DiagnosticSnapshot.h"
#include "kext/diagnostics/DiagnosticUserClient.h"
#include "kext/platform/KextStartupPlatform.h"
#include "shared/abi/DiagnosticAbi.h"
#include "shared/abi/ProtocolAbi.h"
#include "tests/support/TestHarness.h"

#include <IOKit/IOUserClient.h>
#include <IOKit/IOService.h>

#include <string.h>

using hugegpu::DiagnosticSnapshotStore;
using hugegpu::DiagnosticSnapshotStoreStatus;
using DiagnosticUserClient = ::DiagnosticUserClient;

namespace {

HugeGpuDiagnosticRequest makeRequest(HugeGpuProtocolSelector selector)
{
    HugeGpuDiagnosticRequest request = {};
    request.header.size = sizeof(request);
    request.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    request.selector = selector;
    return request;
}

IOExternalMethodArguments makeArguments(const void *input,
                                        size_t inputSize,
                                        void *output,
                                        size_t outputSize)
{
    IOExternalMethodArguments arguments = {};
    arguments.version = kIOExternalMethodArgumentsCurrentVersion;
    arguments.selector = HUGEGPU_USERCLIENT_METHOD_DISPATCH;
    arguments.structureInput = input;
    arguments.structureInputSize = static_cast<uint32_t>(inputSize);
    arguments.structureOutput = output;
    arguments.structureOutputSize = static_cast<uint32_t>(outputSize);
    return arguments;
}

class ClientHandle {
public:
    ClientHandle()
        : client_(new DiagnosticUserClient)
    {
    }

    ~ClientHandle()
    {
        if (client_ != nullptr) {
            client_->release();
        }
    }

    DiagnosticUserClient *operator->() const
    {
        return client_;
    }

private:
    DiagnosticUserClient *client_;
};

class ServiceHandle {
public:
    ServiceHandle()
        : service_(static_cast<NvidiaGpuService *>(
              NvidiaGpuService::gMetaClass.alloc()))
    {
    }

    ~ServiceHandle()
    {
        if (service_ != nullptr) {
            service_->release();
        }
    }

    NvidiaGpuService *operator->() const
    {
        return service_;
    }

private:
    NvidiaGpuService *service_;
};

void testDispatchVersion(hugegpu::test::TestContext &context)
{
    DiagnosticSnapshotStore store;
    ClientHandle client;
    client->setStore(&store, hugegpu::kKextDriverBuildId);

    const HugeGpuDiagnosticRequest request = makeRequest(
        kHugeGpuProtocolSelectorVersion);
    HugeGpuProtocolVersionResponse response = {};
    IOExternalMethodArguments args = makeArguments(
        &request, sizeof(request), &response, sizeof(response));

    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &args,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              response.header.status == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              response.protocolVersion == HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION);
    HG_EXPECT(context, response.driverBuildId == hugegpu::kKextDriverBuildId);
}

void testDispatchSnapshotPublishedAndOffline(hugegpu::test::TestContext &context)
{
    DiagnosticSnapshotStore store;
    ClientHandle client;
    client->setStore(&store, hugegpu::kKextDriverBuildId);

    const HugeGpuDiagnosticRequest request = makeRequest(
        kHugeGpuProtocolSelectorSnapshot);

    // Fresh store: online but not published.
    HugeGpuProtocolSnapshotResponse notPublished = {};
    IOExternalMethodArguments notPublishedArgs = makeArguments(
        &request, sizeof(request), &notPublished, sizeof(notPublished));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &notPublishedArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              notPublished.header.status == kHugeGpuProtocolStatusNotPublished);

    HugeGpuDiagnosticSnapshot snapshot = {};
    snapshot.header.size = sizeof(snapshot);
    snapshot.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    snapshot.mode = kHugeGpuDiagnosticModeLifecycleOnly;
    snapshot.deviceState = static_cast<uint32_t>(hugegpu::DeviceState::Registered);
    snapshot.driverBuildId = hugegpu::kKextDriverBuildId;
    HG_EXPECT(context,
              store.publish(snapshot) == DiagnosticSnapshotStoreStatus::Success);

    HugeGpuProtocolSnapshotResponse response = {};
    IOExternalMethodArguments args = makeArguments(
        &request, sizeof(request), &response, sizeof(response));

    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &args,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              response.header.status == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              response.snapshot.mode == kHugeGpuDiagnosticModeLifecycleOnly);

    // Withdraw makes the store offline; release clears the snapshot.
    store.withdraw();
    HugeGpuProtocolSnapshotResponse withdrawn = {};
    IOExternalMethodArguments withdrawnArgs = makeArguments(
        &request, sizeof(request), &withdrawn, sizeof(withdrawn));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &withdrawnArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context, withdrawn.header.status == kHugeGpuProtocolStatusOffline);

    store.release();
    HugeGpuProtocolSnapshotResponse offline = {};
    IOExternalMethodArguments offlineArgs = makeArguments(
        &request, sizeof(request), &offline, sizeof(offline));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &offlineArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context, offline.header.status == kHugeGpuProtocolStatusOffline);
}

void testDispatchDriverStateAndHealth(hugegpu::test::TestContext &context)
{
    DiagnosticSnapshotStore store;
    ClientHandle client;
    client->setStore(&store, hugegpu::kKextDriverBuildId);

    HugeGpuDiagnosticSnapshot snapshot = {};
    snapshot.header.size = sizeof(snapshot);
    snapshot.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    snapshot.mode = kHugeGpuDiagnosticModeLifecycleOnly;
    snapshot.deviceState = static_cast<uint32_t>(hugegpu::DeviceState::Registered);
    HG_EXPECT(context,
              store.publish(snapshot) == DiagnosticSnapshotStoreStatus::Success);

    const HugeGpuDiagnosticRequest stateRequest = makeRequest(
        kHugeGpuProtocolSelectorDriverState);
    HugeGpuProtocolDriverStateResponse stateResponse = {};
    IOExternalMethodArguments stateArgs = makeArguments(
        &stateRequest, sizeof(stateRequest), &stateResponse, sizeof(stateResponse));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &stateArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              stateResponse.header.status == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context,
              stateResponse.deviceState ==
                  static_cast<uint32_t>(hugegpu::DeviceState::Registered));
    HG_EXPECT(context,
              stateResponse.mode == kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, stateResponse.generation == 1);

    const HugeGpuDiagnosticRequest healthRequest = makeRequest(
        kHugeGpuProtocolSelectorHealthCheck);
    HugeGpuProtocolHealthResponse healthResponse = {};
    IOExternalMethodArguments healthArgs = makeArguments(
        &healthRequest, sizeof(healthRequest), &healthResponse, sizeof(healthResponse));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &healthArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              healthResponse.header.status == kHugeGpuProtocolStatusSuccess);
}

void testDispatchRejectsMalformed(hugegpu::test::TestContext &context)
{
    DiagnosticSnapshotStore store;
    ClientHandle client;
    client->setStore(&store, hugegpu::kKextDriverBuildId);

    const HugeGpuDiagnosticRequest request = makeRequest(
        kHugeGpuProtocolSelectorVersion);

    HugeGpuProtocolVersionResponse truncatedResponse = {};
    const uint32_t truncatedSize = 4;
    IOExternalMethodArguments truncatedArgs = makeArguments(
        &request, truncatedSize, &truncatedResponse, sizeof(truncatedResponse));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &truncatedArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              truncatedResponse.header.status ==
                  kHugeGpuProtocolStatusTruncatedRequest);

    HugeGpuDiagnosticRequest badSelector = makeRequest(
        static_cast<HugeGpuProtocolSelector>(0xffU));
    HugeGpuProtocolVersionResponse selectorResponse = {};
    IOExternalMethodArguments selectorArgs = makeArguments(
        &badSelector, sizeof(badSelector), &selectorResponse, sizeof(selectorResponse));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &selectorArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              selectorResponse.header.status ==
                  kHugeGpuProtocolStatusInvalidSelector);

    HugeGpuDiagnosticRequest reservedRequest = makeRequest(
        kHugeGpuProtocolSelectorVersion);
    reservedRequest.reserved0 = 1;
    HugeGpuProtocolVersionResponse reservedResponse = {};
    IOExternalMethodArguments reservedArgs = makeArguments(
        &reservedRequest, sizeof(reservedRequest), &reservedResponse,
        sizeof(reservedResponse));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &reservedArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              reservedResponse.header.status ==
                  kHugeGpuProtocolStatusReservedNotZero);

    HugeGpuProtocolVersionResponse smallResponse = {};
    IOExternalMethodArguments smallArgs = makeArguments(
        &request, sizeof(request), &smallResponse,
        sizeof(HugeGpuDiagnosticResponseHeader));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &smallArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              smallResponse.header.status ==
                  kHugeGpuProtocolStatusInsufficientResponse);
}

void testDispatchRejectsBadArguments(hugegpu::test::TestContext &context)
{
    DiagnosticSnapshotStore store;
    ClientHandle client;
    client->setStore(&store, hugegpu::kKextDriverBuildId);

    const HugeGpuDiagnosticRequest request = makeRequest(
        kHugeGpuProtocolSelectorVersion);
    HugeGpuProtocolVersionResponse response = {};

    IOExternalMethodArguments badOuterSelectorArgs = makeArguments(
        &request, sizeof(request), &response, sizeof(response));
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH + 1,
                                     &badOuterSelectorArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnBadArgument);

    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     nullptr,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnBadArgument);

    IOExternalMethodArguments noOutputArgs = makeArguments(
        &request, sizeof(request), nullptr, 0);
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &noOutputArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnBadArgument);

    DiagnosticUserClient *unbound = new DiagnosticUserClient;
    IOExternalMethodArguments unboundArgs = makeArguments(
        &request, sizeof(request), &response, sizeof(response));
    HG_EXPECT(context,
              unbound->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                      &unboundArgs,
                                      nullptr,
                                      nullptr,
                                      nullptr) == kIOReturnBadArgument);
    unbound->release();
}

void testRepeatedQueryImmutable(hugegpu::test::TestContext &context)
{
    DiagnosticSnapshotStore store;
    ClientHandle client;
    client->setStore(&store, hugegpu::kKextDriverBuildId);

    HugeGpuDiagnosticSnapshot snapshot = {};
    snapshot.header.size = sizeof(snapshot);
    snapshot.header.version = HUGEGPU_DIAGNOSTIC_ABI_VERSION;
    snapshot.mode = kHugeGpuDiagnosticModeLifecycleOnly;
    snapshot.driverBuildId = hugegpu::kKextDriverBuildId;
    HG_EXPECT(context,
              store.publish(snapshot) == DiagnosticSnapshotStoreStatus::Success);

    const HugeGpuDiagnosticRequest request = makeRequest(
        kHugeGpuProtocolSelectorSnapshot);
    HugeGpuProtocolSnapshotResponse first = {};
    IOExternalMethodArguments firstArgs = makeArguments(
        &request, sizeof(request), &first, sizeof(first));
    HugeGpuProtocolSnapshotResponse second = {};
    IOExternalMethodArguments secondArgs = makeArguments(
        &request, sizeof(request), &second, sizeof(second));

    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &firstArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              client->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                     &secondArgs,
                                     nullptr,
                                     nullptr,
                                     nullptr) == kIOReturnSuccess);
    HG_EXPECT(context, memcmp(&first.snapshot, &second.snapshot,
                              sizeof(first.snapshot)) == 0);
}

void testServiceNewUserClientLifecycle(hugegpu::test::TestContext &context)
{
    ServiceHandle service;

    IOUserClient *handler = nullptr;
    HG_EXPECT(context,
              service->newUserClient(nullptr, nullptr, 0xffU, nullptr,
                                     &handler) == kIOReturnBadArgument);
    HG_EXPECT(context, handler == nullptr);

    HG_EXPECT(context,
              service->newUserClient(nullptr, nullptr,
                                     HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC,
                                     nullptr, nullptr) == kIOReturnBadArgument);

    IOUserClient *first = nullptr;
    HG_EXPECT(context,
              service->newUserClient(nullptr, nullptr,
                                     HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC,
                                     nullptr, &first) == kIOReturnSuccess);
    HG_EXPECT(context, first != nullptr);

    IOUserClient *second = nullptr;
    HG_EXPECT(context,
              service->newUserClient(nullptr, nullptr,
                                     HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC,
                                     nullptr, &second) ==
                  kIOReturnExclusiveAccess);
    HG_EXPECT(context, second == nullptr);

    HG_EXPECT(context, first->clientClose() == kIOReturnSuccess);
    first->release();

    IOUserClient *reopened = nullptr;
    HG_EXPECT(context,
              service->newUserClient(nullptr, nullptr,
                                     HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC,
                                     nullptr, &reopened) == kIOReturnSuccess);
    HG_EXPECT(context, reopened != nullptr);
    HG_EXPECT(context, reopened->clientClose() == kIOReturnSuccess);
    reopened->release();
}

void testServiceBoundClientDispatch(hugegpu::test::TestContext &context)
{
    ServiceHandle service;

    IOUserClient *handler = nullptr;
    HG_EXPECT(context,
              service->newUserClient(nullptr, nullptr,
                                     HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC,
                                     nullptr, &handler) == kIOReturnSuccess);

    const HugeGpuDiagnosticRequest request = makeRequest(
        kHugeGpuProtocolSelectorVersion);
    HugeGpuProtocolVersionResponse response = {};
    IOExternalMethodArguments args = makeArguments(
        &request, sizeof(request), &response, sizeof(response));
    HG_EXPECT(context,
              handler->externalMethod(HUGEGPU_USERCLIENT_METHOD_DISPATCH,
                                      &args,
                                      nullptr,
                                      nullptr,
                                      nullptr) == kIOReturnSuccess);
    HG_EXPECT(context,
              response.header.status == kHugeGpuProtocolStatusSuccess);
    HG_EXPECT(context, response.driverBuildId == hugegpu::kKextDriverBuildId);

    HG_EXPECT(context, handler->clientClose() == kIOReturnSuccess);
    handler->release();
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    testDispatchVersion(context);
    testDispatchSnapshotPublishedAndOffline(context);
    testDispatchDriverStateAndHealth(context);
    testDispatchRejectsMalformed(context);
    testDispatchRejectsBadArguments(context);
    testRepeatedQueryImmutable(context);
    testServiceNewUserClientLifecycle(context);
    testServiceBoundClientDispatch(context);

    return context.finish("DiagnosticUserClientTests");
}
