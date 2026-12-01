#include "TimeSync.h"

#if CUSTOM_SENSOR_TIME_SYNC && (CUSTOM_SENSOR_TRAP || CUSTOM_SENSOR_WIND)

#if __has_include("TimeSyncNode.local.h")
#include "TimeSyncNode.local.h"
#endif
#ifndef CUSTOM_SENSOR_TIME_NODE
#error "TimeSyncNode.local.h with CUSTOM_SENSOR_TIME_NODE is missing, see CLAUDE.md"
#endif

#include "CustomSensorModule.h"
#include "RTC.h"
#include "mesh/Channels.h"
#include "mesh/mesh-pb-constants.h"
#include <string.h>

#ifdef BUILD_EPOCH
static constexpr uint32_t TIME_SYNC_BUILD_EPOCH = BUILD_EPOCH;
#else
static constexpr uint32_t TIME_SYNC_BUILD_EPOCH = 0;
#endif

TimeSync::TimeSync() : SinglePortModule("TimeSync", meshtastic_PortNum_TELEMETRY_APP) {}

bool TimeSync::wantPacket(const meshtastic_MeshPacket *p)
{
    // isBroadcast: a telemetry request directed at us would otherwise ask this module for a reply.
    return SinglePortModule::wantPacket(p) && p->from == CUSTOM_SENSOR_TIME_NODE && isBroadcast(p->to) && !p->via_mqtt &&
           channels.getByIndex(p->channel).role == meshtastic_Channel_Role_PRIMARY;
}

ProcessMessage TimeSync::handleReceived(const meshtastic_MeshPacket &mp)
{
    meshtastic_Telemetry t = meshtastic_Telemetry_init_zero;
    if (!pb_decode_from_bytes(mp.decoded.payload.bytes, mp.decoded.payload.size, &meshtastic_Telemetry_msg, &t) ||
        t.which_variant != meshtastic_Telemetry_device_metrics_tag)
        return ProcessMessage::CONTINUE;

    uint32_t own = getValidTime(RTCQualityFromNet);
    uint32_t now = millis();
    timesync::Decision d =
        rules.evaluate(t.time, own, now, timesync::phoneRecent(now, lastSetFromPhoneNtpOrGps), TIME_SYNC_BUILD_EPOCH);

    bool warn = d == timesync::Decision::OUTLIER || d == timesync::Decision::OVERRIDE;
    if (warn)
        LOG_WARN("%s: timesync t=%lu own=%lu -> %s", CUSTOM_SENSOR_NAME, (unsigned long)t.time, (unsigned long)own,
                 timesync::name(d));
    else
        LOG_INFO("%s: timesync t=%lu own=%lu -> %s", CUSTOM_SENSOR_NAME, (unsigned long)t.time, (unsigned long)own,
                 timesync::name(d));

#if CUSTOM_SENSOR_TIME_SYNC >= 2
    if (timesync::adopts(d)) {
        struct timeval tv;
        tv.tv_sec = t.time;
        tv.tv_usec = 0;
        // Forced: without it a second time of the same quality (or after phone time) is refused.
        if (perhapsSetRTC(RTCQualityFromNet, &tv, true) == RTCSetResultSuccess && d == timesync::Decision::OVERRIDE)
            overridden = true;
    }
#endif
    return ProcessMessage::CONTINUE;
}

#endif
