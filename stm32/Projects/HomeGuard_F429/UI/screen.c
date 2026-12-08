#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "screen.h"
#include "stm32f429i_discovery.h"
#include "stm32f429i_discovery_lcd.h"
#include "telemetry.h"
#include "touch.h"

#define TITLE_COLOR       0x10E4U
#define TILE_IDLE_COLOR   0xD69DU
#define TILE_DOWN_COLOR   0x02B4U
#define TILE_LAST_COLOR   0x0769U
#define HEADER_HEIGHT     46U
#define NAV_X            160U
#define NAV_Y              8U
#define NAV_WIDTH         72U
#define NAV_HEIGHT        30U
#define STATUS_Y          58U
#define HELP_Y            78U
#define RANGE_VALUE_Y      77U
#define RANGE_STATUS_Y    111U
#define SENSOR_DIVIDER_Y  132U
#define IMU_TITLE_Y       143U
#define IMU_STATUS_Y      164U
#define IMU_TILT_Y        182U
#define IMU_TURN_Y        198U
#define ACCEL_LABEL_Y     218U
#define ACCEL_VALUE_Y     233U
#define GYRO_LABEL_Y      251U
#define GYRO_VALUE_Y      266U
#define ZERO_X            120U
#define ZERO_Y            288U
#define ZERO_WIDTH        112U
#define ZERO_HEIGHT        26U
#define SCREEN_HINT_Y     295U
#define SECURITY_MODE_Y    73U
#define SECURITY_RANGE_Y  109U
#define SECURITY_DOOR_Y   128U
#define SECURITY_PIR_Y    147U
#define SECURITY_RFID_Y   166U
#define SECURITY_AUTH_Y   185U
#define SECURITY_IO_Y     204U
#define SECURITY_REASON_Y 223U
#define SECURITY_HINT_Y   249U
#define SECURITY_BUTTON_Y 278U
#define SECURITY_BUTTON_H  34U
#define SECURITY_BUTTON_W 104U
#define TEST_AUTH_X         8U
#define CLEAR_ALARM_X     128U
#define TILE_SIZE         62U
#define TILE_STRIDE       71U
#define TILE_COLUMNS      3U
#define TILE_ROWS         3U
#define GRID_WIDTH        ((TILE_COLUMNS - 1U) * TILE_STRIDE + TILE_SIZE)
#define GRID_HEIGHT       ((TILE_ROWS - 1U) * TILE_STRIDE + TILE_SIZE)
#define GRID_X            ((LCD_PIXEL_WIDTH - GRID_WIDTH) / 2U)
#define GRID_Y            106U
#define NO_TILE           (-1)
#define CAL_LEFT_X        40U
#define CAL_RIGHT_X       199U
#define CAL_TARGET_Y      168U
#define CAL_MIN_SPAN      ((CAL_RIGHT_X - CAL_LEFT_X) / 2U)
#define CAL_MAX_SAMPLES   32U
/* 使用本块屏幕左右校准点的实测值修正横坐标。 */
#define CAL_DEFAULT_LEFT_X  79U
#define CAL_DEFAULT_RIGHT_X 160U

typedef enum
{
    CALIBRATION_OFF,
    CALIBRATION_LEFT,
    CALIBRATION_RIGHT
} CalibrationStep;

typedef enum
{
    IMU_WAITING,
    IMU_RESPONDING,
    IMU_UNAVAILABLE
} ImuStatus;

typedef enum
{
    PAGE_SECURITY,
    PAGE_SENSORS,
    PAGE_TOUCH_TEST,
    PAGE_COUNT
} ScreenPage;

static bool touchReady;
static bool touchPressed;
static bool touchAwaitRelease;
static ScreenPage page;
static SecurityStatus securityStatus;
static ScreenSecurityAction securityAction;
static HcSr04Result rangeResult;
static uint32_t rangeMm;
static ImuStatus imuStatus;
static Mpu6050Sample imuSample;
static ImuMotion imuMotion;
static bool imuZeroRequested;
static uint16_t lastX;
static uint16_t lastY;
static int lastTile;
static int pressedTile;
static uint32_t tapCount;
static bool buttonWasDown;
static bool ignoreCurrentContact;
static CalibrationStep calibrationStep;
static uint16_t firstCalibrationX;
static uint16_t calibratedLeftX;
static uint16_t calibratedRightX;
static uint32_t calibrationSum;
static uint8_t calibrationSamples;

