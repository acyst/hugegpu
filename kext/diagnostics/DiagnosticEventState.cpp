// SPDX-License-Identifier: GPL-2.0-only
#include "kext/diagnostics/DiagnosticEventState.h"

#include <stdint.h>

namespace hugegpu {

bool DiagnosticEventState::recordTransition(EventId eventId, DeviceState state)
{
    if (!isTransitionEventId(eventId) ||
        !isKnownDeviceState(static_cast<uint32_t>(state))) {
        return false;
    }
    lastEventId_ = eventId;
    return true;
}

bool DiagnosticEventState::recordError(EventId eventId, DeviceState state)
{
    if (!isErrorEventId(eventId) ||
        !isKnownDeviceState(static_cast<uint32_t>(state))) {
        return false;
    }

    if (static_cast<uint32_t>(firstErrorEventId_) == 0) {
        firstErrorEventId_ = eventId;
        firstErrorDeviceState_ = static_cast<uint32_t>(state);
    } else if (eventId == lastErrorEventId_) {
        suppressedErrorCount_ = saturatingIncrement(suppressedErrorCount_);
    }

    lastErrorEventId_ = eventId;
    lastEventId_ = eventId;
    return true;
}

} // namespace hugegpu
