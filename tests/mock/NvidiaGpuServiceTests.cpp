// SPDX-License-Identifier: GPL-2.0-only
// Host mock test for the real NvidiaGpuService + KextStartupPlatform + shim.
// It drives the actual Kext lifecycle classes through the mock-only IOKit
// shim, exercising the LifecycleOnly startup path, failure injection at every
// acquisition point, unified shutdown, and the snapshot publication path.

#include "kext/NvidiaGpuService.h"
#include "kext/device/DeviceState.h"
#include "kext/diagnostics/EventIds.h"
#include "kext/platform/KextStartupPlatform.h"
#include "shared/abi/DiagnosticAbi.h"
#include "tests/mock/ShimFakes.h"
#include "tests/support/TestHarness.h"

#include <IOKit/ShimFactories.h>

using hugegpu::DeviceState;
using hugegpu::EventId;
using hugegpu::test::FakeIOCommandGate;
using hugegpu::test::FakeIOPCIDevice;
using hugegpu::test::FakeIOService;
using hugegpu::test::FakeIOWorkLoop;

namespace {

using NvidiaGpuService = ::NvidiaGpuService;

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

void restoreShimFactories()
{
    hugegpu::shim::setWorkLoopFactory(nullptr);
    hugegpu::shim::setCommandGateFactory(nullptr);
}

void testStartStopSuccess(hugegpu::test::TestContext &context)
{
    FakeIOPCIDevice provider;
    ServiceHandle service;

    HG_EXPECT(context, service->start(&provider));
    HG_EXPECT(context, service->deviceState() == DeviceState::Registered);
    HG_EXPECT(context, !service->shutdownComplete());
    HG_EXPECT(context, provider.openCount == 1);
    HG_EXPECT(context, service->snapshotPublished());

    const auto &store = service->diagnosticSnapshotStore();
    HG_EXPECT(context, store.published());
    HG_EXPECT(context, store.online());
    HugeGpuDiagnosticSnapshot snapshot = {};
    HG_EXPECT(context,
              store.query(&snapshot) ==
                  hugegpu::DiagnosticSnapshotStoreStatus::Success);
    HG_EXPECT(context, snapshot.mode == kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context,
              snapshot.deviceState ==
                  static_cast<uint32_t>(DeviceState::DiagnosticReady));
    HG_EXPECT(context, snapshot.driverBuildId == hugegpu::kKextDriverBuildId);
    HG_EXPECT(context, snapshot.firstEventId == 0);
    HG_EXPECT(context,
              snapshot.lastEventId == static_cast<uint32_t>(EventId::WorkLoopReady));
    HG_EXPECT(context, snapshot.commandAtOpen == 0);
    HG_EXPECT(context, snapshot.commandAfterBusMasterDisable == 0);
    HG_EXPECT(context, snapshot.commandAfterMemoryEnable == 0);
    HG_EXPECT(context, snapshot.bar0LengthBytes == 0);

    service->stop(&provider);
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, service->shutdownComplete());
    HG_EXPECT(context, provider.closeCount == 1);
    HG_EXPECT(context, !store.published());
    HG_EXPECT(context, !store.online());
    HG_EXPECT(context, !service->snapshotPublished());
}

void testInvalidProvider(hugegpu::test::TestContext &context)
{
    FakeIOService nonPciProvider;
    ServiceHandle service;
    HG_EXPECT(context, !service->start(&nonPciProvider));
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, service->shutdownComplete());

    ServiceHandle nullProviderService;
    HG_EXPECT(context, !nullProviderService->start(nullptr));
}

void testOpenFailure(hugegpu::test::TestContext &context)
{
    FakeIOPCIDevice provider;
    provider.openSucceeds = false;
    ServiceHandle service;

    HG_EXPECT(context, !service->start(&provider));
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, provider.openCount == 1);
    HG_EXPECT(context, provider.closeCount == 0);
}

void testWorkLoopCreationFailure(hugegpu::test::TestContext &context)
{
    hugegpu::shim::setWorkLoopFactory(
        []() -> IOWorkLoop * { return nullptr; });

    FakeIOPCIDevice provider;
    ServiceHandle service;
    HG_EXPECT(context, !service->start(&provider));
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, provider.openCount == 1);
    HG_EXPECT(context, provider.closeCount == 1);

    restoreShimFactories();
}

void testCommandGateCreationFailure(hugegpu::test::TestContext &context)
{
    FakeIOWorkLoop fakeWorkLoop;
    hugegpu::shim::setWorkLoopFactory(
        [&fakeWorkLoop]() -> IOWorkLoop * { return &fakeWorkLoop; });
    hugegpu::shim::setCommandGateFactory(
        [](IOService *) -> IOCommandGate * { return nullptr; });

    FakeIOPCIDevice provider;
    ServiceHandle service;
    HG_EXPECT(context, !service->start(&provider));
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, fakeWorkLoop.addCount == 0);
    HG_EXPECT(context, fakeWorkLoop.releaseCount == 1);
    HG_EXPECT(context, provider.closeCount == 1);

    restoreShimFactories();
}