static void DrawText(uint16_t y, const char *text)
{
    LCD_DisplayStringLine(y, (uint8_t *)text);
}

static void DrawButton(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const char *label)
{
    const uint16_t labelWidth = (uint16_t)(strlen(label) * Font8x12.Width);
    uint16_t column = x + (width - labelWidth) / 2U;
    const uint16_t row = y + (height - Font8x12.Height) / 2U;

    LCD_SetTextColor(TILE_DOWN_COLOR);
    LCD_DrawFullRect(x, y, width, height);
    LCD_SetColors(LCD_COLOR_WHITE, TILE_DOWN_COLOR);
    LCD_SetFont(&Font8x12);
    while (*label != '\0')
    {
        LCD_DisplayChar(row, column, (uint8_t)*label++);
        column += Font8x12.Width;
    }
}

static void DrawHeader(bool showNavigation)
{
    static const char *const nextPageLabel[] = {"Sensors", "Touch", "Security"};

    LCD_SetTextColor(TITLE_COLOR);
    LCD_DrawFullRect(0, 0, LCD_PIXEL_WIDTH, HEADER_HEIGHT);
    LCD_SetColors(LCD_COLOR_WHITE, TITLE_COLOR);
    LCD_SetFont(&Font16x24);
    DrawText(11, " HomeGuard");

    if (showNavigation)
    {
        DrawButton(NAV_X, NAV_Y, NAV_WIDTH, NAV_HEIGHT, nextPageLabel[page]);
    }
}

static void ClearContent(void)
{
    LCD_SetTextColor(LCD_COLOR_WHITE);
    LCD_DrawFullRect(0, HEADER_HEIGHT, LCD_PIXEL_WIDTH, LCD_PIXEL_HEIGHT - HEADER_HEIGHT);
}

static void DrawSensorText(uint16_t y, sFONT *font, uint16_t color, const char *text)
{
    LCD_SetFont(font);
    LCD_SetColors(color, LCD_COLOR_WHITE);
    DrawText(y, text);
}

static void DrawRange(void)
{
    char value[16];
    const char *status = " Waiting for echo          ";
    uint16_t color = TITLE_COLOR;

    if (rangeResult == HC_SR04_VALID)
    {
        snprintf(value, sizeof value, " %3lu.%lu cm    ",
                 (unsigned long)(rangeMm / 10U), (unsigned long)(rangeMm % 10U));
        status = " Echo received             ";
    }
    else
    {
        snprintf(value, sizeof value, "  --.- cm    ");
        if (rangeResult == HC_SR04_NO_ECHO || rangeResult == HC_SR04_OUT_OF_RANGE)
        {
            status = (rangeResult == HC_SR04_NO_ECHO) ?
                     " No echo                   " : " Out of range              ";
            color = LCD_COLOR_RED;
        }
    }
    DrawSensorText(RANGE_VALUE_Y, &Font16x24, TITLE_COLOR, value);
    DrawSensorText(RANGE_STATUS_Y, &Font8x12, color, status);
}

static void DrawAxes(uint16_t y, int x, int axisY, int z)
{
    char values[31];

    snprintf(values, sizeof values, " X:%6d Y:%6d Z:%6d", x, axisY, z);
    DrawSensorText(y, &Font8x12, TITLE_COLOR, values);
}

static void FormatAngle(char *value, size_t size, int32_t tenths)
{
    const unsigned long magnitude = (unsigned long)((tenths < 0) ? -tenths : tenths);

    snprintf(value, size, "%c%lu.%lu", (tenths < 0) ? '-' : '+',
             magnitude / 10U, magnitude % 10U);
}

static void DrawImuAngles(void)
{
    char line[31];
    char roll[9];
    char pitch[9];
    char turn[9];

    if (imuStatus == IMU_RESPONDING && imuMotion.ready)
    {
        FormatAngle(roll, sizeof roll, imuMotion.rollTenths);
        FormatAngle(pitch, sizeof pitch, imuMotion.pitchTenths);
        FormatAngle(turn, sizeof turn, imuMotion.turnTenths);
        snprintf(line, sizeof line, " Roll:%7s  Pitch:%7s", roll, pitch);
        DrawSensorText(IMU_TILT_Y, &Font8x12, TITLE_COLOR, line);
        snprintf(line, sizeof line, " Turn rel:%7s deg", turn);
        DrawSensorText(IMU_TURN_Y, &Font8x12, TITLE_COLOR, line);
    }
    else
    {
        DrawSensorText(IMU_TILT_Y, &Font8x12, TITLE_COLOR, " Roll:     --  Pitch:     --");
        DrawSensorText(IMU_TURN_Y, &Font8x12, TITLE_COLOR, " Turn rel:     -- deg");
    }
}

