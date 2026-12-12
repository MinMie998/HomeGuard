#include "screen.h"

#include <string.h>
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR && !defined(HOMEGUARD_BINARY_TELEMETRY)
#include <stdio.h>
#endif

#include "homeguard_perf.h"
#include "homeguard_ui.h"
#include "lvgl.h"
#include "stm32f429i_discovery.h"
#include "stm32f429i_discovery_lcd.h"
#include "stm32f4xx_it.h"
#include "telemetry.h"
#include "touch.h"

#ifdef HOMEGUARD_USE_FREERTOS
#include "homeguard_rtos.h"
#define Telemetry_TouchCalibration Comm_PostTouch
#define Telemetry_Event Comm_PostEvent
#endif

#define DRAW_ROWS          32U
#define CAL_LEFT_X         40U
#define CAL_RIGHT_X       199U
#define CAL_MIN_SPAN      ((CAL_RIGHT_X - CAL_LEFT_X) / 2U)
#define CAL_DEFAULT_LEFT   79U
#define CAL_DEFAULT_RIGHT 160U
#define CAL_MAX_SAMPLES    32U

typedef enum
{
    CAL_OFF,
    CAL_LEFT,
    CAL_RIGHT
} CalibrationStep;

static uint32_t drawBuffer[LCD_PIXEL_WIDTH * DRAW_ROWS / 2U];
static lv_indev_t *touchInput;
static lv_point_t touchPoint;
static bool touchReady;
static uint8_t touchErrors;
static uint32_t lastTouchInit;
static bool touchPressed;
static bool touchAwaitRelease;
static bool buttonWasDown;
static bool imuZeroRequested;
static ScreenSecurityAction securityAction;

static CalibrationStep calibrationStep;
static bool ignoreCurrentContact;
static bool calibrationPressed;
static uint16_t calibratedLeftX = CAL_DEFAULT_LEFT;
static uint16_t calibratedRightX = CAL_DEFAULT_RIGHT;
static uint16_t firstCalibrationX;
static uint32_t calibrationSum;
static uint8_t calibrationSamples;

#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
static uint32_t dwtLastCycles;
static uint64_t dwtAccumCycles;
static uint32_t dwtCyclesPerUs;

static void BoardPerfInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    dwtLastCycles = 0U;
    dwtAccumCycles = 0ULL;
    dwtCyclesPerUs = SystemCoreClock / 1000000U;
    if (dwtCyclesPerUs == 0U)
    {
        dwtCyclesPerUs = 1U;
    }
}

static uint32_t BoardPerfTimeUs(void)
{
    const uint32_t nowCycles = DWT->CYCCNT;
    const uint32_t delta = nowCycles - dwtLastCycles;
    dwtLastCycles = nowCycles;
    dwtAccumCycles += delta;
    return (uint32_t)(dwtAccumCycles / dwtCyclesPerUs);
}
#endif

static void FlushDisplay(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    const uint32_t width = (uint32_t)(area->x2 - area->x1 + 1);
    const uint32_t stride = lv_draw_buf_width_to_stride(width, LV_COLOR_FORMAT_RGB565);
    uint16_t *destination = (uint16_t *)LCD_FRAME_BUFFER +
        (uint32_t)area->y1 * LCD_PIXEL_WIDTH + (uint32_t)area->x1;
    int32_t row;
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
    const uint32_t copyStartUs = BoardPerfTimeUs();
#endif

    /* 局部绘制缓冲逐行复制到 LTDC 正在扫描的 RGB565 帧缓冲。 */
    for (row = area->y1; row <= area->y2; ++row)
    {
        memcpy(destination, pixels, width * sizeof *destination);
        destination += LCD_PIXEL_WIDTH;
        pixels += stride;
    }
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
    HomeGuardPerf_RecordFlushCopy(area, BoardPerfTimeUs() - copyStartUs);
#endif
    lv_display_flush_ready(display);
}

