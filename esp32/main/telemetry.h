#ifndef HG_GATEWAY_TELEMETRY_H
#define HG_GATEWAY_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HG_FRAME_MAX_BYTES 45U
#define HG_TELEMETRY_TIMEOUT_MS 1500U

typedef struct {
    uint32_t received_ms;
    uint32_t uptime_ms;
    uint16_t sequence;
    bool present;
} HgStamp;

typedef enum {
    HG_IMU_UNKNOWN,
    HG_IMU_CALIBRATING,
    HG_IMU_READY,
    HG_IMU_UNAVAILABLE,
    HG_IMU_NEEDS_REFERENCE
} HgImuStatus;

typedef struct {
    HgStamp last_frame;
    HgStamp range;
    HgStamp imu;
    HgStamp bias;
    HgStamp touch;
    HgStamp event;
    HgStamp security;
    HgStamp card;
    uint8_t door, security_flags, authorization_seconds;
    uint8_t card_source;
    uint8_t card_result;
    uint32_t frames;
    uint32_t bad_frames;
    uint32_t missing_frames;
    uint32_t unknown_frames;
    uint8_t event_code;
    uint8_t range_status;
    uint16_t distance_mm;
    HgImuStatus imu_status;
    uint8_t imu_flags;
    uint8_t imu_calibration_percent;
    int16_t imu_raw[6];
    int32_t angles_tenths[3];
    int32_t bias_mdps[3];
    bool touch_applied;
    uint16_t touch_left;
    uint16_t touch_right;
} HgSnapshot;

typedef struct {
    HgSnapshot state;
    uint8_t buffer[HG_FRAME_MAX_BYTES];
    size_t used;
    uint32_t last_byte_ms;
} HgTelemetry;

void hg_telemetry_feed(HgTelemetry *receiver, const uint8_t *data, size_t length, uint32_t now_ms);
void hg_telemetry_snapshot(const HgTelemetry *receiver, HgSnapshot *out, uint32_t now_ms);

#endif