static void DrawImu(void)
{
    const char *placeholder = " X:    -- Y:    -- Z:    --";
    char status[31];

    DrawImuAngles();
    switch (imuStatus)
    {
        case IMU_RESPONDING:
            if (imuMotion.ready)
            {
                snprintf(status, sizeof status, " Ready / %-6s  I2C 0x68 ",
                         imuMotion.stationary ? "still" : "moving");
            }
            else if (imuMotion.needsReference)
            {
                snprintf(status, sizeof status, " Close door, confirm below");
            }
            else
            {
                snprintf(status, sizeof status, " Keep still: %3u%%         ",
                         (unsigned int)imuMotion.calibrationPercent);
            }
            DrawSensorText(IMU_STATUS_Y, &Font8x12, TITLE_COLOR, status);
            DrawAxes(ACCEL_VALUE_Y, imuSample.ax, imuSample.ay, imuSample.az);
            DrawAxes(GYRO_VALUE_Y, imuSample.gx, imuSample.gy, imuSample.gz);
            return;
        case IMU_UNAVAILABLE:
            DrawSensorText(IMU_STATUS_Y, &Font8x12, LCD_COLOR_RED, " No response  I2C 0x68   ");
            break;
        default:
            DrawSensorText(IMU_STATUS_Y, &Font8x12, TITLE_COLOR, " Waiting for MPU6050      ");
            break;
    }
    DrawSensorText(ACCEL_VALUE_Y, &Font8x12, TITLE_COLOR, placeholder);
    DrawSensorText(GYRO_VALUE_Y, &Font8x12, TITLE_COLOR, placeholder);
}

static void DrawSecurityLine(uint16_t y, uint16_t color, const char *text)
{
    char line[31];

    /* 填充整行，清掉上一条比当前文字更长的状态。 */
    snprintf(line, sizeof line, " %-29.29s", text);
    DrawSensorText(y, &Font8x12, color, line);
}

static void DrawSecurityRange(void)
{
    char line[30];

    switch (rangeResult)
    {
        case HC_SR04_VALID:
            snprintf(line, sizeof line, "Distance: %lu.%lu cm",
                     (unsigned long)(rangeMm / 10U), (unsigned long)(rangeMm % 10U));
            DrawSecurityLine(SECURITY_RANGE_Y, TITLE_COLOR, line);
            break;
        case HC_SR04_NO_ECHO:
            DrawSecurityLine(SECURITY_RANGE_Y, LCD_COLOR_RED, "Distance: No echo");
            break;
        case HC_SR04_OUT_OF_RANGE:
            DrawSecurityLine(SECURITY_RANGE_Y, LCD_COLOR_RED, "Distance: Out of range");
            break;
        default:
            DrawSecurityLine(SECURITY_RANGE_Y, TITLE_COLOR, "Distance: Waiting for echo");
            break;
    }
}

static void DrawSecurityState(void)
{
    const bool redLed = securityStatus.nearAlarm || securityStatus.doorAlarm;
    const char *const doorLabel[] = {
        "Door: Waiting for reference", "Door: Closed", "Door: Authorized open", "Door: Forced open"
    };
    const char *reason = "Alarm: None";
    const char *hint = "B1: Calibrate touch";
    char line[30];

    DrawSensorText(SECURITY_MODE_Y, &Font16x24, redLed ? LCD_COLOR_RED : TITLE_COLOR,
                   redLed ? " ALERT        " : " STANDBY      ");
    DrawSecurityLine(SECURITY_DOOR_Y, securityStatus.door == SECURITY_DOOR_FORCED ?
                     LCD_COLOR_RED : TITLE_COLOR, doorLabel[securityStatus.door]);

    if (securityStatus.authorizationSeconds != 0U)
    {
        snprintf(line, sizeof line, "Test auth: %u s", (unsigned int)securityStatus.authorizationSeconds);
    }
    else
    {
        snprintf(line, sizeof line, "Test auth: %s", HOMEGUARD_ENABLE_TEST_AUTH ? "--" : "Disabled");
    }
    DrawSecurityLine(SECURITY_AUTH_Y, TITLE_COLOR, line);

    snprintf(line, sizeof line, "Red: %s   Buzzer: %s",
             redLed ? "ON" : "OFF", securityStatus.doorAlarm ? "ON" : "OFF");
    DrawSecurityLine(SECURITY_IO_Y, redLed ? LCD_COLOR_RED : TITLE_COLOR, line);

    if (securityStatus.doorAlarm)
    {
        reason = "Alarm: Forced door (latched)";
        hint = securityStatus.door == SECURITY_DOOR_CLOSED ? "Tap Clear after closing" : "Close door before clearing";
    }
    else if (securityStatus.nearAlarm)
    {
        reason = "Alarm: Distance <= 30 cm";
    }
    DrawSecurityLine(SECURITY_REASON_Y, redLed ? LCD_COLOR_RED : TITLE_COLOR, reason);
    DrawSecurityLine(SECURITY_HINT_Y, touchReady ? TITLE_COLOR : LCD_COLOR_RED,
                     touchReady ? hint : "Touch unavailable");
}

