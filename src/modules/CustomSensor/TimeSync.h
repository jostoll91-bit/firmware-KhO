#pragma once

#include "configuration.h"

// 0 = off, 1 = only log what would be done, 2 = set the clock.
// Needs TimeSyncNode.local.h (not in git) with the trusted node number, see CLAUDE.md.
#ifndef CUSTOM_SENSOR_TIME_SYNC
#define CUSTOM_SENSOR_TIME_SYNC 0
#endif

#if CUSTOM_SENSOR_TIME_SYNC && (CUSTOM_SENSOR_TRAP || CUSTOM_SENSOR_WIND)

#include "SinglePortModule.h"
#include "TimeSyncRules.h"

/**
 * Takes the time from the device telemetry of one trusted node.
 *
 * Only listens: never replies and never stops a packet, so the normal telemetry module is not
 * affected. Not a ProtobufModule, because that stops packets it cannot decode.
 */
class TimeSync : public SinglePortModule
{
  public:
    TimeSync();

    /// True exactly once after the clock was set by a large correction (Decision::OVERRIDE).
    bool takeOverride()
    {
        bool o = overridden;
        overridden = false;
        return o;
    }

  protected:
    bool wantPacket(const meshtastic_MeshPacket *p) override;
    ProcessMessage handleReceived(const meshtastic_MeshPacket &mp) override;

  private:
    timesync::Rules rules;
    bool overridden = false;
};

#endif
