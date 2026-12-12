#include "homeguard_rtos.h"

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f429i_discovery.h"

#include "semphr.h"
#include "app_sensors.h"
#include "buzzer.h"
#include "stm32f4xx_it.h"
#include "uart.h"
#include "reader.h"
#include <string.h>
#include <stdio.h>

/* 启动任务在硬件就绪后成为唯一的 LVGL 调用者。栈深单位为 32 位字。 */
static StackType_t appStack[1536], sensorStack[768], commStack[512];
static StaticTask_t appTask, sensorTask, commTask;
static TaskHandle_t uiHandle, sensorHandle, commHandle;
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

typedef struct
{
    SecurityStatus security;
    HcSr04Result range;
    uint32_t mm;
    Mpu6050Sample sample;
    ImuMotion motion;
    uint32_t imuRevision, rangeRevision;
    bool online;
} Snapshot;

typedef struct
{
    ScreenSecurityAction action;
    bool zero;
    uint32_t at;
} Command;

typedef enum { EVENT, TOUCH, RANGE, IMU, BIAS, STATUS, CARD } Kind;
typedef struct
{
    Kind kind;
    uint32_t a, b, c;
    Mpu6050Sample sample;
    ImuMotion motion;
} Message;

static Snapshot current;
static StaticSemaphore_t busMemory;
static SemaphoreHandle_t bus;
static StaticQueue_t uiMemory, commandMemory, txMemory, perfMemory;
static QueueHandle_t ui, commands, tx, perf;
static uint8_t uiBuffer[sizeof(Snapshot)], commandBuffer[4 * sizeof(Command)];
static uint8_t txBuffer[16 * sizeof(Message)], perfBuffer[192];
static volatile uint32_t dropped;
static uint32_t acquiredAt;
static volatile uint32_t busTimeouts;

bool Bus_Take(void)
{
    const uint32_t start = SystemTick_GetMilliseconds();
    if (xSemaphoreTake(bus, pdMS_TO_TICKS(5)) != pdTRUE)
    {
        ++busTimeouts;
        Diag_Record(3, 5, busTimeouts);
        return false;
    }
    acquiredAt = SystemTick_GetMilliseconds();
    if (acquiredAt != start) Diag_Record(2, acquiredAt - start, 0);
    return true;
}

void Bus_Give(void)
{
    const uint32_t elapsed = SystemTick_GetMilliseconds() - acquiredAt;
    if (elapsed >= 2U) Diag_Record(4, elapsed, xTaskGetCurrentTaskHandle() == sensorHandle);
    xSemaphoreGive(bus);
}

void Ui_PostRange(HcSr04Result result, uint32_t mm)
{
    current.range = result;
    current.mm = mm;
    ++current.rangeRevision;
}

void Ui_PostImu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
    current.online = sample != NULL;
    if (current.online)
    {
        current.sample = *sample;
        current.motion = *motion;
    }
    ++current.imuRevision;
}

static void Post(const Message *msg)
{
    if (xQueueSend(tx, msg, 0) != pdTRUE)
    {
        taskENTER_CRITICAL();
        ++dropped;
        taskEXIT_CRITICAL();
    }
}

void Comm_PostEvent(TelemetryEvent event)
{
    Message msg = {EVENT};
    msg.a = event;
    Post(&msg);
}

void Comm_PostTouch(uint16_t left, uint16_t right, bool applied)
{
    Message msg = {TOUCH};
    msg.a = left;
    msg.b = right;
    msg.c = applied;
    Post(&msg);
}

void Comm_PostPerf(const char *text)
{
    /* 仅接收 UI 任务的固定长度性能报告。 */
    xQueueOverwrite(perf, text);
}

void Comm_PostRange(HcSr04Result result, uint32_t mm)
{
    Message msg = {RANGE};
    msg.a = result;
    msg.b = mm;
    Post(&msg);
}

void Comm_PostImu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
    Message msg = {IMU};
    msg.sample = *sample;
    msg.motion = *motion;
    Post(&msg);
}

void Comm_PostBias(const ImuMotion *motion)
{
    Message msg = {BIAS};
    msg.motion = *motion;
    Post(&msg);
}

static void PublishStatus(uint32_t now)
{
    static uint32_t last, previous = 0xffffffffU;
    Message msg = {STATUS};
    uint32_t key;
    const SecurityStatus *state = &current.security;
    msg.a = state->door;
    msg.b = (state->nearAlarm ? 1U : 0U) | (state->doorAlarm ? 2U : 0U) |
            (Buzzer_IsSounding() ? 4U : 0U) |
            (current.online && current.motion.needsReference ? 8U : 0U) |
            (Reader_Online() ? 16U : 0U);
    msg.c = state->authorizationSeconds;
    key = msg.a | (msg.b << 8) | (msg.c << 16);
    if (key != previous || now - last >= 1000U)
    {
        Post(&msg);
        previous = key;
        last = now;
    }
}

