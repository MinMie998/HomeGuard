#ifndef HOMEGUARD_I2C_BUS_H
#define HOMEGUARD_I2C_BUS_H
#include <stdbool.h>
#include <stdint.h>

void Bus_Init(void);
bool Bus_Take(void);
void Bus_Give(void);
/* 仅允许持锁者在事务失败后调用。 */
void Bus_Recover(void);
uint32_t Bus_TimeoutCount(void);
#endif
