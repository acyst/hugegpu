// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DIAGNOSTICS_EVENTIDS_H
#define HUGEGPU_KEXT_DIAGNOSTICS_EVENTIDS_H

#include <stdint.h>

namespace hugegpu {

enum class EventId : uint32_t {
    StartEntered = 0x0100,
    StartCompleted = 0x0101,
    ServiceRegistered = 0x0102,
    WorkLoopReady = 0x0103,
    SuperStartFailed = 0x0104,
    WorkLoopCreationFailed = 0x0105,
    CommandGateCreationFailed = 0x0106,
    ServiceRegistrationFailed = 0x0107,
    ProviderValidationFailed = 0x0200,
    ProviderOpenFailed = 0x0201,
    ProviderOpened = 0x0202,
    BusMasterObservedEnabled = 0x0300,
    BusMasterDisableVerified = 0x0301,
    BusMasterDisableFailed = 0x0302,
    PciSnapshotCompleted = 0x0303,
    PciSnapshotRejected = 0x0304,
    MemorySpaceEnableVerified = 0x0305,
    MemorySpaceEnableFailed = 0x0306,
    Bar0MapCompleted = 0x0400,
    Bar0MapFailed = 0x0401,
    Bar0Unmapped = 0x0402,
    IdentityReadUnstable = 0x0500,
    IdentityReadAllOnes = 0x0501,
    ChipsetUnsupported = 0x0502,
    PciBoot0Mismatch = 0x0503,
    IdentityReadCompleted = 0x0504,
    IdentityReadFailed = 0x0505,
    ShutdownEntered = 0x0600,
    ShutdownCompleted = 0x0601,
    ProviderClosed = 0x0602,
    CleanupBusMasterUnverified = 0x0603,
    CleanupFailed = 0x0604,
    InternalInvariantFailed = 0x0605,
    DiagnosticAbiRejected = 0x0700,
    DiagnosticPublishFailed = 0x0701,
};

constexpr bool isKnownEventId(EventId eventId)
{
    switch (eventId) {
    case EventId::StartEntered:
    case EventId::StartCompleted:
    case EventId::ServiceRegistered:
    case EventId::WorkLoopReady:
    case EventId::SuperStartFailed:
    case EventId::WorkLoopCreationFailed:
    case EventId::CommandGateCreationFailed:
    case EventId::ServiceRegistrationFailed:
    case EventId::ProviderValidationFailed:
    case EventId::ProviderOpenFailed:
    case EventId::ProviderOpened:
    case EventId::BusMasterObservedEnabled:
    case EventId::BusMasterDisableVerified:
    case EventId::BusMasterDisableFailed:
    case EventId::PciSnapshotCompleted:
    case EventId::PciSnapshotRejected:
    case EventId::MemorySpaceEnableVerified:
    case EventId::MemorySpaceEnableFailed:
    case EventId::Bar0MapCompleted:
    case EventId::Bar0MapFailed:
    case EventId::Bar0Unmapped:
    case EventId::IdentityReadUnstable:
    case EventId::IdentityReadAllOnes:
    case EventId::ChipsetUnsupported:
    case EventId::PciBoot0Mismatch:
    case EventId::IdentityReadCompleted:
    case EventId::IdentityReadFailed:
    case EventId::ShutdownEntered:
    case EventId::ShutdownCompleted:
    case EventId::ProviderClosed:
    case EventId::CleanupBusMasterUnverified:
    case EventId::CleanupFailed:
    case EventId::InternalInvariantFailed:
    case EventId::DiagnosticAbiRejected:
    case EventId::DiagnosticPublishFailed:
        return true;
    }
    return false;
}

constexpr bool isErrorEventId(EventId eventId)
{
    switch (eventId) {
    case EventId::ProviderValidationFailed:
    case EventId::ProviderOpenFailed:
    case EventId::SuperStartFailed:
    case EventId::WorkLoopCreationFailed:
    case EventId::CommandGateCreationFailed:
    case EventId::ServiceRegistrationFailed:
    case EventId::BusMasterDisableFailed:
    case EventId::PciSnapshotRejected:
    case EventId::MemorySpaceEnableFailed:
    case EventId::Bar0MapFailed:
    case EventId::IdentityReadUnstable:
    case EventId::IdentityReadAllOnes:
    case EventId::ChipsetUnsupported:
    case EventId::PciBoot0Mismatch:
    case EventId::IdentityReadFailed:
    case EventId::CleanupBusMasterUnverified:
    case EventId::CleanupFailed:
    case EventId::InternalInvariantFailed:
    case EventId::DiagnosticAbiRejected:
    case EventId::DiagnosticPublishFailed:
        return true;
    case EventId::StartEntered:
    case EventId::StartCompleted:
    case EventId::ServiceRegistered:
    case EventId::WorkLoopReady:
    case EventId::ProviderOpened:
    case EventId::BusMasterObservedEnabled:
    case EventId::BusMasterDisableVerified:
    case EventId::PciSnapshotCompleted:
    case EventId::MemorySpaceEnableVerified:
    case EventId::Bar0MapCompleted:
    case EventId::Bar0Unmapped:
    case EventId::IdentityReadCompleted:
    case EventId::ShutdownEntered:
    case EventId::ShutdownCompleted:
    case EventId::ProviderClosed:
        return false;
    }
    return false;
}

constexpr bool isTransitionEventId(EventId eventId)
{
    return isKnownEventId(eventId) && !isErrorEventId(eventId);
}

} // namespace hugegpu

#endif
