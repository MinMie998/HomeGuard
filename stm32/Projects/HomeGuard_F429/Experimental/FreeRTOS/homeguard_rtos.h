#ifndef HOMEGUARD_RTOS_H
#define HOMEGUARD_RTOS_H

void HomeGuardRtos_Start(void (*runApplication)(void));
void HomeGuardRtos_StartHeartbeat(void);
void HomeGuardRtos_WaitNextTick(void);

#endif

