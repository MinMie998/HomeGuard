#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "state_json.h"

static const uint8_t range_frame[] = {
    0xA5, 0x5A, 0x01, 0x02, 0x03, 0x05, 0x00, 0x78,
    0x00, 0x00, 0x00, 0x00, 0x1E, 0x01, 0xAD, 0xC6
};

static void write_le(uint8_t *out, uint32_t value, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        out[i] = (uint8_t)(value >> (8 * i));
    }
}

static void send(HgTelemetry *receiver, uint8_t type, const uint8_t *payload, uint8_t length,
                 uint16_t seq, uint32_t uptime, uint32_t now)
{
    uint8_t frame[HG_FRAME_MAX_BYTES] = {0xA5, 0x5A, 1, type, length};
    write_le(frame + 5, seq, 2);
    write_le(frame + 7, uptime, 4);
    memcpy(frame + 11, payload, length);
    uint16_t crc = 0xFFFF;
    for (size_t i = 2; i < 11U + length; ++i) {
        crc ^= (uint16_t)frame[i] << 8;
        for (unsigned bit = 0; bit < 8; ++bit) {
            const bool high_bit = (crc & 0x8000) != 0;
            crc <<= 1;
            if (high_bit) {
                crc ^= 0x1021;
            }
        }
    }
    write_le(frame + 11 + length, crc, 2);
    hg_telemetry_feed(receiver, frame, 13U + length, now);
}

static void test_stream(void)
{
    HgTelemetry receiver = {0};
    HgSnapshot state;
    for (size_t split = 1; split < sizeof(range_frame); ++split) {
        memset(&receiver, 0, sizeof(receiver));
        hg_telemetry_feed(&receiver, range_frame, split, 1);
        hg_telemetry_snapshot(&receiver, &state, 1);
        assert(!state.last_frame.present);
        hg_telemetry_feed(&receiver, range_frame + split, sizeof(range_frame) - split, 2);
        hg_telemetry_snapshot(&receiver, &state, 2);
        assert(state.frames == 1 && state.distance_mm == 286 && state.range.present);
    }
    memset(&receiver, 0, sizeof(receiver));
    const uint8_t noise[] = {0, 0xA5, 0, 0xA5, 0x5A, 1, 2, 3};
    hg_telemetry_feed(&receiver, noise, sizeof(noise), 20);
    hg_telemetry_feed(&receiver, range_frame, sizeof(range_frame), 21);
    hg_telemetry_snapshot(&receiver, &state, 22);
    assert(state.frames == 1 && state.bad_frames == 1 && state.distance_mm == 286);

    hg_telemetry_feed(&receiver, range_frame, 7, 23);
    hg_telemetry_feed(&receiver, range_frame + 7, sizeof(range_frame) - 7, 1523);
    hg_telemetry_snapshot(&receiver, &state, 1523);
    assert(!state.last_frame.present && !state.range.present && state.frames == 1);
}

static void test_sensor_state(void)
{
    HgTelemetry receiver = {0};
    HgSnapshot state;
    const uint8_t range[] = {0, 0x1E, 1};
    const uint8_t no_echo[] = {1, 0, 0};
    uint8_t imu[26] = {3, 100};
    uint8_t bias[12] = {0};
    const uint8_t touch[] = {1, 79, 0, 160, 0};
    const uint8_t failed[] = {10};
    const uint8_t boot[] = {1};
    write_le(imu + 2, (uint16_t)(int16_t)-100, 2);
    write_le(imu + 6, 16384, 2);
    write_le(imu + 18, 123, 4);
    write_le(imu + 22, (uint32_t)(int32_t)-11, 4);
    write_le(bias, (uint32_t)(int32_t)-500, 4);

    send(&receiver, 2, range, sizeof(range), UINT16_MAX, UINT32_MAX, UINT32_MAX - 10);
    send(&receiver, 3, imu, sizeof(imu), 0, 1, UINT32_MAX - 5);
    send(&receiver, 4, bias, sizeof(bias), 1, 2, 2);
    send(&receiver, 5, touch, sizeof(touch), 2, 3, 3);
    send(&receiver, 2, no_echo, sizeof(no_echo), 4, 4, 4);
    hg_telemetry_snapshot(&receiver, &state, 10);
    assert(state.frames == 5 && state.missing_frames == 1 && state.last_frame.present);
    assert(state.range_status == 1 && state.imu_status == HG_IMU_READY);
    assert(state.imu_raw[0] == -100 && state.imu_raw[2] == 16384 && state.angles_tenths[2] == -11);
    assert(state.bias_mdps[0] == -500 && state.touch_applied && state.touch_right == 160);
    const HgNetwork ap = {.direct = true, .ip = "192.168.4.1"};
    char json[1536];
    assert(hg_state_json(json, sizeof(json), &state, &ap, 10) > 0);
    assert(strstr(json, "\"distanceMm\":null") != NULL);
    assert(strstr(json, "\"turn\":-1.1") != NULL);
    assert(strstr(json, "\"ageMs\":6") != NULL);
    puts(json);
    assert(hg_state_json(json, 8, &state, &ap, 10) == 0);

    imu[0] = 0;
    imu[1] = 20;
    send(&receiver, 3, imu, sizeof(imu), 5, 5, 11);
    hg_telemetry_snapshot(&receiver, &state, 11);
    assert(state.imu_status == HG_IMU_CALIBRATING && state.imu.present && !state.bias.present);
    assert(hg_state_json(json, sizeof(json), &state, &ap, 11) > 0);
    assert(strstr(json, "\"anglesDeg\":null") != NULL);

    send(&receiver, 1, failed, sizeof(failed), 6, 6, 12);
    send(&receiver, 2, range, sizeof(range), 7, 7, 13);
    hg_telemetry_snapshot(&receiver, &state, 13);
    assert(state.imu_status == HG_IMU_UNAVAILABLE && !state.imu.present && !state.bias.present);
    assert(state.range.present && state.event_code == 10);
    send(&receiver, 1, boot, sizeof(boot), 0, 0, 14);
    hg_telemetry_snapshot(&receiver, &state, 14);
    assert(!state.range.present && !state.touch.present && state.event_code == 1);
    assert(state.missing_frames == 1);
}

