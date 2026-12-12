#include "app_sensors.h"
#include "buzzer.h"
#include "screen.h"
#include "security.h"
#include "stm32f429i_discovery.h"
#include "stm32f4xx_it.h"
#include "telemetry.h"
#include "uart.h"

#ifdef HOMEGUARD_USE_FREERTOS
#include "homeguard_rtos.h"
#endif

#define TOUCH_POLL_INTERVAL_MS 10U

static void RunHomeGuard(void)
{
#ifndef HOMEGUARD_USE_FREERTOS
    uint32_t lastTouchPoll;
    uint32_t now;
    ScreenSecurityAction action;
    SecurityStatus securityStatus;
#endif

    Security_Init();

    Uart_Init();
    Telemetry_Event(TELEMETRY_BOOT);
    if ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL)
    {
        /* LCD 和 SDRAM 依赖已配置的板级时钟。OTA 试启动会由看门狗回退。 */
        Telemetry_Event(TELEMETRY_CLOCK_FAILED);
        while (1)
        {
            __WFI();
        }
    }
#ifndef HOMEGUARD_USE_FREERTOS
    if (!SystemTick_Init())
    {
        Telemetry_Event(TELEMETRY_TICK_FAILED);
        while (1)
        {
            __WFI();
        }
    }
#endif
    /* 先建立时基，再初始化屏幕和触摸与 MPU6050 共用的 I²C3。 */
#ifdef HOMEGUARD_USE_FREERTOS
    Bus_Init();
#endif
    Screen_Init();
    AppSensors_Init();
#ifndef HOMEGUARD_USE_FREERTOS
    lastTouchPoll = SystemTick_GetMilliseconds();
#endif

    /* 绿灯表示板级初始化完成。 */
    STM_EVAL_LEDInit(LED3);
    STM_EVAL_LEDOn(LED3);
#ifdef HOMEGUARD_USE_FREERTOS
    Comm_PostEvent(TELEMETRY_BOARD_READY);
#else
    Telemetry_Event(TELEMETRY_BOARD_READY);
#endif
#ifdef HOMEGUARD_USE_FREERTOS
    HomeGuardRtos_Run();
#else

    while (1)
    {
        action = SCREEN_SECURITY_NONE;
        now = SystemTick_GetMilliseconds();
        if (now - lastTouchPoll >= TOUCH_POLL_INTERVAL_MS)
        {
            lastTouchPoll = now;
            Screen_Update();
            action = Screen_TakeSecurityAction();
        }
        now = SystemTick_GetMilliseconds();
        AppSensors_Update(now, Screen_TakeImuZeroRequest());
        /* 先处理本轮采样结果，再决定是否允许授权或消警。 */
        now = SystemTick_GetMilliseconds();
        switch (action)
        {
#if HOMEGUARD_ENABLE_TEST_AUTH
            case SCREEN_SECURITY_TEST_AUTH:
                Security_GrantDoorAuthorization(now);
                break;
#endif
            case SCREEN_SECURITY_CLEAR:
                Security_ClearDoorAlarm();
                break;
            default:
                break;
        }
        Buzzer_Update(now);
        Security_GetStatus(now, &securityStatus);
        Screen_SetSecurity(&securityStatus);
        __WFI();
    }
#endif
}

int main(void)
{
#ifdef HOMEGUARD_USE_FREERTOS
    HomeGuardRtos_Start(RunHomeGuard);
#else
    RunHomeGuard();
#endif
    return 0;
}
