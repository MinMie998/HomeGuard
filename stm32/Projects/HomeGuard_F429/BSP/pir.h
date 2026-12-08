#ifndef HOMEGUARD_PIR_H
#define HOMEGUARD_PIR_H

#include <stdbool.h>

void Pir_Init(void);
/* 读取 HC-SR501 的当前输出。上电预热和报警判定由应用处理。 */
bool Pir_IsMotionDetected(void);

#endif
