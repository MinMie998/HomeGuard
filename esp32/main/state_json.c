#include "state_json.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>

typedef struct {
    char *buffer;
    size_t capacity;
    size_t used;
    bool failed;
} JsonWriter;

#ifdef __GNUC__
static void json_append(JsonWriter *writer, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
#endif

static void json_append(JsonWriter *writer, const char *format, ...)
{
    if (writer->failed) {
        return;
    }
    va_list args;
    va_start(args, format);
    const size_t remaining = writer->capacity - writer->used;
    const int count = vsnprintf(writer->buffer + writer->used, remaining, format, args);
    va_end(args);
    if (count < 0 || (size_t)count >= remaining) {
        writer->failed = true;
    } else {
        writer->used += (size_t)count;
    }
}

static const char *boolean(bool value)
{
    return value ? "true" : "false";
}

static void write_range(JsonWriter *writer, const HgSnapshot *state)
{
    static const char *const names[] = {"valid", "no_echo", "out_of_range"};
    json_append(writer, ",\"range\":");
    if (!state->range.present) {
        json_append(writer, "null");
        return;
    }
    json_append(writer, "{\"status\":\"%s\",\"distanceMm\":", names[state->range_status]);
    if (state->range_status == 0) {
        json_append(writer, "%u}", (unsigned)state->distance_mm);
    } else {
        json_append(writer, "null}");
    }
}

static void write_imu(JsonWriter *writer, const HgSnapshot *state)
{
    static const char *const names[] = {"unknown", "calibrating", "ready", "unavailable", "needs_reference"};
    json_append(writer, ",\"imuStatus\":\"%s\",\"imu\":", names[state->imu_status]);
    if (!state->imu.present) {
        json_append(writer, "null");
        return;
    }
    const bool calibrated = (state->imu_flags & 1U) != 0;
    json_append(writer,
        "{\"calibrated\":%s,\"calibrationPercent\":%u,\"stationary\":%s,"
        "\"accelRaw\":[%d,%d,%d],\"gyroRaw\":[%d,%d,%d],\"anglesDeg\":",
        boolean(calibrated), (unsigned)state->imu_calibration_percent,
        calibrated ? boolean((state->imu_flags & 2U) != 0) : "null",
        state->imu_raw[0], state->imu_raw[1], state->imu_raw[2],
        state->imu_raw[3], state->imu_raw[4], state->imu_raw[5]);
    if (calibrated) {
        json_append(writer, "{\"roll\":%.1f,\"pitch\":%.1f,\"turn\":%.1f}}",
                    state->angles_tenths[0] / 10.0, state->angles_tenths[1] / 10.0,
                    state->angles_tenths[2] / 10.0);
    } else {
        json_append(writer, "null}");
    }
}

size_t hg_state_json(char *buffer, size_t capacity, const HgSnapshot *state,
                     const HgNetwork *network, uint32_t now_ms)
{
    JsonWriter writer = {.buffer = buffer, .capacity = capacity, .failed = capacity == 0};
    json_append(&writer, "{\"apiVersion\":1,\"protocolVersion\":1,"
        "\"wifi\":{\"mode\":\"%s\",\"ip\":", network->direct ? "ap" : "station");
    if (network->ip[0]) {
        json_append(&writer, "\"%s\"", network->ip);
    } else {
        json_append(&writer, "null");
    }
    json_append(&writer, ",\"rssiDbm\":");
    if (network->has_rssi) {
        json_append(&writer, "%d}", network->rssi_dbm);
    } else {
        json_append(&writer, "null}");
    }
    const HgStamp last = state->last_frame;
    json_append(&writer, ",\"connection\":{\"connected\":%s},\"lastFrame\":", boolean(last.present));
    if (last.present) {
        json_append(&writer, "{\"sequence\":%u,\"uptimeMs\":%" PRIu32 ",\"ageMs\":%" PRIu32 "}",
                    (unsigned)last.sequence, last.uptime_ms, now_ms - last.received_ms);
    } else {
        json_append(&writer, "null");
    }
    static const char *const doors[] = {"unknown", "closed", "authorized", "forced"};
    json_append(&writer, ",\"security\":");
    if (state->security.present) {
        const unsigned flags = state->security_flags;
        json_append(&writer, "{\"doorState\":\"%s\",\"nearAlarm\":%s,\"doorAlarm\":%s,"
                    "\"buzzerActive\":%s,\"needsReference\":%s,\"rfidOnline\":%s,"
                    "\"authorizationSeconds\":%u}", doors[state->door], boolean(flags & 1U),
                    boolean(flags & 2U), boolean(flags & 4U), boolean(flags & 8U),
                    boolean(flags & 16U), (unsigned)state->authorization_seconds);
    } else {
        json_append(&writer, "null");
    }
    json_append(&writer, ",\"lastCard\":");
    if (state->card.present) {
        static const char *const results[] = {"denied", "unknown", "granted", "no_reference", "not_closed", "alarm"};
        if (state->card_result >= sizeof results / sizeof results[0]) return 0;
        json_append(&writer, "{\"source\":\"%s\",\"allowed\":%s,\"result\":\"%s\",\"sequence\":%u,"
                    "\"uptimeMs\":%" PRIu32 "}", state->card_source == 1 ? "physical" : "hce",
                    boolean(state->card_result != 0), results[state->card_result], (unsigned)state->card.sequence, state->card.uptime_ms);
    } else {
        json_append(&writer, "null");
    }
    write_range(&writer, state);
    write_imu(&writer, state);
    json_append(&writer, ",\"imuBiasMdps\":");
    if (state->bias.present) {
        json_append(&writer, "[%" PRId32 ",%" PRId32 ",%" PRId32 "]",
                    state->bias_mdps[0], state->bias_mdps[1], state->bias_mdps[2]);
    } else {
        json_append(&writer, "null");
    }
    json_append(&writer, ",\"touchCalibration\":");
    if (state->touch.present) {
        json_append(&writer, "{\"applied\":%s,\"left\":%u,\"right\":%u}",
                    boolean(state->touch_applied), (unsigned)state->touch_left, (unsigned)state->touch_right);
    } else {
        json_append(&writer, "null");
    }
    json_append(&writer, ",\"lastEvent\":");
    if (state->event.present) {
        json_append(&writer, "{\"code\":%u,\"sequence\":%u,\"uptimeMs\":%" PRIu32 "}",
                    (unsigned)state->event_code, (unsigned)state->event.sequence, state->event.uptime_ms);
    } else {
        json_append(&writer, "null");
    }
    json_append(&writer, ",\"diagnostics\":{\"frames\":%" PRIu32 ",\"badFrames\":%" PRIu32
        ",\"missingFrames\":%" PRIu32 ",\"unknownFrames\":%" PRIu32
        ",\"gatewayUptimeSec\":%" PRIu32 ",\"minFreeHeapBytes\":%" PRIu32 "}}",
        state->frames, state->bad_frames, state->missing_frames, state->unknown_frames,
        network->uptime_s, network->min_heap_bytes);
    return writer.failed ? 0 : writer.used;
}