static void test_expiry_and_types(void)
{
    HgTelemetry receiver = {0};
    HgSnapshot state;
    const uint8_t range[] = {0, 0x1E, 1};
    const uint8_t invalid_range[] = {3, 0, 0};
    const uint8_t uncalibrated_imu[26] = {0, 30};
    send(&receiver, 3, uncalibrated_imu, sizeof(uncalibrated_imu), 0, 0, 1000);
    send(&receiver, 2, invalid_range, sizeof(invalid_range), 1, 1, 1200);
    send(&receiver, 2, range, sizeof(range), 2, 2, 2500);
    send(&receiver, 23, range, sizeof(range), 3, 3, 2550);
    hg_telemetry_snapshot(&receiver, &state, 2551);
    assert(state.last_frame.present && state.range.present && !state.imu.present);
    assert(state.imu_status == HG_IMU_UNKNOWN && state.bad_frames == 1 && state.unknown_frames == 1);
    hg_telemetry_snapshot(&receiver, &state, 4050);
    assert(!state.last_frame.present && !state.range.present);
}

static void test_security(void)
{
    HgTelemetry rx = {0};
    HgSnapshot s;
    HgNetwork net = {.uptime_s = 3600, .min_heap_bytes = 23000};
    char json[1536];
    send(&rx, 3, (uint8_t[26]){0}, 26, 1, 1, 1);
    send(&rx, 6, (uint8_t[]){3, 30, 0}, 3, 2, 2, 2);
    send(&rx, 7, (uint8_t[]){2, 0}, 2, 3, 3, 3);
    send(&rx, 6, (uint8_t[]){4, 0, 0}, 3, 4, 4, 4);
    send(&rx, 7, (uint8_t[]){0, 1}, 2, 5, 5, 5);
    hg_telemetry_snapshot(&rx, &s, 6);
    assert(s.bad_frames == 2 && s.imu_status == HG_IMU_NEEDS_REFERENCE);
    assert(hg_state_json(json, sizeof json, &s, &net, 6));
    assert(strstr(json, "\"doorState\":\"forced\"") && strstr(json, "\"buzzerActive\":true"));
    assert(strstr(json, "\"source\":\"hce\",\"allowed\":false"));
    assert(strstr(json, "\"result\":\"denied\""));
    assert(strstr(json, "\"gatewayUptimeSec\":3600,\"minFreeHeapBytes\":23000"));
    for (unsigned i = 1; i <= 6; ++i) {
        const char *results[] = {"", "unknown", "granted", "no_reference", "not_closed", "alarm", "alarm"};
        send(&rx, 7, (uint8_t[]){1, (uint8_t)i}, 2, 5+i, 5+i, 5+i);
        hg_telemetry_snapshot(&rx, &s, 5+i);
        assert(hg_state_json(json, sizeof json, &s, &net, 5+i));
        char expected[80];
        snprintf(expected, sizeof expected, "\"allowed\":true,\"result\":\"%s\"", results[i]);
        assert(strstr(json, expected));
    }
    assert(s.bad_frames == 3);
    send(&rx, 3, (uint8_t[26]){0}, 26, 12, 12, 1400);
    hg_telemetry_snapshot(&rx, &s, 1502);
    assert(!s.security.present && s.card.present && s.imu_status == HG_IMU_CALIBRATING);
    send(&rx, 1, (uint8_t[]){1}, 1, 0, 0, 1510);
    hg_telemetry_snapshot(&rx, &s, 1510);
    assert(!s.card.present && !s.security.present);
}

int main(void)
{
    test_security();
    test_stream();
    test_sensor_state();
    test_expiry_and_types();
    puts("HomeGuard gateway parser and snapshot checks passed");
    return 0;
}
