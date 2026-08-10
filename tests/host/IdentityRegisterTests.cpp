// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/IdentityRegisters.h"
#include "tests/support/TestHarness.h"

#include <stddef.h>

using hugegpu::DeviceState;
using hugegpu::IdentityRegister;
using hugegpu::IdentityRegisterMetadata;
using hugegpu::findIdentityRegister;
using hugegpu::identityRegisterMetadata;

int main()
{
    hugegpu::test::TestContext context;
    size_t count = 0;
    const IdentityRegisterMetadata *metadata = identityRegisterMetadata(&count);

    HG_EXPECT(context, metadata != nullptr);
    HG_EXPECT(context, count == 2);
    HG_EXPECT(context, metadata[0].reg == IdentityRegister::Boot0);
    HG_EXPECT(context, metadata[0].offsetBytes == 0);
    HG_EXPECT(context, metadata[0].widthBytes == 4);
    HG_EXPECT(context, metadata[0].minimumState == DeviceState::Bar0Mapped);
    HG_EXPECT(context, metadata[0].repeatedReadRequired == 1);
    HG_EXPECT(context, metadata[0].name[0] == 'B');
    HG_EXPECT(context, metadata[0].sourceReference[0] == 'n');
    HG_EXPECT(context, metadata[1].reg == IdentityRegister::Boot1);
    HG_EXPECT(context, metadata[1].offsetBytes == 4);
    HG_EXPECT(context, metadata[1].widthBytes == 4);
    HG_EXPECT(context, metadata[1].repeatedReadRequired == 1);

    HG_EXPECT(context,
              findIdentityRegister(0, 4, DeviceState::Bar0Mapped) == &metadata[0]);
    HG_EXPECT(context, findIdentityRegister(4, 4, DeviceState::IdentityKnown) == nullptr);
    HG_EXPECT(context, findIdentityRegister(4, 4, DeviceState::DiagnosticReady) == nullptr);
    HG_EXPECT(context, findIdentityRegister(4, 4, DeviceState::Registered) == nullptr);
    HG_EXPECT(context, findIdentityRegister(0, 4, DeviceState::MemorySpaceEnabled) == nullptr);
    HG_EXPECT(context, findIdentityRegister(0, 8, DeviceState::Bar0Mapped) == nullptr);
    HG_EXPECT(context, findIdentityRegister(2, 4, DeviceState::Bar0Mapped) == nullptr);
    HG_EXPECT(context, findIdentityRegister(8, 4, DeviceState::Bar0Mapped) == nullptr);
    HG_EXPECT(context, findIdentityRegister(0, 4, DeviceState::Stopping) == nullptr);

    HG_EXPECT(context, identityRegisterMetadata(nullptr) == metadata);
    HG_EXPECT(context, hugegpu::kIdentityReadSampleCount == 3);

    return context.finish("IdentityRegisterTests");
}