static void RunSensor(void *context)
{
    TickType_t wake = xTaskGetTickCount();
    (void)context;
    Reader_Init();
    for (;;)
    {
        Command cmd = {SCREEN_SECURITY_NONE};
        uint32_t now = SystemTick_GetMilliseconds();
        ReaderEvent card;
        if (xQueueReceive(commands, &cmd, 0) == pdTRUE && now - cmd.at > 250U)
        {
            cmd.action = SCREEN_SECURITY_NONE;
            cmd.zero = false;
        }
        AppSensors_Update(now, cmd.zero);
        now = SystemTick_GetMilliseconds();
        if (Reader_Poll(now, &card))
        {
            Message msg = {CARD};
            msg.a = card.source;
            msg.b = card.allowed;
            if (card.allowed) Security_GrantDoorAuthorization(now);
            Post(&msg);
        }
#if HOMEGUARD_ENABLE_TEST_AUTH
        if (cmd.action == SCREEN_SECURITY_TEST_AUTH) Security_GrantDoorAuthorization(now);
#endif
        if (cmd.action == SCREEN_SECURITY_CLEAR) Security_ClearDoorAlarm();
        Buzzer_Update(now);
        Security_GetStatus(now, &current.security);
        PublishStatus(now);
        xQueueOverwrite(ui, &current);
        if (xTaskDelayUntil(&wake, pdMS_TO_TICKS(10)) == pdFALSE)
        {
            Diag_Record(5, xTaskGetTickCount() - wake, 0);
            wake = xTaskGetTickCount();
            vTaskDelay(1);
        }
    }
}

static void RunComm(void *context)
{
    Message msg;
    char report[192];
    uint32_t last = 0;
    (void)context;
    for (;;)
    {
        if (xQueueReceive(tx, &msg, pdMS_TO_TICKS(50)) == pdTRUE)
        {
            switch (msg.kind)
            {
                case EVENT: Telemetry_Event((TelemetryEvent)msg.a); break;
                case TOUCH: Telemetry_TouchCalibration(msg.a, msg.b, msg.c != 0U); break;
                case RANGE: Telemetry_Range((HcSr04Result)msg.a, msg.b); break;
                case IMU: Telemetry_Imu(&msg.sample, &msg.motion); break;
                case BIAS: Telemetry_ImuBias(&msg.motion); break;
                case STATUS: Telemetry_Status(msg.a, msg.b, msg.c); break;
                case CARD: Telemetry_Card(msg.a, msg.b); break;
            }
        }
        if (xQueueReceive(perf, report, 0) == pdTRUE)
        {
            printf("%s\r\n", report);
        }
        if (SystemTick_GetMilliseconds() - last >= 1000U)
        {
            uint32_t pc, gateway;
            uint16_t peak;
            last = SystemTick_GetMilliseconds();
            Uart_GetStats(&pc, &gateway, &peak);
            Diag_Record(6, pc, gateway);
            Diag_Record(7, dropped, peak);
            Diag_Record(8, uxTaskGetStackHighWaterMark(sensorHandle) * 4U,
                           uxTaskGetStackHighWaterMark(uiHandle) * 4U);
            Diag_Record(9, uxTaskGetStackHighWaterMark(commHandle) * 4U, busTimeouts);
        }
    }
}

void HomeGuardRtos_Run(void)
{
    Snapshot next;
    uint32_t imuRevision = 0, rangeRevision = 0;
    commHandle = xTaskCreateStatic(RunComm, "Comm", 512, NULL, 1, commStack, &commTask);
    sensorHandle = xTaskCreateStatic(RunSensor, "Sensor", 768, NULL, 3, sensorStack, &sensorTask);
    configASSERT(commHandle && sensorHandle);
    for (;;)
    {
        Command cmd;
        uint32_t start;
        if (xQueueReceive(ui, &next, 0) == pdTRUE)
        {
            if (next.rangeRevision != rangeRevision)
            {
                Screen_SetRange(next.range, next.mm);
                rangeRevision = next.rangeRevision;
            }
            if (next.imuRevision != imuRevision)
            {
                Screen_SetImu(next.online ? &next.sample : NULL, next.online ? &next.motion : NULL);
                imuRevision = next.imuRevision;
            }
            Screen_SetSecurity(&next.security);
        }
        start = SystemTick_GetMilliseconds();
        Screen_Update();
        cmd.at = SystemTick_GetMilliseconds();
        if (cmd.at - start >= 10U) Diag_Record(10, cmd.at - start, 0);
        cmd.action = Screen_TakeSecurityAction();
        cmd.zero = Screen_TakeImuZeroRequest();
        if ((cmd.zero || cmd.action != SCREEN_SECURITY_NONE) && xQueueSend(commands, &cmd, 0) != pdTRUE)
        {
            Diag_Record(11, cmd.action, cmd.zero);
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void HomeGuardRtos_Start(void (*runApplication)(void))
{
    SystemCoreClockUpdate();
    application = runApplication;
    bus = xSemaphoreCreateMutexStatic(&busMemory);
    ui = xQueueCreateStatic(1, sizeof(Snapshot), uiBuffer, &uiMemory);
    commands = xQueueCreateStatic(4, sizeof(Command), commandBuffer, &commandMemory);
    tx = xQueueCreateStatic(16, sizeof(Message), txBuffer, &txMemory);
    perf = xQueueCreateStatic(1, sizeof(perfBuffer), perfBuffer, &perfMemory);
    configASSERT(bus && ui && commands && tx && perf);
    uiHandle = xTaskCreateStatic(RunApplication, "LVGL", 1536, NULL, 2, appStack, &appTask);
    configASSERT(uiHandle);
    vTaskStartScheduler();
    HomeGuardRtos_Fault();
}
