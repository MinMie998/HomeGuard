#include "homeguard_rtos.h"

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f429i_discovery.h"

#define APP_STACK_WORDS 1024U
#define HEARTBEAT_STACK_WORDS 128U
#define HEARTBEAT_INTERVAL_MS 500U

static StackType_t appStack[APP_STACK_WORDS];
static StackType_t heartbeatStack[HEARTBEAT_STACK_WORDS];
static StaticTask_t appTask;
static StaticTask_t heartbeatTask;
static StackType_t idleStack[configMINIMAL_STACK_SIZE];
static StaticTask_t idleTask;
static void (*application)(void);

void HomeGuardRtos_Fault(void)
{
    __disable_irq();
    if ((CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) != 0U)
    {
        __BKPT(0);
    }
    for (;;)
    {
        __WFI();
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    HomeGuardRtos_Fault();
}

void vApplicationGetIdleTaskMemory(StaticTask_t **task, StackType_t **stack,
                                   configSTACK_DEPTH_TYPE *stackWords)
{
    *task = &idleTask;
    *stack = idleStack;
    *stackWords = configMINIMAL_STACK_SIZE;
}

static void RunApplication(void *context)
{
    (void)context;
    application();
    HomeGuardRtos_Fault();
}

static void RunHeartbeat(void *context)
{
    (void)context;
    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(HEARTBEAT_INTERVAL_MS));
        STM_EVAL_LEDToggle(LED3);
    }
}

void HomeGuardRtos_StartHeartbeat(void)
{
    /* 绿灯由独立低优先级任务驱动，便于观察调度是否正常。 */
    const TaskHandle_t task = xTaskCreateStatic(RunHeartbeat, "Heartbeat", HEARTBEAT_STACK_WORDS,
                                               NULL, tskIDLE_PRIORITY + 1U, heartbeatStack, &heartbeatTask);
    configASSERT(task != NULL);
}

void HomeGuardRtos_WaitNextTick(void)
{
    vTaskDelay(1U);
}

void HomeGuardRtos_Start(void (*runApplication)(void))
{
    TaskHandle_t task;

    SystemCoreClockUpdate();
    application = runApplication;
    task = xTaskCreateStatic(RunApplication, "HomeGuard", APP_STACK_WORDS,
                             NULL, tskIDLE_PRIORITY + 2U, appStack, &appTask);
    configASSERT(task != NULL);
    vTaskStartScheduler();
    HomeGuardRtos_Fault();
}

