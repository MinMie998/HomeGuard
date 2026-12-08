#ifndef HOMEGUARD_MPU6050_H
#define HOMEGUARD_MPU6050_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    int16_t ax, ay, az;
    int16_t gx, gy, gz;
} Mpu6050Sample;

bool Mpu6050_Init(void);
bool Mpu6050_Read(Mpu6050Sample *sample);

#endif
