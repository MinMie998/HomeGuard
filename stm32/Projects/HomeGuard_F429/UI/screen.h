#ifndef HOMEGUARD_SCREEN_H
#define HOMEGUARD_SCREEN_H

#include "security.h"

typedef enum
{
    SCREEN_SECURITY_NONE,
    SCREEN_SECURITY_TEST_AUTH,
    SCREEN_SECURITY_CLEAR
} ScreenSecurityAction;

void Screen_Init(void);
void Screen_Update(void);
void Screen_SetRange(HcSr04Result result, uint32_t distanceMm);
void Screen_SetImu(const Mpu6050Sample *sample, const ImuMotion *motion);
void Screen_SetSecurity(const SecurityStatus *status);
bool Screen_TakeImuZeroRequest(void);
ScreenSecurityAction Screen_TakeSecurityAction(void);

#endif
