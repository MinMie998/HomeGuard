#ifndef HOMEGUARD_TELEMETRY_H
#define HOMEGUARD_TELEMETRY_H

#include "hc_sr04.h"
#include "imu_motion.h"

typedef enum
{
    TELEMETRY_BOOT = 1,
    TELEMETRY_BOARD_READY = 2,
    TELEMETRY_TICK_FAILED = 3,
    TELEMETRY_LCD_READY = 4,
    TELEMETRY_TOUCH_READY = 5,
    TELEMETRY_TOUCH_FAILED = 6,
    TELEMETRY_IMU_FOUND = 7,
    TELEMETRY_IMU_ZERO_REQUESTED = 8,
    TELEMETRY_IMU_UNAVAILABLE = 9,
    TELEMETRY_IMU_READ_FAILED = 10,
    TELEMETRY_CLOCK_FAILED = 11
} TelemetryEvent;

void Telemetry_Status(uint8_t door, uint8_t flags, uint8_t seconds);
void Telemetry_Card(uint8_t source, uint8_t result);
void Telemetry_Event(TelemetryEvent event);
void Telemetry_Range(HcSr04Result result, uint32_t distanceMm);
void Telemetry_Imu(const Mpu6050Sample *sample, const ImuMotion *motion);
void Telemetry_ImuBias(const ImuMotion *motion);
void Telemetry_TouchCalibration(uint16_t left, uint16_t right, bool applied);

#endif