static void DrawSecurityView(void)
{
    DrawHeader(touchReady);
    ClearContent();
    DrawSensorText(STATUS_Y, &Font12x12, TITLE_COLOR, " Security status");
    DrawSecurityRange();
    DrawSecurityLine(SECURITY_PIR_Y, TITLE_COLOR, "PIR: Pending integration");
    DrawSecurityLine(SECURITY_RFID_Y, TITLE_COLOR, "RFID: Pending integration");
    DrawSecurityState();
    if (touchReady)
    {
#if HOMEGUARD_ENABLE_TEST_AUTH
        DrawButton(TEST_AUTH_X, SECURITY_BUTTON_Y, SECURITY_BUTTON_W, SECURITY_BUTTON_H, "Test Auth");
#endif
        DrawButton(CLEAR_ALARM_X, SECURITY_BUTTON_Y, SECURITY_BUTTON_W, SECURITY_BUTTON_H, "Clear");
    }
}

static void DrawSensorView(void)
{
    DrawHeader(touchReady);
    ClearContent();
    DrawSensorText(STATUS_Y, &Font12x12, TITLE_COLOR, " HC-SR04 distance");
    DrawRange();
    LCD_SetTextColor(LCD_COLOR_GREY);
    LCD_DrawLine(12, SENSOR_DIVIDER_Y, LCD_PIXEL_WIDTH - 24U, LCD_DIR_HORIZONTAL);
    DrawSensorText(IMU_TITLE_Y, &Font12x12, TITLE_COLOR, " MPU6050");
    DrawSensorText(ACCEL_LABEL_Y, &Font12x12, TITLE_COLOR, " Accel (raw)");
    DrawSensorText(GYRO_LABEL_Y, &Font12x12, TITLE_COLOR, " Gyro (raw)");
    DrawImu();
    if (touchReady)
    {
        DrawButton(ZERO_X, ZERO_Y, ZERO_WIDTH, ZERO_HEIGHT, "Closed? Zero");
    }
    else
    {
        DrawSensorText(SCREEN_HINT_Y, &Font8x12, LCD_COLOR_RED, " Touch unavailable");
    }
}

void Screen_SetRange(HcSr04Result result, uint32_t distanceMm)
{
    if (result == rangeResult && (result != HC_SR04_VALID || distanceMm == rangeMm))
    {
        return;
    }
    rangeResult = result;
    rangeMm = distanceMm;
    if (calibrationStep == CALIBRATION_OFF)
    {
        if (page == PAGE_SECURITY)
        {
            DrawSecurityRange();
        }
        else if (page == PAGE_SENSORS)
        {
            DrawRange();
        }
    }
}

void Screen_SetImu(const Mpu6050Sample *sample, const ImuMotion *motion)
{
    if (sample != NULL && motion != NULL)
    {
        imuSample = *sample;
        imuMotion = *motion;
        imuStatus = IMU_RESPONDING;
    }
    else if (imuStatus != IMU_UNAVAILABLE)
    {
        imuStatus = IMU_UNAVAILABLE;
    }
    else
    {
        return;
    }
    if (page == PAGE_SENSORS && calibrationStep == CALIBRATION_OFF)
    {
        DrawImu();
    }
}

