// SPDX-License-Identifier: GPL-2.0-only
// Host mock test for the real kext/platform/PciDevice.cpp wrapper against the
// mock-only IOKit shim.

#include "kext/platform/PciDevice.h"
#include "tests/mock/ShimFakes.h"
#include "tests/support/TestHarness.h"

#include <IOKit/IOService.h>

using hugegpu::PciDevice;
using hugegpu::test::FakeIOPCIDevice;

int main()
{
    hugegpu::test::TestContext context;

    IOService owner;
    FakeIOPCIDevice provider;
    provider.commandValue = 0x0006;

    PciDevice pci(&provider);
    HG_EXPECT(context, pci.readCommand() == 0xffff);
    HG_EXPECT(context, !pci.open(nullptr));
    HG_EXPECT(context, provider.openCount == 0);
    HG_EXPECT(context, pci.readCommand() == 0xffff);

    HG_EXPECT(context, pci.open(&owner));
    HG_EXPECT(context, provider.openCount == 1);
    HG_EXPECT(context, pci.readCommand() == 0x0006);

    HG_EXPECT(context, !pci.open(&owner));
    HG_EXPECT(context, provider.openCount == 1);

    pci.close(&owner);
    HG_EXPECT(context, provider.closeCount == 1);
    HG_EXPECT(context, pci.readCommand() == 0xffff);

    pci.close(&owner);
    HG_EXPECT(context, provider.closeCount == 1);

    PciDevice nullProviderPci(nullptr);
    HG_EXPECT(context, nullProviderPci.readCommand() == 0xffff);
    HG_EXPECT(context, !nullProviderPci.open(&owner));
    nullProviderPci.close(&owner);

    FakeIOPCIDevice reboundProvider;
    reboundProvider.commandValue = 0x0002;
    PciDevice rebound(nullptr);
    rebound.setProvider(&reboundProvider);
    HG_EXPECT(context, rebound.open(&owner));
    HG_EXPECT(context, rebound.readCommand() == 0x0002);
    rebound.close(&owner);

    return context.finish("PciDeviceTests");
}
