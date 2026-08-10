// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICEVENTSTATE_H
#define HUGEGPU_KEXT_DIAGNOSTICS_DIAGNOSTICEVENTSTATE_H

#include "kext/device/DeviceState.h"
#include "kext/diagnostics/EventIds.h"

#include <stdint.h>

namespace hugegpu {

constexpr uint32_t saturatingIncrement(uint32_t value)
{
    return value == UINT32_MAX ? UINT32_MAX : value + 1U;
}

struct DiagnosticEventSnapshot {
    uint32_t firstErrorEventId;
    uint32_t lastEventId;
    uint32_t suppressedErrorCount;
    uint32_t firstErrorDeviceState;
};

class DiagnosticEventState {
public:
    bool recordTransition(EventId eventId, DeviceState state);
    bool recordError(EventId eventId, DeviceState state);

    DiagnosticEventSnapshot snapshot() const
    {
        return {
            static_cast<uint32_t>(firstErrorEventId_),
            static_cast<uint32_t>(lastEventId_),
            suppressedErrorCount_,
            firstErrorDeviceState_,
        };
    }

private:
    EventId firstErrorEventId_ = static_cast<EventId>(0);
    EventId lastEventId_ = static_cast<EventId>(0);
    EventId lastErrorEventId_ = static_cast<EventId>(0);
    uint32_t suppressedErrorCount_ = 0;
    uint32_t firstErrorDeviceState_ = 0;
};

} // namespace hugegpu

#endif
