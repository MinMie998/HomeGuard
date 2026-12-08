#ifndef HOMEGUARD_APP_SENSORS_H
#define HOMEGUARD_APP_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

void AppSensors_Init(void);
/* 由主循环调用。now 为系统毫秒计数，zeroRequested 来自屏幕按键。 */
void AppSensors_Update(uint32_t now, bool zeroRequested);

#endif
