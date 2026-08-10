// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_SHIM_IOKIT_SHIMFACTORIES_H
#define HUGEGPU_SHIM_IOKIT_SHIMFACTORIES_H

// Mock-only factory hooks consulted by the shim static factories
// (IOWorkLoop::workLoop and IOCommandGate::commandGate). Host mock tests use
// these hooks to inject work-loop and command-gate creation failures without
// changing production code. The default factories allocate one heap object per
// call.
//
// The hooks are global mutable state within the mock build only; they must be
// reset (assigned nullptr / empty) after each injected test.

#include <functional>

class IOWorkLoop;
class IOCommandGate;
class IOService;

namespace hugegpu {
namespace shim {

using WorkLoopFactory = std::function<IOWorkLoop *()>;
using CommandGateFactory = std::function<IOCommandGate *(IOService *owner)>;

void setWorkLoopFactory(WorkLoopFactory factory);
void setCommandGateFactory(CommandGateFactory factory);

} // namespace shim
} // namespace hugegpu

#endif
