// SPDX-License-Identifier: GPL-2.0-only
// Mock-only shim implementations for the static IOKit factories consulted by
// the Kext sources. Compiled ONLY by the host mock build target
// (hugegpu_kext_shimmed). See kext/shim/IOKit/IOTypes.h for the scope and
// verification caveat.

#include "kext/shim/IOKit/IOCommandGate.h"
#include "kext/shim/IOKit/IOWorkLoop.h"
#include "kext/shim/IOKit/ShimFactories.h"

namespace hugegpu {
namespace shim {
namespace {

WorkLoopFactory gWorkLoopFactory = nullptr;
CommandGateFactory gCommandGateFactory = nullptr;

} // namespace

void setWorkLoopFactory(WorkLoopFactory factory)
{
    gWorkLoopFactory = factory;
}

void setCommandGateFactory(CommandGateFactory factory)
{
    gCommandGateFactory = factory;
}

} // namespace shim
} // namespace hugegpu

IOWorkLoop *IOWorkLoop::workLoop()
{
    if (hugegpu::shim::gWorkLoopFactory) {
        return hugegpu::shim::gWorkLoopFactory();
    }
    return new IOWorkLoop();
}

IOCommandGate *IOCommandGate::commandGate(IOService *owner)
{
    if (hugegpu::shim::gCommandGateFactory) {
        return hugegpu::shim::gCommandGateFactory(owner);
    }
    return new IOCommandGate();
}
