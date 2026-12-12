#include "telemetry.h"

#if defined(HOMEGUARD_BINARY_TELEMETRY) || defined(HOMEGUARD_ESP32_GATEWAY)
#define TELEMETRY_ENCODE_FRAMES
#endif

#ifdef TELEMETRY_ENCODE_FRAMES

#include "stm32f4xx_it.h"
#include "uart.h"

#define FRAME_SYNC_1    0xA5U
#define FRAME_SYNC_2    0x5AU
#define FRAME_VERSION   1U
#define FRAME_HEADER    11U
#define MAX_PAYLOAD     32U

#define MESSAGE_EVENT           0x01U
#define MESSAGE_RANGE           0x02U
#define MESSAGE_IMU             0x03U
#define MESSAGE_IMU_BIAS        0x04U
#define MESSAGE_TOUCH_X         0x05U

static uint16_t nextSequence;

static void PutU16(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8);
}

static void PutU32(uint8_t *out, uint32_t value)
{
    PutU16(out, (uint16_t)value);
    PutU16(out + 2, (uint16_t)(value >> 16));
}

static uint16_t ComputeCrc(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFU;
    unsigned int bit;

    /* CRC-16/CCITT-FALSE，按最高位移入。 */
    while (length-- != 0U)
    {
        crc ^= (uint16_t)(*data++ << 8);
        for (bit = 0U; bit < 8U; ++bit)
        {
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000U) ? 0x1021U : 0U));
        }
    }
    return crc;
}

static void SendFrame(uint8_t type, const uint8_t *payload, uint8_t length)
{
    uint8_t frame[FRAME_HEADER + MAX_PAYLOAD + 2U];
    uint8_t offset;

    frame[0] = FRAME_SYNC_1;
    frame[1] = FRAME_SYNC_2;
    frame[2] = FRAME_VERSION;
    frame[3] = type;
    frame[4] = length;
    PutU16(&frame[5], nextSequence++);
    PutU32(&frame[7], SystemTick_GetMilliseconds());
    for (offset = 0U; offset < length; ++offset)
    {
        frame[FRAME_HEADER + offset] = payload[offset];
    }
    PutU16(&frame[FRAME_HEADER + length], ComputeCrc(frame + 2, FRAME_HEADER - 2U + length));
#ifdef HOMEGUARD_ESP32_GATEWAY
    Uart_GatewayQueue(frame, FRAME_HEADER + length + 2U);
#endif
#ifdef HOMEGUARD_BINARY_TELEMETRY
    Uart_Write(frame, FRAME_HEADER + length + 2U);
#endif
}

/* 状态帧只传枚举和位域，不把 C 结构体的填充字节放上总线。 */
void Telemetry_Status(uint8_t door, uint8_t flags, uint8_t seconds)
{
    const uint8_t data[3] = {door, flags, seconds};
    SendFrame(6U, data, sizeof data);
}

void Telemetry_Card(uint8_t source, uint8_t result)
{
    const uint8_t data[2] = {source, result};
    SendFrame(7U, data, sizeof data);
}

static void SendEvent(TelemetryEvent event)
{
    const uint8_t payload = (uint8_t)event;

    SendFrame(MESSAGE_EVENT, &payload, 1U);
}

static void SendRange(HcSr04Result result, uint32_t distanceMm)
{
    uint8_t payload[3];

    if (result == HC_SR04_PENDING)
    {
        return;
    }
    payload[0] = (result == HC_SR04_VALID) ? 0U : (result == HC_SR04_NO_ECHO) ? 1U : 2U;
    PutU16(&payload[1], (result == HC_SR04_VALID) ? (uint16_t)distanceMm : 0U);
    SendFrame(MESSAGE_RANGE, payload, sizeof payload);
}

static void SendImu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
    uint8_t payload[26];

    payload[0] = motion->ready ? (motion->stationary ? 3U : 1U) : 0U;
    payload[1] = motion->calibrationPercent;
    PutU16(&payload[2], (uint16_t)sample->ax);
    PutU16(&payload[4], (uint16_t)sample->ay);
    PutU16(&payload[6], (uint16_t)sample->az);
    PutU16(&payload[8], (uint16_t)sample->gx);
    PutU16(&payload[10], (uint16_t)sample->gy);
    PutU16(&payload[12], (uint16_t)sample->gz);
    /* 未完成零偏校准时，角度字段填零，由状态位标明有效性。 */
    PutU32(&payload[14], motion->ready ? (uint32_t)motion->rollTenths : 0U);
    PutU32(&payload[18], motion->ready ? (uint32_t)motion->pitchTenths : 0U);
    PutU32(&payload[22], motion->ready ? (uint32_t)motion->turnTenths : 0U);
    SendFrame(MESSAGE_IMU, payload, sizeof payload);
}

static void SendImuBias(const ImuMotion *motion)
{
    uint8_t payload[12];

    PutU32(&payload[0], (uint32_t)motion->biasXMilliDps);
    PutU32(&payload[4], (uint32_t)motion->biasYMilliDps);
    PutU32(&payload[8], (uint32_t)motion->biasZMilliDps);
    SendFrame(MESSAGE_IMU_BIAS, payload, sizeof payload);
}

