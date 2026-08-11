// SPDX-License-Identifier: GPL-2.0-only
// Host test for the shared bounded query loop used by the hardware tools.
// A fake DiagnosticTransport injects success and failure behavior so the
// loop logic is verified without any IOKit or hardware dependency.

#include "shared/abi/DiagnosticAbi.h"
#include "shared/abi/ProtocolAbi.h"
#include "tools/common/DiagnosticTransport.h"
#include "tools/common/ToolRun.h"
#include "tests/support/TestHarness.h"

#include <chrono>
#include <string.h>
#include <thread>

using hugegpu::tools::DiagnosticTransport;
using hugegpu::tools::ToolRunResult;
using hugegpu::tools::runBoundedQueries;

namespace {

class FakeTransport final : public DiagnosticTransport {
public:
    HugeGpuProtocolStatus versionStatus = kHugeGpuProtocolStatusSuccess;
    HugeGpuProtocolStatus snapshotStatus = kHugeGpuProtocolStatusSuccess;
    uint32_t protocolVersion = HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION;
    uint64_t driverBuildId = UINT64_C(0x4847503030313030);
    uint32_t snapshotMode = kHugeGpuDiagnosticModeLifecycleOnly;
    unsigned int versionCalls = 0;
    unsigned int snapshotCalls = 0;

    bool available() const override
    {
        return true;
    }

    HugeGpuProtocolStatus queryVersion(uint32_t *version,
                                       uint64_t *buildId) override
    {
        versionCalls++;
        if (versionStatus != kHugeGpuProtocolStatusSuccess) {
            return versionStatus;
        }
        if (version != nullptr) {
            *version = protocolVersion;
        }
        if (buildId != nullptr) {
            *buildId = driverBuildId;
        }
        return kHugeGpuProtocolStatusSuccess;
    }

    HugeGpuProtocolStatus querySnapshot(HugeGpuDiagnosticSnapshot *snapshot) override
    {
        snapshotCalls++;
        if (snapshotStatus != kHugeGpuProtocolStatusSuccess) {
            return snapshotStatus;
        }
        if (snapshot != nullptr) {
            HugeGpuDiagnosticSnapshot value = {};
            value.mode = snapshotMode;
            *snapshot = value;
        }
        return kHugeGpuProtocolStatusSuccess;
    }
};

void testSuccessLoop(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    const ToolRunResult result = runBoundedQueries(
        transport, 3, 0, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, result.succeeded);
    HG_EXPECT(context, result.failureReason == nullptr);
    HG_EXPECT(context, result.driverBuildId == transport.driverBuildId);
    HG_EXPECT(context, transport.versionCalls == 3);
    HG_EXPECT(context, transport.snapshotCalls == 3);
}

void testZeroIterationsSucceeds(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    const ToolRunResult result = runBoundedQueries(
        transport, 0, 0, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, result.succeeded);
    HG_EXPECT(context, transport.versionCalls == 0);
    HG_EXPECT(context, transport.snapshotCalls == 0);
}

void testVersionQueryFailure(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    transport.versionStatus = kHugeGpuProtocolStatusOffline;
    const ToolRunResult result = runBoundedQueries(
        transport, 2, 0, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, !result.succeeded);
    HG_EXPECT(context, result.failureReason != nullptr);
    HG_EXPECT(context, strcmp(result.failureReason, "version query failed") == 0);
    HG_EXPECT(context, transport.versionCalls == 1);
    HG_EXPECT(context, transport.snapshotCalls == 0);
}

void testProtocolVersionMismatch(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    transport.protocolVersion = HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION + 1;
    const ToolRunResult result = runBoundedQueries(
        transport, 2, 0, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, !result.succeeded);
    HG_EXPECT(context,
              strcmp(result.failureReason, "protocol version mismatch") == 0);
    HG_EXPECT(context, transport.snapshotCalls == 0);
}

void testSnapshotQueryFailure(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    transport.snapshotStatus = kHugeGpuProtocolStatusNotPublished;
    const ToolRunResult result = runBoundedQueries(
        transport, 2, 0, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, !result.succeeded);
    HG_EXPECT(context,
              strcmp(result.failureReason, "snapshot query failed") == 0);
    HG_EXPECT(context, transport.versionCalls == 1);
    HG_EXPECT(context, transport.snapshotCalls == 1);
}

void testSnapshotModeMismatch(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    transport.snapshotMode = kHugeGpuDiagnosticModePciSnapshot;
    const ToolRunResult result = runBoundedQueries(
        transport, 2, 0, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, !result.succeeded);
    HG_EXPECT(context,
              strcmp(result.failureReason, "unexpected snapshot mode") == 0);
}

void testExpectedModePciSnapshot(hugegpu::test::TestContext &context)
{
    FakeTransport transport;
    transport.snapshotMode = kHugeGpuDiagnosticModePciSnapshot;
    const ToolRunResult result = runBoundedQueries(
        transport, 2, 0, kHugeGpuDiagnosticModePciSnapshot);
    HG_EXPECT(context, result.succeeded);
}

class SlowTransport final : public DiagnosticTransport {
public:
    unsigned int snapshotCalls = 0;

    bool available() const override
    {
        return true;
    }

    HugeGpuProtocolStatus queryVersion(uint32_t *version,
                                       uint64_t *buildId) override
    {
        if (version != nullptr) {
            *version = HUGEGPU_DIAGNOSTIC_PROTOCOL_VERSION;
        }
        if (buildId != nullptr) {
            *buildId = 0;
        }
        return kHugeGpuProtocolStatusSuccess;
    }

    HugeGpuProtocolStatus querySnapshot(HugeGpuDiagnosticSnapshot *snapshot) override
    {
        snapshotCalls++;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (snapshot != nullptr) {
            HugeGpuDiagnosticSnapshot value = {};
            value.mode = kHugeGpuDiagnosticModeLifecycleOnly;
            *snapshot = value;
        }
        return kHugeGpuProtocolStatusSuccess;
    }
};

void testTimeoutBudgetTriggers(hugegpu::test::TestContext &context)
{
    SlowTransport transport;
    const ToolRunResult result = runBoundedQueries(
        transport, 1000, 1, kHugeGpuDiagnosticModeLifecycleOnly);
    HG_EXPECT(context, !result.succeeded);
    HG_EXPECT(context,
              strcmp(result.failureReason, "timeout budget exceeded") == 0);
    HG_EXPECT(context, transport.snapshotCalls == 1);
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    testSuccessLoop(context);
    testZeroIterationsSucceeds(context);
    testVersionQueryFailure(context);
    testProtocolVersionMismatch(context);
    testSnapshotQueryFailure(context);
    testSnapshotModeMismatch(context);
    testExpectedModePciSnapshot(context);
    testTimeoutBudgetTriggers(context);

    return context.finish("ToolRunTests");
}
