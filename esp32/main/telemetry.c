#include "telemetry.h"

#include <string.h>

enum {
    SYNC_FIRST = 0xA5,
    SYNC_SECOND = 0x5A,
    PROTOCOL_VERSION = 1,
    HEADER_BYTES = 11,
    CRC_BYTES = 2,
    MAX_PAYLOAD = HG_FRAME_MAX_BYTES - HEADER_BYTES - CRC_BYTES,
    MESSAGE_EVENT = 1,
    MESSAGE_RANGE = 2,
    MESSAGE_IMU = 3,
    MESSAGE_BIAS = 4,
    MESSAGE_TOUCH = 5,
    MESSAGE_SECURITY = 6,
    MESSAGE_CARD = 7
};

static uint16_t read_u16(const uint8_t *data)
{
    return (uint16_t)(data[0] | (uint16_t)data[1] << 8);
}

static uint32_t read_u32(const uint8_t *data)
{
    return read_u16(data) | (uint32_t)read_u16(data + 2) << 16;
}

static int16_t read_i16(const uint8_t *data)
{
    const uint16_t raw = read_u16(data);
    return raw <= INT16_MAX ? (int16_t)raw : (int16_t)((int32_t)raw - 65536);
}

static int32_t read_i32(const uint8_t *data)
{
    const uint32_t raw = read_u32(data);
    return raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
}

static uint16_t crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = UINT16_MAX;
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)(data[i] << 8);
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000U) ? 0x1021U : 0U));
        }
    }
    return crc;
}

static bool fresh(HgStamp stamp, uint32_t now_ms)
{
    return stamp.present && now_ms - stamp.received_ms < HG_TELEMETRY_TIMEOUT_MS;
}

static void clear_readings(HgSnapshot *state)
{
    state->range.present = false;
    state->imu.present = false;
    state->bias.present = false;
    state->touch.present = false;
    state->security.present = false;
    state->card.present = false;
    state->imu_status = HG_IMU_UNKNOWN;
}

static void apply_event(HgSnapshot *state, HgStamp stamp, uint8_t code)
{
    state->event = stamp;
    state->event_code = code;
    switch (code) {
    case 7: /* IMU 找到或重新归零。 */
    case 8:
        state->imu_status = HG_IMU_CALIBRATING;
        break;
    case 9: /* IMU 掉线或通信异常。 */
    case 10:
        state->imu_status = HG_IMU_UNAVAILABLE;
        break;
    default:
        return;
    }
    state->imu.present = false;
    state->bias.present = false;
}

static bool valid_payload(uint8_t type, const uint8_t *data, size_t length)
{
    static const uint8_t sizes[] = {0, 1, 3, 26, 12, 5, 3, 2};
    if (type < MESSAGE_EVENT || type > MESSAGE_CARD) {
        return true;
    }
    if (length != sizes[type]) {
        return false;
    }
    switch (type) {
    case MESSAGE_RANGE: return data[0] <= 2;
    case MESSAGE_IMU:   return (data[0] == 0 || data[0] == 1 || data[0] == 3) && data[1] <= 100;
    case MESSAGE_SECURITY: return data[0] <= 3 && data[1] <= 31 && data[2] <= 4;
    case MESSAGE_CARD: return (data[0] == 1 || data[0] == 2) && data[1] <= 1;
    case MESSAGE_TOUCH: return data[0] <= 1;
    default:            return true;
    }
}