void Screen_SetSecurity(const SecurityStatus *status)
{
    if (status->door == securityStatus.door && status->nearAlarm == securityStatus.nearAlarm &&
        status->doorAlarm == securityStatus.doorAlarm &&
        status->authorizationSeconds == securityStatus.authorizationSeconds)
    {
        return;
    }

    securityStatus = *status;
    if (page == PAGE_SECURITY && calibrationStep == CALIBRATION_OFF)
    {
        DrawSecurityState();
    }
}

ScreenSecurityAction Screen_TakeSecurityAction(void)
{
    const ScreenSecurityAction action = securityAction;

    securityAction = SCREEN_SECURITY_NONE;
    return action;
}

bool Screen_TakeImuZeroRequest(void)
{
    const bool requested = imuZeroRequested;

    imuZeroRequested = false;
    return requested;
}

static void DrawTile(unsigned int tile, uint16_t fill, uint16_t text)
{
    uint16_t x = GRID_X + (tile % TILE_COLUMNS) * TILE_STRIDE;
    uint16_t y = GRID_Y + (tile / TILE_COLUMNS) * TILE_STRIDE;

    LCD_SetTextColor(fill);
    LCD_DrawFullRect(x, y, TILE_SIZE, TILE_SIZE);
    LCD_SetColors(text, fill);
    LCD_SetFont(&Font16x24);
    LCD_DisplayChar(y + (TILE_SIZE - Font16x24.Height) / 2U,
                    x + (TILE_SIZE - Font16x24.Width) / 2U,
                    (uint8_t)('1' + tile));
}

static int TileAt(uint16_t x, uint16_t y)
{
    if (x < GRID_X || x >= GRID_X + GRID_WIDTH ||
        y < GRID_Y || y >= GRID_Y + GRID_HEIGHT)
    {
        return NO_TILE;
    }

    x -= GRID_X;
    y -= GRID_Y;
    if (x % TILE_STRIDE >= TILE_SIZE || y % TILE_STRIDE >= TILE_SIZE)
    {
        return NO_TILE;
    }

    return (int)((y / TILE_STRIDE) * TILE_COLUMNS + x / TILE_STRIDE);
}

static void DrawTapCount(void)
{
    char text[31];

    snprintf(text, sizeof text, " Key %u   Taps %-10lu", (unsigned int)(lastTile + 1),
             (unsigned long)tapCount);
    LCD_SetFont(&Font8x12);
    LCD_SetColors(LCD_COLOR_BLACK, LCD_COLOR_WHITE);
    DrawText(HELP_Y, text);
}

static void DrawTestView(const char *hint)
{
    unsigned int tile;

    lastTile = NO_TILE;
    pressedTile = NO_TILE;
    tapCount = 0U;
    DrawHeader(true);
    ClearContent();
    LCD_SetColors(LCD_COLOR_BLACK, LCD_COLOR_WHITE);
    LCD_SetFont(&Font12x12);
    DrawText(STATUS_Y, " Touch ready");
    LCD_SetFont(&Font8x12);
    DrawText(HELP_Y, hint);
    for (tile = 0U; tile < TILE_ROWS * TILE_COLUMNS; ++tile)
    {
        DrawTile(tile, TILE_IDLE_COLOR, LCD_COLOR_BLACK);
    }
}

static void DrawCurrentPage(const char *touchHint)
{
    switch (page)
    {
        case PAGE_SENSORS:
            DrawSensorView();
            break;
        case PAGE_TOUCH_TEST:
            DrawTestView(touchHint);
            break;
        default:
            DrawSecurityView();
            break;
    }
}

static void DrawCalibrationTarget(uint16_t x, const char *heading, const char *hint)
{
    DrawHeader(false);
    ClearContent();
    LCD_SetColors(LCD_COLOR_BLACK, LCD_COLOR_WHITE);
    LCD_SetFont(&Font12x12);
    DrawText(STATUS_Y, heading);
    LCD_SetFont(&Font8x12);
    DrawText(HELP_Y, hint);
    LCD_SetTextColor(TILE_DOWN_COLOR);
    LCD_DrawLine(x - 9U, CAL_TARGET_Y, 19U, LCD_DIR_HORIZONTAL);
    LCD_DrawLine(x, CAL_TARGET_Y - 9U, 19U, LCD_DIR_VERTICAL);
}

