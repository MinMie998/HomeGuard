#ifndef HOMEGUARD_RTOS_H
#define HOMEGUARD_RTOS_H

#include "screen.h"
#include "telemetry.h"

void HomeGuardRtos_Start(void (*runApplication)(void));
void HomeGuardRtos_Run(void);
bool Bus_Take(void);
void Bus_Give(void);
void Ui_PostRange(HcSr04Result result, uint32_t mm);
void Ui_PostImu(const Mpu6050Sample *sample, const ImuMotion *motion);
void Comm_PostEvent(TelemetryEvent event);
void Comm_PostTouch(uint16_t left, uint16_t right, bool applied);
void Comm_PostPerf(const char *text);
void Comm_PostBias(const ImuMotion *motion);
void Comm_PostRange(HcSr04Result result, uint32_t mm);
void Comm_PostImu(const Mpu6050Sample *sample, const ImuMotion *motion);
void Diag_Record(uint8_t type, uint32_t a, uint32_t b);

#endif