static void SendTouchCalibration(uint16_t left, uint16_t right, bool applied)
{
    uint8_t payload[5];

    payload[0] = applied ? 1U : 0U;
    PutU16(&payload[1], left);
    PutU16(&payload[3], right);
    SendFrame(MESSAGE_TOUCH_X, payload, sizeof payload);
}

#endif

#ifndef HOMEGUARD_BINARY_TELEMETRY

#include <stdio.h>

static void LogEvent(TelemetryEvent event)
{
    static bool imuUnavailableReported;
    const char *message;

    switch (event)
    {
        case TELEMETRY_BOARD_READY:         message = "HomeGuard F429 ready"; break;
        case TELEMETRY_TICK_FAILED:         message = "SysTick initialization failed"; break;
        case TELEMETRY_CLOCK_FAILED:        message = "System clock failed; LCD and SDRAM not initialized"; break;
        case TELEMETRY_LCD_READY:           message = "LCD ready"; break;
        case TELEMETRY_TOUCH_READY:         message = "STMPE811 touch ready"; break;
        case TELEMETRY_TOUCH_FAILED:        message = "STMPE811 touch initialization failed"; break;
        case TELEMETRY_IMU_FOUND:
            imuUnavailableReported = false;
            message = "MPU6050: WHO_AM_I=0x68, keep still for zeroing";
            break;
        case TELEMETRY_IMU_ZERO_REQUESTED:  message = "MPU6050: zeroing, keep still"; break;
        case TELEMETRY_IMU_UNAVAILABLE:
            if (imuUnavailableReported)
            {
                return;
            }
            imuUnavailableReported = true;
            message = "MPU6050: no valid response at I2C address 0x68";
            break;
        case TELEMETRY_IMU_READ_FAILED:
            imuUnavailableReported = true;
            message = "MPU6050: I2C read failed, retrying";
            break;
        default: return;
    }
    printf("%s\r\n", message);
}

static void LogRange(HcSr04Result result, uint32_t distanceMm)
{
    static HcSr04Result previous;

    if (result == HC_SR04_VALID)
    {
        printf("HC-SR04: %lu.%lu cm\r\n",
               (unsigned long)(distanceMm / 10U), (unsigned long)(distanceMm % 10U));
    }
    else if (result != HC_SR04_PENDING && result != previous)
    {
        /* 相同的无效结果只在状态变化时显示，方便从串口助手读日志。 */
        printf("HC-SR04: %s\r\n", result == HC_SR04_NO_ECHO ? "no echo" : "out of range");
    }
    previous = result;
}

static void LogImu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
    printf("MPU6050: A=%d,%d,%d G=%d,%d,%d\r\n",
           sample->ax, sample->ay, sample->az, sample->gx, sample->gy, sample->gz);
    if (motion->ready)
    {
        printf("IMU (0.1 deg): roll=%ld pitch=%ld turn=%ld %s\r\n",
               (long)motion->rollTenths, (long)motion->pitchTenths,
               (long)motion->turnTenths, motion->stationary ? "still" : "moving");
    }
}

static void LogImuBias(const ImuMotion *motion)
{
    printf("MPU6050 zero bias (mdps): %ld,%ld,%ld\r\n",
           (long)motion->biasXMilliDps, (long)motion->biasYMilliDps,
           (long)motion->biasZMilliDps);
}

static void LogTouchCalibration(uint16_t left, uint16_t right, bool applied)
{
    printf("Touch X %s: %u, %u\r\n", applied ? "reference points" : "defaults",
           (unsigned int)left, (unsigned int)right);
}

#endif

void Telemetry_Event(TelemetryEvent event)
{
#ifdef TELEMETRY_ENCODE_FRAMES
    SendEvent(event);
#endif
#ifndef HOMEGUARD_BINARY_TELEMETRY
    LogEvent(event);
#endif
}

void Telemetry_Range(HcSr04Result result, uint32_t distanceMm)
{
#ifdef TELEMETRY_ENCODE_FRAMES
    SendRange(result, distanceMm);
#endif
#ifndef HOMEGUARD_BINARY_TELEMETRY
    LogRange(result, distanceMm);
#endif
}

void Telemetry_Imu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
#ifdef TELEMETRY_ENCODE_FRAMES
    SendImu(sample, motion);
#endif
#ifndef HOMEGUARD_BINARY_TELEMETRY
    LogImu(sample, motion);
#endif
}

void Telemetry_ImuBias(const ImuMotion *motion)
{
#ifdef TELEMETRY_ENCODE_FRAMES
    SendImuBias(motion);
#endif
#ifndef HOMEGUARD_BINARY_TELEMETRY
    LogImuBias(motion);
#endif
}

void Telemetry_TouchCalibration(uint16_t left, uint16_t right, bool applied)
{
#ifdef TELEMETRY_ENCODE_FRAMES
    SendTouchCalibration(left, right, applied);
#endif
#ifndef HOMEGUARD_BINARY_TELEMETRY
    LogTouchCalibration(left, right, applied);
#endif
}