static void UpdateCalibration(bool pressed, bool coordinateAvailable, uint16_t x)
{
    uint16_t measured;

    if (ignoreCurrentContact)
    {
        ignoreCurrentContact = pressed;
        return;
    }
    if (pressed)
    {
        if (coordinateAvailable && calibrationSamples < CAL_MAX_SAMPLES)
        {
            calibrationSum += x;
            ++calibrationSamples;
        }
        return;
    }
    if (calibrationSamples == 0U)
    {
        return;
    }

    measured = (uint16_t)((calibrationSum + calibrationSamples / 2U) /
                          calibrationSamples);
    calibrationSamples = 0U;
    calibrationSum = 0U;
    if (calibrationStep == CALIBRATION_LEFT)
    {
        firstCalibrationX = measured;
        calibrationStep = CALIBRATION_RIGHT;
        DrawCalibrationTarget(CAL_RIGHT_X, " X cal 2/2: Right", " Tap the cross and lift");
    }
    else if (measured < firstCalibrationX + CAL_MIN_SPAN)
    {
        calibrationStep = CALIBRATION_LEFT;
        DrawCalibrationTarget(CAL_LEFT_X, " X cal 1/2: Left", " Points too close. Try again");
    }
    else
    {
        calibratedLeftX = firstCalibrationX;
        calibratedRightX = measured;
        calibrationStep = CALIBRATION_OFF;
        DrawCurrentPage(" Calibrated. Tap a square");
        if (page == PAGE_SENSORS)
        {
            DrawSensorText(SCREEN_HINT_Y, &Font8x12, TITLE_COLOR, " X calibrated");
        }
        Telemetry_TouchCalibration(calibratedLeftX, calibratedRightX, true);
    }
}

static uint16_t MapTouchX(uint16_t measured)
{
    int32_t x = measured;

    if (calibratedRightX > calibratedLeftX)
    {
        x = (int32_t)CAL_LEFT_X +
            ((x - calibratedLeftX) * (int32_t)(CAL_RIGHT_X - CAL_LEFT_X)) /
            (calibratedRightX - calibratedLeftX);
    }
    if (x < 0)
    {
        return 0U;
    }
    return (x < LCD_PIXEL_WIDTH) ? (uint16_t)x : LCD_PIXEL_WIDTH - 1U;
}

void Screen_Init(void)
{
    LCD_Init();
    LCD_LayerInit();
    LCD_SetLayer(LCD_BACKGROUND_LAYER);
    LTDC_LayerCmd(LTDC_Layer2, DISABLE);
    LTDC_ReloadConfig(LTDC_IMReload);
    LCD_Clear(LCD_COLOR_WHITE);

    page = PAGE_SECURITY;
    memset(&securityStatus, 0, sizeof securityStatus);
    securityAction = SCREEN_SECURITY_NONE;
    rangeResult = HC_SR04_PENDING;
    imuStatus = IMU_WAITING;
    imuZeroRequested = false;
    DrawHeader(false);
    DrawSensorText(STATUS_Y, &Font12x12, TITLE_COLOR, " Starting display");
    LTDC_Cmd(ENABLE);
    Telemetry_Event(TELEMETRY_LCD_READY);

    touchReady = Touch_Init();
    touchPressed = false;
    touchAwaitRelease = false;
    buttonWasDown = false;
    calibrationStep = CALIBRATION_OFF;
    calibratedLeftX = CAL_DEFAULT_LEFT_X;
    calibratedRightX = CAL_DEFAULT_RIGHT_X;

    if (touchReady)
    {
        STM_EVAL_PBInit(BUTTON_USER, BUTTON_MODE_GPIO);
        Telemetry_Event(TELEMETRY_TOUCH_READY);
        Telemetry_TouchCalibration(calibratedLeftX, calibratedRightX, false);
    }
    else
    {
        Telemetry_Event(TELEMETRY_TOUCH_FAILED);
    }
    DrawSecurityView();
}

static bool InButton(uint16_t x, uint16_t y, uint16_t left, uint16_t top, uint16_t width, uint16_t height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}