static void ReadTouchInput(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    data->point = touchPoint;
    data->state = touchPressed && calibrationStep == CAL_OFF ?
        LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static uint16_t MapTouchX(uint16_t measured)
{
    const int32_t x = (int32_t)CAL_LEFT_X +
        (((int32_t)measured - calibratedLeftX) * (int32_t)(CAL_RIGHT_X - CAL_LEFT_X)) /
        (calibratedRightX - calibratedLeftX);

    if (x < 0)
    {
        return 0U;
    }
    return (x < LCD_PIXEL_WIDTH) ? (uint16_t)x : LCD_PIXEL_WIDTH - 1U;
}

static void UpdateCalibration(bool pressed, bool hasCoordinate, uint16_t x)
{
    uint16_t measured;
    bool rejected = false;

    if (ignoreCurrentContact)
    {
        ignoreCurrentContact = pressed;
        return;
    }
    if (pressed)
    {
        if (hasCoordinate && calibrationSamples < CAL_MAX_SAMPLES)
        {
            calibrationSum += x;
            ++calibrationSamples;
            if (!calibrationPressed)
            {
                calibrationPressed = true;
                HomeGuardUi_ShowBoardCalibration((uint8_t)calibrationStep, true, false);
            }
        }
        return;
    }
    if (calibrationSamples == 0U)
    {
        return;
    }

    measured = (uint16_t)((calibrationSum + calibrationSamples / 2U) / calibrationSamples);
    calibrationSum = 0U;
    calibrationSamples = 0U;
    calibrationPressed = false;
    if (calibrationStep == CAL_LEFT)
    {
        firstCalibrationX = measured;
        calibrationStep = CAL_RIGHT;
    }
    else if (measured < firstCalibrationX + CAL_MIN_SPAN)
    {
        calibrationStep = CAL_LEFT;
        rejected = true;
    }
    else
    {
        calibratedLeftX = firstCalibrationX;
        calibratedRightX = measured;
        calibrationStep = CAL_OFF;
        Telemetry_TouchCalibration(calibratedLeftX, calibratedRightX, true);
    }
    HomeGuardUi_ShowBoardCalibration((uint8_t)calibrationStep, false, rejected);
}

static void PollTouch(void)
{
    const bool buttonDown = STM_EVAL_PBGetState(BUTTON_USER) != 0U;
    TouchSample sample;

    if (buttonDown && !buttonWasDown && calibrationStep == CAL_OFF)
    {
        calibrationStep = CAL_LEFT;
        ignoreCurrentContact = touchPressed;
        calibrationPressed = false;
        calibrationSum = 0U;
        calibrationSamples = 0U;
        lv_indev_reset(touchInput, NULL);
        HomeGuardUi_ShowBoardCalibration((uint8_t)calibrationStep, false, false);
    }
    buttonWasDown = buttonDown;

    {
        bool success;
#ifdef HOMEGUARD_USE_FREERTOS
        if (!Bus_Take()) return;
#endif
        success = Touch_Read(touchPressed || touchAwaitRelease, &sample);
#ifdef HOMEGUARD_USE_FREERTOS
        Bus_Give();
#endif
        if (success)
        {
            touchErrors = 0;
        }
        else if (++touchErrors >= 3U)
        {
            touchReady = false;
            lastTouchInit = SystemTick_GetMilliseconds();
            HomeGuardUi_SetTouchReady(false);
            Telemetry_Event(TELEMETRY_TOUCH_FAILED);
        }
    }
    if (touchErrors)
    {
        if (!touchAwaitRelease)
        {
            /* 通信失败时取消触摸。禁止 LVGL 用旧坐标生成点击。 */
            touchAwaitRelease = true;
            touchPressed = false;
            lv_indev_reset(touchInput, NULL);
            calibrationPressed = false;
            calibrationSum = 0U;
            calibrationSamples = 0U;
            if (calibrationStep != CAL_OFF)
            {
                HomeGuardUi_ShowBoardCalibration((uint8_t)calibrationStep, false, false);
            }
        }
        return;
    }
    if (touchAwaitRelease)
    {
        touchAwaitRelease = sample.pressed;
        ignoreCurrentContact = sample.pressed;
        return;
    }
    if (calibrationStep != CAL_OFF)
    {
        UpdateCalibration(sample.pressed, sample.hasCoordinate, sample.x);
    }
    else if (sample.pressed && sample.hasCoordinate)
    {
        touchPoint.x = MapTouchX(sample.x);
        touchPoint.y = sample.y < LCD_PIXEL_HEIGHT ? sample.y : LCD_PIXEL_HEIGHT - 1U;
    }
    touchPressed = sample.pressed;
}

static void ConnectTouch(void)
{
#ifdef HOMEGUARD_USE_FREERTOS
    if (!Bus_Take()) return;
#endif
    lastTouchInit = SystemTick_GetMilliseconds();
    touchReady = Touch_Init();
#ifdef HOMEGUARD_USE_FREERTOS
    Bus_Give();
#endif
    if (!touchReady)
    {
        if (touchErrors == 0U) Telemetry_Event(TELEMETRY_TOUCH_FAILED);
        touchErrors = 3U;
        return;
    }
    touchErrors = 0;
    if (touchInput == NULL)
    {
        STM_EVAL_PBInit(BUTTON_USER, BUTTON_MODE_GPIO);
        touchInput = lv_indev_create();
        lv_indev_set_type(touchInput, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(touchInput, lv_display_get_default());
        lv_indev_set_read_cb(touchInput, ReadTouchInput);
        lv_timer_set_period(lv_indev_get_read_timer(touchInput), 10U);
    }
    Telemetry_Event(TELEMETRY_TOUCH_READY);
    Telemetry_TouchCalibration(calibratedLeftX, calibratedRightX, calibratedRightX != CAL_DEFAULT_RIGHT ||
                               calibratedLeftX != CAL_DEFAULT_LEFT);
}

void Screen_Init(void)
{
    lv_display_t *display;

    /* 外部 SDRAM 就绪后再初始化 LVGL 堆。 */
    LCD_Init();
    LCD_LayerInit();
    LCD_SetLayer(LCD_BACKGROUND_LAYER);
    LTDC_LayerCmd(LTDC_Layer2, DISABLE);
    LTDC_ReloadConfig(LTDC_IMReload);
    memset((void *)LCD_FRAME_BUFFER, 0, LCD_PIXEL_WIDTH * LCD_PIXEL_HEIGHT * 2U);
    LTDC_Cmd(ENABLE);

    lv_init();
    lv_tick_set_cb(SystemTick_GetMilliseconds);
    display = lv_display_create(LCD_PIXEL_WIDTH, LCD_PIXEL_HEIGHT);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, drawBuffer, NULL, sizeof drawBuffer, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, FlushDisplay);
    Telemetry_Event(TELEMETRY_LCD_READY);

    ConnectTouch();
    HomeGuardUi_Init();
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
    BoardPerfInit();
    HomeGuardPerf_Reset(SystemTick_GetMilliseconds());
    HomeGuardPerf_AttachDisplay(display, BoardPerfTimeUs);
    HomeGuardPerf_SetSysmonVisible(display, HOMEGUARD_SYSMON_OVERLAY != 0);
#endif
    HomeGuardUi_SetTouchReady(touchReady);
    HomeGuardUi_SetTestAuthEnabled(HOMEGUARD_ENABLE_TEST_AUTH != 0);
}

void Screen_Update(void)
{
    if (touchReady)
    {
        PollTouch();
    }
    else if (SystemTick_GetMilliseconds() - lastTouchInit >= 1000U)
    {
        ConnectTouch();
        HomeGuardUi_SetTouchReady(touchReady);
    }
    lv_timer_handler();
#if defined(HOMEGUARD_USE_FREERTOS) && HOMEGUARD_PERF_MONITOR
    {
        static uint32_t pages, renders;
        if (pages != g_homeguardPerf.pageSwitchCount)
        {
            pages = g_homeguardPerf.pageSwitchCount;
            Diag_Record(12, g_homeguardPerf.pageSwitchLastUs, g_homeguardPerf.pageSwitchLastBytes);
        }
        if (renders != g_homeguardPerf.renderCount)
        {
            renders = g_homeguardPerf.renderCount;
            Diag_Record(13, g_homeguardPerf.renderMaxUs, g_homeguardPerf.flushCopyMaxUs);
        }
    }
#endif
    switch (HomeGuardUi_TakeAction())
    {
        case HG_ACTION_TEST_AUTH:
            securityAction = SCREEN_SECURITY_TEST_AUTH;
            break;
        case HG_ACTION_CLEAR_ALARM:
            securityAction = SCREEN_SECURITY_CLEAR;
            break;
        case HG_ACTION_IMU_ZERO:
            imuZeroRequested = true;
            break;
        default:
            break;
    }
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR && !defined(HOMEGUARD_BINARY_TELEMETRY)
    {
        char perfBuf[192] = {0};
        if (HomeGuardPerf_PollWindowReport(SystemTick_GetMilliseconds(), perfBuf, sizeof perfBuf))
        {
#ifdef HOMEGUARD_USE_FREERTOS
            Comm_PostPerf(perfBuf);
#else
            printf("%s\r\n", perfBuf);
#endif
        }
    }
#endif
}

void Screen_SetRange(HcSr04Result result, uint32_t distanceMm)
{
    static const HomeGuardRangeStatus map[] = {
        HG_RANGE_PENDING, HG_RANGE_VALID, HG_RANGE_NO_ECHO, HG_RANGE_OUT_OF_RANGE
    };
    HomeGuardUi_SetRange(map[result], distanceMm);
}

void Screen_SetImu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
    HomeGuardImuState view = {0};
    if (sample != NULL && motion != NULL)
    {
        view.online = true;
        view.ready = motion->ready;
        view.stationary = motion->stationary;
        view.needsReference = motion->needsReference;
        view.calibrationPercent = motion->calibrationPercent;
        view.rollTenths = motion->rollTenths;
        view.pitchTenths = motion->pitchTenths;
        view.turnTenths = motion->turnTenths;
        view.ax = sample->ax;
        view.ay = sample->ay;
        view.az = sample->az;
        view.gx = sample->gx;
        view.gy = sample->gy;
        view.gz = sample->gz;
    }
    HomeGuardUi_SetImu(&view);
}

void Screen_SetSecurity(const SecurityStatus *status)
{
    static const HomeGuardDoorState map[] = {
        HG_DOOR_UNKNOWN, HG_DOOR_CLOSED, HG_DOOR_AUTHORIZED, HG_DOOR_FORCED
    };
    HomeGuardSecurityState view;

    view.door = map[status->door];
    view.nearAlarm = status->nearAlarm;
    view.doorAlarm = status->doorAlarm;
    view.authorizationSeconds = status->authorizationSeconds;
    HomeGuardUi_SetSecurity(&view);
}

bool Screen_TakeImuZeroRequest(void)
{
    const bool requested = imuZeroRequested;
    imuZeroRequested = false;
    return requested;
}

ScreenSecurityAction Screen_TakeSecurityAction(void)
{
    const ScreenSecurityAction action = securityAction;
    securityAction = SCREEN_SECURITY_NONE;
    return action;
}

