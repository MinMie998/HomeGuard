#ifndef HOMEGUARD_FREERTOS_CONFIG_H
#define HOMEGUARD_FREERTOS_CONFIG_H

#include "stm32f4xx.h"

#define configCPU_CLOCK_HZ                      (SystemCoreClock)
#define configTICK_RATE_HZ                      1000U
#define configUSE_16_BIT_TICKS                   0
#define configUSE_PREEMPTION                     1
#define configMAX_PRIORITIES                     4U
#define configUSE_MUTEXES                       1
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define configMINIMAL_STACK_SIZE                 128U
#define configMAX_TASK_NAME_LEN                  12U
#define configUSE_TICK_HOOK                      1
#define configUSE_IDLE_HOOK                      0
#define configCHECK_FOR_STACK_OVERFLOW           2
#define configSUPPORT_STATIC_ALLOCATION          1
#define configSUPPORT_DYNAMIC_ALLOCATION         0
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_vTaskDelay                       1

/* F429 实现了 4 位优先级。允许优先级 5 到 15 的中断调用 RTOS 中断 API。 */
#define configKERNEL_INTERRUPT_PRIORITY         0xF0
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    0x50
#define configASSERT(condition)                 do { if (!(condition)) HomeGuardRtos_Fault(); } while (0)

#define vPortSVCHandler                          SVC_Handler
#define xPortPendSVHandler                       PendSV_Handler
#define xPortSysTickHandler                      SysTick_Handler

void HomeGuardRtos_Fault(void);

#endif