void Screen_Update(void)
{
    TouchSample sample;
    bool pressed;
    bool buttonDown;
    uint16_t x;
    uint16_t y;
    char coordinates[20];

    if (!touchReady)
    {
        return;
    }

    buttonDown = STM_EVAL_PBGetState(BUTTON_USER) != 0U;
    if (buttonDown && !buttonWasDown && calibrationStep == CALIBRATION_OFF)
    {
        calibrationStep = CALIBRATION_LEFT;
        ignoreCurrentContact = touchPressed;
        calibrationSum = 0U;
        calibrationSamples = 0U;
        DrawCalibrationTarget(CAL_LEFT_X, " X cal 1/2: Left", " Tap the cross and lift");
    }
    buttonWasDown = buttonDown;

    if (!Touch_Read(touchPressed || touchAwaitRelease, &sample))
    {
        touchAwaitRelease = true;
        touchPressed = false;
        calibrationSum = 0U;
        calibrationSamples = 0U;
        if (pressedTile != NO_TILE)
        {
            if (calibrationStep == CALIBRATION_OFF && page == PAGE_TOUCH_TEST)
            {
                DrawTile((unsigned int)pressedTile, TILE_LAST_COLOR, LCD_COLOR_BLACK);
                DrawText(STATUS_Y, " Touch ready ");
            }
            pressedTile = NO_TILE;
        }
        return;
    }
    if (touchAwaitRelease)
    {
        touchAwaitRelease = sample.pressed;
        ignoreCurrentContact = sample.pressed;
        return;
    }

    pressed = sample.pressed;
    if (calibrationStep != CALIBRATION_OFF)
    {
        UpdateCalibration(pressed, sample.hasCoordinate, sample.x);
        touchPressed = pressed;
        return;
    }
    if (pressed && !sample.hasCoordinate)
    {
        return;
    }

    /* 边缘坐标可能等于屏幕宽高，需要限制在有效像素范围内。 */
    x = MapTouchX(sample.x);
    y = (sample.y < LCD_PIXEL_HEIGHT) ? sample.y : LCD_PIXEL_HEIGHT - 1U;
    if (pressed && !touchPressed && InButton(x, y, NAV_X, NAV_Y, NAV_WIDTH, NAV_HEIGHT))
    {
        page = (ScreenPage)(((unsigned int)page + 1U) % PAGE_COUNT);
        touchPressed = true;
        DrawCurrentPage(" Tap a square. B1: Calibrate X");
        return;
    }
    if (page != PAGE_TOUCH_TEST)
    {
        if (pressed && !touchPressed)
        {
            if (page == PAGE_SENSORS && imuStatus == IMU_RESPONDING &&
                (imuMotion.ready || imuMotion.needsReference) &&
                InButton(x, y, ZERO_X, ZERO_Y, ZERO_WIDTH, ZERO_HEIGHT))
            {
                imuZeroRequested = true;
            }
            else if (page == PAGE_SECURITY)
            {
#if HOMEGUARD_ENABLE_TEST_AUTH
                if (InButton(x, y, TEST_AUTH_X, SECURITY_BUTTON_Y, SECURITY_BUTTON_W, SECURITY_BUTTON_H))
                {
                    securityAction = SCREEN_SECURITY_TEST_AUTH;
                }
                else
#endif
                if (InButton(x, y, CLEAR_ALARM_X, SECURITY_BUTTON_Y, SECURITY_BUTTON_W, SECURITY_BUTTON_H))
                {
                    securityAction = SCREEN_SECURITY_CLEAR;
                }
            }
        }
        touchPressed = pressed;
        return;
    }
    if (pressed == touchPressed && (!pressed || (x == lastX && y == lastY)))
    {
        return;
    }

    if (pressed && !touchPressed)
    {
        pressedTile = TileAt(x, y);
        if (pressedTile != NO_TILE)
        {
            DrawTile((unsigned int)pressedTile, TILE_DOWN_COLOR, LCD_COLOR_WHITE);
            if (lastTile != NO_TILE && lastTile != pressedTile)
            {
                DrawTile((unsigned int)lastTile, TILE_IDLE_COLOR, LCD_COLOR_BLACK);
            }
            lastTile = pressedTile;
            ++tapCount;
            DrawTapCount();
        }
    }
    else if (!pressed && pressedTile != NO_TILE)
    {
        DrawTile((unsigned int)pressedTile, TILE_LAST_COLOR, LCD_COLOR_BLACK);
        pressedTile = NO_TILE;
    }

    touchPressed = pressed;
    lastX = x;
    lastY = y;
    LCD_SetFont(&Font12x12);
    LCD_SetColors(LCD_COLOR_BLACK, LCD_COLOR_WHITE);
    if (pressed)
    {
        snprintf(coordinates, sizeof coordinates, " X:%03u  Y:%03u",
                 (unsigned int)x, (unsigned int)y);
        DrawText(STATUS_Y, coordinates);
    }
    else
    {
        DrawText(STATUS_Y, " Touch ready ");
    }
}