static void apply_frame(HgSnapshot *state, const uint8_t *frame, uint32_t now_ms)
{
    const uint8_t type = frame[3];
    const uint8_t *data = frame + HEADER_BYTES;
    const HgStamp stamp = {
        .received_ms = now_ms,
        .uptime_ms = read_u32(frame + 7),
        .sequence = read_u16(frame + 5),
        .present = true
    };

    if (!valid_payload(type, data, frame[4])) {
        ++state->bad_frames;
        return;
    }
    if (!fresh(state->last_frame, now_ms) ||
        (type == MESSAGE_EVENT && data[0] == 1) ||
        stamp.uptime_ms - state->last_frame.uptime_ms > INT32_MAX) {
        clear_readings(state);
        state->event.present = false;
    } else {
        const uint16_t delta = (uint16_t)(stamp.sequence - state->last_frame.sequence);
        if (delta > 1 && delta < 0x8000U) {
            state->missing_frames += delta - 1U;
        }
    }
    state->last_frame = stamp;
    ++state->frames;

    switch (type) {
    case MESSAGE_SECURITY:
        state->security = stamp;
        state->door = data[0];
        state->security_flags = data[1];
        state->authorization_seconds = data[2];
        break;
    case MESSAGE_CARD:
        state->card = stamp;
        state->card_source = data[0];
        state->card_allowed = data[1] != 0;
        break;
    case MESSAGE_EVENT:
        apply_event(state, stamp, data[0]);
        break;
    case MESSAGE_RANGE:
        state->range = stamp;
        state->range_status = data[0];
        state->distance_mm = read_u16(data + 1);
        break;
    case MESSAGE_IMU:
        state->imu = stamp;
        state->imu_flags = data[0];
        state->imu_status = (data[0] & 1U) ? HG_IMU_READY : HG_IMU_CALIBRATING;
        state->imu_calibration_percent = data[1];
        if (state->imu_status == HG_IMU_CALIBRATING) {
            state->bias.present = false;
        }
        for (size_t i = 0; i < 6; ++i) {
            state->imu_raw[i] = read_i16(data + 2 + i * 2);
        }
        for (size_t i = 0; i < 3; ++i) {
            state->angles_tenths[i] = read_i32(data + 14 + i * 4);
        }
        break;
    case MESSAGE_BIAS:
        state->bias = stamp;
        for (size_t i = 0; i < 3; ++i) {
            state->bias_mdps[i] = read_i32(data + i * 4);
        }
        break;
    case MESSAGE_TOUCH:
        state->touch = stamp;
        state->touch_applied = data[0] != 0;
        state->touch_left = read_u16(data + 1);
        state->touch_right = read_u16(data + 3);
        break;
    default:
        ++state->unknown_frames;
        break;
    }
}

static void discard(HgTelemetry *receiver, size_t length)
{
    receiver->used -= length;
    memmove(receiver->buffer, receiver->buffer + length, receiver->used);
}

static void parse_buffer(HgTelemetry *receiver, uint32_t now_ms)
{
    const uint8_t *frame = receiver->buffer;
    while (receiver->used > 0) {
        if (frame[0] != SYNC_FIRST || (receiver->used >= 2 && frame[1] != SYNC_SECOND)) {
            discard(receiver, 1);
            continue;
        }
        if (receiver->used < 5) {
            return;
        }
        if (frame[2] != PROTOCOL_VERSION || frame[4] > MAX_PAYLOAD) {
            ++receiver->state.bad_frames;
            discard(receiver, 1);
            continue;
        }
        const size_t body_end = HEADER_BYTES + frame[4];
        const size_t frame_size = body_end + CRC_BYTES;
        if (receiver->used < frame_size) {
            return;
        }
        if (crc16(frame + 2, body_end - 2) != read_u16(frame + body_end)) {
            /* 从候选帧头的下一字节重新找帧，兼容连续帧和夹在其中的噪声。 */
            ++receiver->state.bad_frames;
            discard(receiver, 1);
            continue;
        }
        apply_frame(&receiver->state, frame, now_ms);
        discard(receiver, frame_size);
    }
}

void hg_telemetry_feed(HgTelemetry *receiver, const uint8_t *data, size_t length, uint32_t now_ms)
{
    if (length == 0) {
        return;
    }
    if (now_ms - receiver->last_byte_ms >= HG_TELEMETRY_TIMEOUT_MS) {
        receiver->used = 0;
    }
    receiver->last_byte_ms = now_ms;
    for (size_t i = 0; i < length; ++i) {
        /* parse_buffer 每轮已消费所有完整帧，剩余缓冲总小于最大帧长。 */
        receiver->buffer[receiver->used++] = data[i];
        parse_buffer(receiver, now_ms);
    }
}

void hg_telemetry_snapshot(const HgTelemetry *receiver, HgSnapshot *out, uint32_t now_ms)
{
    *out = receiver->state;
    if (!fresh(out->last_frame, now_ms)) {
        out->last_frame.present = false;
        clear_readings(out);
        return;
    }
    out->security.present = fresh(out->security, now_ms);
    if (out->security.present && (out->security_flags & 8U) &&
        out->imu_status == HG_IMU_CALIBRATING) {
        out->imu_status = HG_IMU_NEEDS_REFERENCE;
    }
    out->range.present = fresh(out->range, now_ms);
    if (out->imu.present && !fresh(out->imu, now_ms)) {
        out->imu.present = false;
        out->bias.present = false;
        out->imu_status = HG_IMU_UNKNOWN;
    }
}