void testCommandGateAttachFailure(hugegpu::test::TestContext &context)
{
    FakeIOWorkLoop fakeWorkLoop;
    fakeWorkLoop.addResult = -1;
    FakeIOCommandGate fakeGate;
    hugegpu::shim::setWorkLoopFactory(
        [&fakeWorkLoop]() -> IOWorkLoop * { return &fakeWorkLoop; });
    hugegpu::shim::setCommandGateFactory(
        [&fakeGate](IOService *) -> IOCommandGate * { return &fakeGate; });

    FakeIOPCIDevice provider;
    ServiceHandle service;
    HG_EXPECT(context, !service->start(&provider));
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, fakeWorkLoop.addCount == 1);
    HG_EXPECT(context, fakeWorkLoop.removeCount == 0);
    HG_EXPECT(context, fakeGate.releaseCount == 1);
    HG_EXPECT(context, fakeWorkLoop.releaseCount == 1);
    HG_EXPECT(context, provider.closeCount == 1);

    restoreShimFactories();
}

void testRepeatedShutdownIdempotent(hugegpu::test::TestContext &context)
{
    FakeIOWorkLoop fakeWorkLoop;
    FakeIOCommandGate fakeGate;
    hugegpu::shim::setWorkLoopFactory(
        [&fakeWorkLoop]() -> IOWorkLoop * { return &fakeWorkLoop; });
    hugegpu::shim::setCommandGateFactory(
        [&fakeGate](IOService *) -> IOCommandGate * { return &fakeGate; });

    FakeIOPCIDevice provider;
    ServiceHandle service;
    HG_EXPECT(context, service->start(&provider));
    HG_EXPECT(context, fakeWorkLoop.addCount == 1);

    service->stop(&provider);
    HG_EXPECT(context, service->shutdownComplete());
    HG_EXPECT(context, service->deviceState() == DeviceState::Stopped);
    HG_EXPECT(context, fakeWorkLoop.removeCount == 1);
    HG_EXPECT(context, fakeGate.releaseCount == 1);
    HG_EXPECT(context, fakeWorkLoop.releaseCount == 1);
    HG_EXPECT(context, provider.closeCount == 1);

    const unsigned int closeAfterStop = provider.closeCount;
    const unsigned int gateReleaseAfterStop = fakeGate.releaseCount;
    const unsigned int workLoopReleaseAfterStop = fakeWorkLoop.releaseCount;
    service->stop(&provider);
    HG_EXPECT(context, provider.closeCount == closeAfterStop);
    HG_EXPECT(context, fakeGate.releaseCount == gateReleaseAfterStop);
    HG_EXPECT(context, fakeWorkLoop.releaseCount == workLoopReleaseAfterStop);

    restoreShimFactories();
}

void testLifecycleTerminationMethods(hugegpu::test::TestContext &context)
{
    {
        FakeIOPCIDevice provider;
        ServiceHandle service;
        HG_EXPECT(context, service->start(&provider));
        HG_EXPECT(context, service->willTerminate(&provider, 0));
        HG_EXPECT(context, service->shutdownComplete());
        HG_EXPECT(context, provider.closeCount == 1);
        service->stop(&provider);
        HG_EXPECT(context, provider.closeCount == 1);
    }

    {
        FakeIOPCIDevice provider;
        ServiceHandle service;
        HG_EXPECT(context, service->start(&provider));
        bool defer = true;
        HG_EXPECT(context, service->didTerminate(&provider, 0, &defer));
        HG_EXPECT(context, !defer);
        HG_EXPECT(context, service->shutdownComplete());
        HG_EXPECT(context, provider.closeCount == 1);
    }

    {
        FakeIOPCIDevice provider;
        ServiceHandle service;
        HG_EXPECT(context, service->start(&provider));
        service->systemWillShutdown(0);
        HG_EXPECT(context, service->shutdownComplete());
        HG_EXPECT(context, provider.closeCount == 1);
    }

    {
        FakeIOPCIDevice provider;
        ServiceHandle service;
        HG_EXPECT(context, service->start(&provider));
        service->free();
        HG_EXPECT(context, service->shutdownComplete());
        HG_EXPECT(context, provider.closeCount == 1);
    }
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    testStartStopSuccess(context);
    testInvalidProvider(context);
    testOpenFailure(context);
    testWorkLoopCreationFailure(context);
    testCommandGateCreationFailure(context);
    testCommandGateAttachFailure(context);
    testRepeatedShutdownIdempotent(context);
    testLifecycleTerminationMethods(context);

    restoreShimFactories();
    return context.finish("NvidiaGpuServiceTests");
}
