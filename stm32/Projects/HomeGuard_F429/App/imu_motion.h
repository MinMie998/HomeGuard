#ifndef HOMEGUARD_IMU_MOTION_H
#define HOMEGUARD_IMU_MOTION_H

#include "mpu6050.h"

typedef struct
{
    bool ready;
    bool stationary;
    bool needsReference;
    uint8_t calibrationPercent;
    int32_t rollTenths;
    int32_t pitchTenths;
    int32_t turnTenths;
    int32_t biasXMilliDps;
    int32_t biasYMilliDps;
    int32_t biasZMilliDps;
} ImuMotion;

/* 操作者确认关门后，采集静止样本并建立门角零点。 */
void ImuMotion_BeginReference(void);
void ImuMotion_InvalidateReference(void);
const ImuMotion *ImuMotion_Update(const Mpu6050Sample *sample, uint32_t timestampMs);

#endif
