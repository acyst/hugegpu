// SPDX-License-Identifier: GPL-2.0-only
#include "kext/platform/KextStartupPlatform.h"

#include "kext/NvidiaGpuService.h"
#include "kext/device/SupportedDevices.h"

#include <IOKit/IOCommandGate.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/pci/IOPCIDevice.h>

#include <stdint.h>

namespace hugegpu {
namespace {

constexpr uint16_t kNvidiaVendorId = 0x10de;

// Fail-closed for PCI command mutation and BAR0/identity operations until the
// KDK command/status and mapping paths are audited
// (docs/01-kext-skeleton-and-startup.md section 26.3, docs/05 section 9).
bool kdkOperationUnavailable()
{
    return false;
}

} // namespace

bool KextStartupPlatform::startSuperclass()
{
    return service_->startSuperclass();
}

bool KextStartupPlatform::validateProvider()
{
    pciDevice_ = OSDynamicCast(IOPCIDevice, provider_);
    if (pciDevice_ == nullptr) {
        return false;
    }
    pci_.setProvider(pciDevice_);
    return pciDevice_->configRead16(kIOPCIConfigVendorID) == kNvidiaVendorId;
}

bool KextStartupPlatform::openProvider()
{
    return pci_.open(service_);
}

bool KextStartupPlatform::createWorkLoop()
{
    workLoop_ = IOWorkLoop::workLoop();
    return workLoop_ != nullptr;
}

bool KextStartupPlatform::attachCommandGate()
{
    commandGate_ = IOCommandGate::commandGate(service_);
    if (commandGate_ == nullptr) {
        return false;
    }
    if (workLoop_ == nullptr ||
        workLoop_->addEventSource(commandGate_) != kIOReturnSuccess) {
        commandGate_->release();
        commandGate_ = nullptr;
        return false;
    }
    commandGateAttached_ = true;
    return true;
}

bool KextStartupPlatform::disableBusMaster()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::capturePciSnapshot()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::enableMemorySpace(bool *changed)
{
    if (changed != nullptr) {
        *changed = false;
    }
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::mapBar0()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::readIdentity()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::publishDiagnosticSnapshot(
    StartupMode mode,
    DeviceState snapshotState,
    const DiagnosticEventSnapshot &events)
{
    DiagnosticSnapshotInput input = {};
    input.mode = static_cast<uint32_t>(mode);
    input.deviceState = snapshotState;
    input.events = events;
    input.driverBuildId = kKextDriverBuildId;

    HugeGpuDiagnosticSnapshot snapshot = {};
    if (buildDiagnosticSnapshot(input, &snapshot) !=
        DiagnosticAbiValidation::Valid) {
        return false;
    }
    return snapshotStore_.publish(snapshot) ==
           DiagnosticSnapshotStoreStatus::Success;
}

bool KextStartupPlatform::registerService()
{
    service_->registerService();
    return true;
}

bool KextStartupPlatform::withdrawService()
{
    snapshotStore_.withdraw();
    return true;
}

bool KextStartupPlatform::releaseDiagnosticSnapshot()
{
    snapshotStore_.release();
    return true;
}

bool KextStartupPlatform::unmapBar0()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::restoreMemorySpacePolicy()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::verifyBusMasterDisabled()
{
    return kdkOperationUnavailable();
}

bool KextStartupPlatform::removeCommandGate()
{
    if (commandGateAttached_ && workLoop_ != nullptr &&
        commandGate_ != nullptr) {
        workLoop_->removeEventSource(commandGate_);
        commandGateAttached_ = false;
    }
    if (commandGate_ != nullptr) {
        commandGate_->release();
        commandGate_ = nullptr;
    }
    return true;
}

bool KextStartupPlatform::releaseWorkLoop()
{
    if (workLoop_ != nullptr) {
        workLoop_->release();
        workLoop_ = nullptr;
    }
    return true;
}

bool KextStartupPlatform::closeProvider()
{
    pci_.close(service_);
    pciDevice_ = nullptr;
    return true;
}

bool KextStartupPlatform::stopSuperclass()
{
    return service_->stopSuperclass();
}

} // namespace hugegpu
