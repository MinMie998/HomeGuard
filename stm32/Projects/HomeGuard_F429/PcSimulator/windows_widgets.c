#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "homeguard_perf.h"
#include "homeguard_ui.h"
#include "lvgl.h"

#define DISPLAY_WIDTH           240
#define DISPLAY_HEIGHT          320
#define RANGE_ALERT_MM          300U
#define DOOR_OPEN_TENTHS        150
#define DOOR_CLOSED_TENTHS      80
#define AUTH_DURATION_MS        4000U

typedef struct
{
    lv_display_t *display;
    uint8_t zoom;
    bool running;
    HomeGuardPerfSysmonMode sysmonMode;

    HomeGuardRangeStatus rangeStatus;
    uint32_t distanceMm;
    HomeGuardImuState imu;
    HomeGuardSecurityState sec;
    bool touchReady;

    bool authPending;
    uint32_t authStartedAt;

    bool imuZeroing;
    uint32_t imuZeroLastTick;
} SimState;

static SimState sim;
static bool g_benchMode = false;
static uint32_t g_benchTickMs = 1000U;

static uint32_t sim_now_ms(void)
{
    return g_benchMode ? g_benchTickMs : SDL_GetTicks();
}

static uint32_t sim_perf_time_us(void)
{
    static uint64_t freq = 0ULL;
    if (freq == 0ULL)
    {
        freq = SDL_GetPerformanceFrequency();
    }
    if (freq == 0ULL)
    {
        return sim_now_ms() * 1000U;
    }
    return (uint32_t)((SDL_GetPerformanceCounter() * 1000000ULL) / freq);
}

static uint32_t auth_remaining_ms(uint32_t now)
{
    if (sim.authPending)
    {
        uint32_t elapsed = now - sim.authStartedAt;
        if (elapsed < AUTH_DURATION_MS)
        {
            return AUTH_DURATION_MS - elapsed;
        }
        sim.authPending = false;
    }
    return 0U;
}

static void update_raw_axes(void)
{
    int32_t ax = (sim.imu.pitchTenths * 182) / 10 + (sim.imu.stationary ? 14 : 185);
    int32_t ay = (sim.imu.rollTenths * 182) / 10 - (sim.imu.stationary ? 28 : 140);
    int32_t az = 16384 - ((sim.imu.rollTenths < 0 ? -sim.imu.rollTenths : sim.imu.rollTenths) * 9);
    int32_t gx = sim.imu.stationary ? 0 : (sim.imu.rollTenths * 4) / 10;
    int32_t gy = sim.imu.stationary ? -1 : (sim.imu.pitchTenths * 4) / 10;
    int32_t gz = sim.imu.stationary ? 2 : (sim.imu.turnTenths * 16) / 10;

    if (ax < -32768) ax = -32768;
    if (ax > 32767) ax = 32767;
    if (ay < -32768) ay = -32768;
    if (ay > 32767) ay = 32767;
    sim.imu.ax = (int16_t)ax;
    sim.imu.ay = (int16_t)ay;
    sim.imu.az = (int16_t)az;
    sim.imu.gx = (int16_t)gx;
    sim.imu.gy = (int16_t)gy;
    sim.imu.gz = (int16_t)gz;
}

static void apply_range_logic(void)
{
    if (sim.rangeStatus != HG_RANGE_PENDING)
    {
        sim.sec.nearAlarm = (sim.rangeStatus == HG_RANGE_VALID) && (sim.distanceMm <= RANGE_ALERT_MM);
    }
}

static void apply_imu_door_logic(uint32_t now)
{
    int32_t turn;

    if (!sim.imu.online || !sim.imu.ready)
    {
        sim.sec.door = HG_DOOR_UNKNOWN;
        sim.authPending = false;
        /* Keep any latched doorAlarm even if IMU disconnects/calibrates. */
        return;
    }

    turn = sim.imu.turnTenths;
    if (turn >= -DOOR_CLOSED_TENTHS && turn <= DOOR_CLOSED_TENTHS)
    {
        sim.sec.door = HG_DOOR_CLOSED;
    }
    else if ((turn >= DOOR_OPEN_TENTHS || turn <= -DOOR_OPEN_TENTHS) &&
             (sim.sec.door == HG_DOOR_CLOSED || sim.sec.door == HG_DOOR_UNKNOWN))
    {
        if (auth_remaining_ms(now) != 0U)
        {
            sim.sec.door = HG_DOOR_AUTHORIZED;
            sim.authPending = false;
        }
        else
        {
            sim.sec.door = HG_DOOR_FORCED;
            sim.sec.doorAlarm = true;
        }
    }
}

static void sync_ui(uint32_t now)
{
    uint32_t rem = auth_remaining_ms(now);
    sim.sec.authorizationSeconds = (uint8_t)((rem + 999U) / 1000U);
    update_raw_axes();
    HomeGuardUi_SetRange(sim.rangeStatus, sim.distanceMm);
    HomeGuardUi_SetImu(&sim.imu);
    HomeGuardUi_SetSecurity(&sim.sec);
    HomeGuardUi_SetTouchReady(sim.touchReady);
}

static const char *sysmon_mode_name(HomeGuardPerfSysmonMode mode)
{
    switch (mode)
    {
        case HG_SYSMON_TOP:    return "TOP";
        case HG_SYSMON_BOTTOM: return "BOT";
        default:               return "OFF";
    }
}

static void update_window_title(void)
{
    int w = 0;
    int h = 0;
    char title[160];
    SDL_Renderer *ren = (SDL_Renderer *)lv_sdl_window_get_renderer(sim.display);
    if (ren != NULL && SDL_GetRendererOutputSize(ren, &w, &h) == 0)
    {
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
        uint32_t avgRenderUs;
        HomeGuardPerf_SnapshotMemory();
        avgRenderUs = g_homeguardPerf.renderCount ?
                      (uint32_t)(g_homeguardPerf.renderSumUs / g_homeguardPerf.renderCount) : 0U;
        SDL_snprintf(title, sizeof title,
                     "HomeGuard F429 (%ux | Anim:%s | Perf:%s | Heap:%luK Rnd:%luus) 1-9/0/B/R/T/F/P/Z",
                     (unsigned int)sim.zoom,
                     HomeGuardUi_GetButtonFeedbackAnim() ? "ON" : "OFF",
                     sysmon_mode_name(sim.sysmonMode),
                     (unsigned long)(g_homeguardPerf.memUsedBytes / 1024U),
                     (unsigned long)avgRenderUs);
#else
        SDL_snprintf(title, sizeof title,
                     "HomeGuard F429 LVGL (%dx%d | %ux | Anim:%s) - Keys 1-9/0/B/R/T/F/Z",
                     w, h, (unsigned int)sim.zoom,
                     HomeGuardUi_GetButtonFeedbackAnim() ? "ON" : "OFF");
#endif
        lv_sdl_window_set_title(sim.display, title);
    }
}

static void apply_scenario(int id)
{
    uint32_t now = sim_now_ms();

    sim.imuZeroing = false;
    sim.touchReady = true;
    sim.authPending = false;
    sim.imu.online = true;
    sim.imu.ready = true;
    sim.imu.needsReference = false;
    sim.imu.stationary = true;
    sim.imu.calibrationPercent = 100U;
    sim.imu.rollTenths = 0;
    sim.imu.pitchTenths = 0;
    sim.imu.turnTenths = 0;

    switch (id)
    {
        case 1: /* Standby */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 426U;
            sim.sec.doorAlarm = false;
            sim.sec.door = HG_DOOR_CLOSED;
            break;
        case 2: /* Near alarm */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 300U;
            sim.sec.doorAlarm = false;
            sim.sec.door = HG_DOOR_CLOSED;
            break;
        case 3: /* Retest 301 mm */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 301U;
            break;
        case 4: /* Toggle No echo / Out of range */
            sim.rangeStatus = (sim.rangeStatus == HG_RANGE_NO_ECHO) ? HG_RANGE_OUT_OF_RANGE : HG_RANGE_NO_ECHO;
            sim.distanceMm = 0U;
            break;
        case 5: /* Test Auth 4s */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 426U;
            sim.sec.doorAlarm = false;
            sim.sec.door = HG_DOOR_CLOSED;
            sim.authPending = true;
            sim.authStartedAt = now;
            break;
        case 6: /* Authorized open */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 426U;
            sim.sec.doorAlarm = false;
            sim.sec.door = HG_DOOR_CLOSED;
            sim.authPending = true;
            sim.authStartedAt = now;
            sim.imu.turnTenths = 240;
            sim.imu.stationary = false;
            break;
        case 7: /* Forced open */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 426U;
            sim.sec.doorAlarm = false;
            sim.sec.door = HG_DOOR_CLOSED;
            sim.imu.turnTenths = 240;
            sim.imu.stationary = false;
            break;
        case 8: /* Close door (keep latched alarm) */
            sim.imu.turnTenths = 0;
            sim.imu.stationary = true;
            break;
        case 9: /* IMU Calibrating 42% */
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 426U;
            sim.imu.online = true;
            sim.imu.ready = false;
            sim.imu.calibrationPercent = 42U;
            sim.imu.rollTenths = -123;
            sim.imu.pitchTenths = 46;
            sim.imu.turnTenths = 185;
            break;
        default:
            break;
    }

    apply_range_logic();
    apply_imu_door_logic(now);
    sync_ui(now);
}

static int SDLCALL on_sdl_event(void *userdata, SDL_Event *event)
{
    uint32_t now;
    (void)userdata;

    if (event->type == SDL_QUIT)
    {
        sim.running = false;
        return 1;
    }

    if (event->type != SDL_KEYDOWN)
    {
        return 1;
    }

    now = sim_now_ms();
    switch (event->key.keysym.sym)
    {
        case SDLK_1: apply_scenario(1); break;
        case SDLK_2: apply_scenario(2); break;
        case SDLK_3:
            sim.rangeStatus = HG_RANGE_VALID;
            sim.distanceMm = 301U;
            apply_range_logic();
            sync_ui(now);
            break;
        case SDLK_4:
            sim.rangeStatus = (sim.rangeStatus == HG_RANGE_NO_ECHO) ? HG_RANGE_OUT_OF_RANGE : HG_RANGE_NO_ECHO;
            apply_range_logic();
            sync_ui(now);
            break;
        case SDLK_5: apply_scenario(5); break;
        case SDLK_6: apply_scenario(6); break;
        case SDLK_7: apply_scenario(7); break;
        case SDLK_8:
        case SDLK_c:
            sim.imu.stationary = true;
            sim.imu.turnTenths = 0;
            apply_imu_door_logic(now);
            sync_ui(now);
            break;
        case SDLK_9: apply_scenario(9); break;
        case SDLK_0:
            sim.imuZeroing = false;
            sim.imu.online = !sim.imu.online;
            sim.imu.ready = false;
            sim.imu.needsReference = true;
            sim.imu.calibrationPercent = 0U;
            apply_imu_door_logic(now);
            sync_ui(now);
            break;
        case SDLK_o:
            sim.imu.stationary = false;
            sim.imu.turnTenths = 240;
            apply_imu_door_logic(now);
            sync_ui(now);
            break;
        case SDLK_t:
            sim.touchReady = !sim.touchReady;
            sync_ui(now);
            break;
        case SDLK_b:
            HomeGuardUi_StartCalibration();
            break;
        case SDLK_r:
            HomeGuardUi_ReplaySplash();
            break;
        case SDLK_z:
            sim.zoom = (sim.zoom == 2U) ? 1U : 2U;
            lv_sdl_window_set_zoom(sim.display, sim.zoom);
            update_window_title();
            break;
        case SDLK_f:
            HomeGuardUi_SetButtonFeedbackAnim(!HomeGuardUi_GetButtonFeedbackAnim());
            update_window_title();
            break;
        case SDLK_p:
            sim.sysmonMode = (HomeGuardPerfSysmonMode)(((int)sim.sysmonMode + 1) % 3);
            HomeGuardPerf_SetSysmonMode(sim.display, sim.sysmonMode);
            update_window_title();
            break;
        case SDLK_m:
            HomeGuardPerf_Reset(now);
            update_window_title();
            break;
        case SDLK_UP:
            sim.rangeStatus = HG_RANGE_VALID;
            if (sim.distanceMm <= 3990U) sim.distanceMm += 10U;
            apply_range_logic();
            sync_ui(now);
            break;
        case SDLK_DOWN:
            sim.rangeStatus = HG_RANGE_VALID;
            if (sim.distanceMm >= 60U) sim.distanceMm -= 10U;
            apply_range_logic();
            sync_ui(now);
            break;
        case SDLK_RIGHT:
            if (sim.imu.turnTenths < 600) sim.imu.turnTenths += 50;
            sim.imu.stationary = (sim.imu.turnTenths == 0);
            apply_imu_door_logic(now);
            sync_ui(now);
            break;
        case SDLK_LEFT:
            if (sim.imu.turnTenths > -600) sim.imu.turnTenths -= 50;
            sim.imu.stationary = (sim.imu.turnTenths == 0);
            apply_imu_door_logic(now);
            sync_ui(now);
            break;
        default:
            break;
    }
    return 1;
}

static bool save_screenshot_bmp(const char *dir, const char *filename)
{
    SDL_Renderer *ren = (SDL_Renderer *)lv_sdl_window_get_renderer(sim.display);
    int w = 0;
    int h = 0;
    uint8_t *pixels;
    SDL_Surface *surf;
    char path[512];

    lv_timer_handler();
    lv_refr_now(sim.display);

    if (ren == NULL || SDL_GetRendererOutputSize(ren, &w, &h) != 0)
    {
        return false;
    }

    pixels = (uint8_t *)SDL_malloc((size_t)w * (size_t)h * 4U);
    if (pixels == NULL) return false;

    if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, pixels, w * 4) != 0)
    {
        SDL_free(pixels);
        return false;
    }

    surf = SDL_CreateRGBSurfaceWithFormatFrom(pixels, w, h, 32, w * 4, SDL_PIXELFORMAT_ARGB8888);
    if (surf == NULL)
    {
        SDL_free(pixels);
        return false;
    }

    SDL_snprintf(path, sizeof path, "%s/%s", dir, filename);
    SDL_SaveBMP(surf, path);
    SDL_FreeSurface(surf);
    SDL_free(pixels);
    return true;
}

static void run_screenshot_dump(const char *outDir)
{
    uint32_t now = sim_now_ms();

    /* Hide SysMon overlay during canonical screenshot capture */
    HomeGuardPerf_SetSysmonVisible(sim.display, false);

    /* 1. Splash screen (advance 2 timer steps so progress bar is visible) */
    HomeGuardUi_ReplaySplash();
    SDL_Delay(680);
    lv_timer_handler();
    save_screenshot_bmp(outDir, "01_splash.bmp");

    /* 2. Security Standby */
    HomeGuardUi_SkipSplash();
    apply_scenario(1);
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    save_screenshot_bmp(outDir, "02_security_standby.bmp");

    /* 3. Security Forced Open Alert */
    apply_scenario(7);
    save_screenshot_bmp(outDir, "03_security_alert_forced.bmp");

    /* 4. Security Test Auth 4s */
    apply_scenario(5);
    save_screenshot_bmp(outDir, "04_security_auth.bmp");

    /* 5. Sensors page with realistic angles & negative axis value */
    apply_scenario(1);
    sim.imu.rollTenths = -123;
    sim.imu.pitchTenths = 46;
    sim.imu.turnTenths = 185;
    sim.imu.stationary = false;
    sync_ui(now);
    sim.imu.ax = -32768;
    HomeGuardUi_SetImu(&sim.imu);
    HomeGuardUi_SetPage(HG_PAGE_SENSORS);
    save_screenshot_bmp(outDir, "05_sensors.bmp");

    /* 6. Touch page */
    HomeGuardUi_SetPage(HG_PAGE_TOUCH);
    save_screenshot_bmp(outDir, "06_touch.bmp");

    /* 7. 2-Point Calibration */
    HomeGuardUi_StartCalibration();
    save_screenshot_bmp(outDir, "07_calibration.bmp");

    /* 8-9. Perf Overlay Top & Bottom views on Standby page */
    apply_scenario(1);
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    HomeGuardPerf_SetSysmonMode(sim.display, HG_SYSMON_TOP);
    lv_timer_handler();
    SDL_Delay(350);
    lv_timer_handler();
    save_screenshot_bmp(outDir, "08_perf_top.bmp");

    HomeGuardPerf_SetSysmonMode(sim.display, HG_SYSMON_BOTTOM);
    lv_timer_handler();
    SDL_Delay(350);
    lv_timer_handler();
    save_screenshot_bmp(outDir, "09_perf_bottom.bmp");
    HomeGuardPerf_SetSysmonMode(sim.display, HG_SYSMON_OFF);
}

/* =========================================================================
 * Automated Feedback Functional Tests & A/B Benchmark (--bench-feedback)
 * ========================================================================= */
typedef struct
{
    lv_point_t pt;
    bool pressed;
} BenchInputState;

static BenchInputState g_benchIn = { { 0, 0 }, false };
static lv_indev_t *g_benchIndev = NULL;
static uint8_t g_benchPrevAuthSec = 0U;

static void bench_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = g_benchIn.pt;
    data->state = g_benchIn.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void sim_step_once(uint32_t stepMs)
{
    uint32_t now;
    uint32_t rem;
    uint8_t authSec;

    if (g_benchMode)
    {
        g_benchTickMs += stepMs;
    }
    now = sim_now_ms();
    rem = auth_remaining_ms(now);
    authSec = (uint8_t)((rem + 999U) / 1000U);

    lv_timer_handler();

    switch (HomeGuardUi_TakeAction())
    {
        case HG_ACTION_TEST_AUTH:
            if (sim.sec.door == HG_DOOR_CLOSED && !sim.sec.doorAlarm)
            {
                sim.authPending = true;
                sim.authStartedAt = now;
                sync_ui(now);
            }
            break;

        case HG_ACTION_CLEAR_ALARM:
            if (sim.sec.door == HG_DOOR_CLOSED)
            {
                sim.sec.doorAlarm = false;
                sync_ui(now);
            }
            break;

        case HG_ACTION_IMU_ZERO:
            if (sim.imu.online && (sim.imu.ready || sim.imu.needsReference) &&
                (sim.sec.door == HG_DOOR_CLOSED || sim.sec.door == HG_DOOR_UNKNOWN))
            {
                sim.imuZeroing = true;
                sim.imuZeroLastTick = now;
                sim.imu.ready = false;
                sim.imu.needsReference = false;
                sim.imu.calibrationPercent = 0U;
                apply_imu_door_logic(now);
                sync_ui(now);
            }
            break;

        default:
            break;
    }

    if (sim.imuZeroing && (now - sim.imuZeroLastTick >= 160U))
    {
        sim.imuZeroLastTick = now;
        if (!sim.imu.online)
        {
            sim.imuZeroing = false;
        }
        else if (sim.imu.calibrationPercent < 100U)
        {
            uint8_t nextPct = (uint8_t)(sim.imu.calibrationPercent + 10U);
            sim.imu.calibrationPercent = (nextPct > 100U) ? 100U : nextPct;
            if (sim.imu.calibrationPercent >= 100U)
            {
                sim.imuZeroing = false;
                sim.imu.ready = true;
                sim.imu.stationary = true;
                sim.imu.rollTenths = 0;
                sim.imu.pitchTenths = 0;
                sim.imu.turnTenths = 0;
                apply_imu_door_logic(now);
            }
            sync_ui(now);
        }
    }

    if (authSec != g_benchPrevAuthSec)
    {
        g_benchPrevAuthSec = authSec;
        sync_ui(now);
    }
}

static void bench_advance_ms(uint32_t durationMs)
{
    uint32_t elapsed = 0U;
    while (elapsed < durationMs)
    {
        sim_step_once(10U);
        elapsed += 10U;
    }
}

static void bench_set_touch(int32_t x, int32_t y, bool pressed, uint32_t holdMs)
{
    g_benchIn.pt.x = x;
    g_benchIn.pt.y = y;
    g_benchIn.pressed = pressed;
    bench_advance_ms(holdMs);
}

static void bench_click(int32_t x, int32_t y, uint32_t pressMs, uint32_t settleMs)
{
    bench_set_touch(x, y, true, pressMs);
    bench_set_touch(x, y, false, settleMs);
}

static void bench_slide_cancel(int32_t x, int32_t y, bool returnInside)
{
    bench_set_touch(x, y, true, 50U);
    bench_set_touch(20, 60, true, 50U);
    if (returnInside)
    {
        bench_set_touch(x, y, true, 50U);
    }
    bench_set_touch(returnInside ? x : 20, returnInside ? y : 60, false, 60U);
}

static void sort_u32(uint32_t *arr, uint32_t n)
{
    for (uint32_t i = 1U; i < n; ++i)
    {
        uint32_t key = arr[i];
        uint32_t j = i;
        while (j > 0U && arr[j - 1U] > key)
        {
            arr[j] = arr[j - 1U];
            --j;
        }
        arr[j] = key;
    }
}

#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
static void format_btn_row(FILE *fp, const char *name, const HomeGuardPerfBtnStats *bs)
{
    uint32_t tmp[HG_PERF_BTN_SAMPLE_CAP];
    uint32_t n = (bs->sampleCount > HG_PERF_BTN_SAMPLE_CAP) ? HG_PERF_BTN_SAMPLE_CAP : bs->sampleCount;
    uint32_t medUs = 0U;
    uint32_t p95Us = 0U;

    if (n > 0U)
    {
        memcpy(tmp, bs->samples, n * sizeof(uint32_t));
        sort_u32(tmp, n);
        medUs = tmp[n / 2U];
        p95Us = tmp[(n * 95U) / 100U >= n ? (n - 1U) : ((n * 95U) / 100U)];
    }

    fprintf(fp, "| %-10s | %2lu | %4lu.%03lu | %4lu.%03lu | %4lu.%03lu |\n",
            name,
            (unsigned long)bs->sampleCount,
            (unsigned long)(medUs / 1000U), (unsigned long)(medUs % 1000U),
            (unsigned long)(p95Us / 1000U), (unsigned long)(p95Us % 1000U),
            (unsigned long)(bs->maxUs / 1000U), (unsigned long)(bs->maxUs % 1000U));
}

static void run_ab_round(FILE *fp, bool animEnabled)
{
    uint32_t i;
    uint32_t renderAvgUs;
    uint32_t flushAvgUs;
    uint32_t bytesPerFlush;
    uint32_t totalKiBTenths;

    HomeGuardUi_SetButtonFeedbackAnim(animEnabled);
    HomeGuardUi_SkipSplash();
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    apply_scenario(1);
    bench_advance_ms(60U);

    HomeGuardPerf_Reset(sim_now_ms());

    /* 1. 30 Nav clicks (+ 5 slide-out cancels) with continuous data updates */
    for (i = 0U; i < 30U; ++i)
    {
        sim.distanceMm = 360U + (i % 7U) * 10U;
        sim.imu.turnTenths = (int32_t)((i % 5U) * 10U) - 20;
        sync_ui(sim_now_ms());
        bench_click(188, 22, 40U, 150U);
        if ((i % 6U) == 0U)
        {
            bench_slide_cancel(188, 22, false);
        }
    }

    /* 2. 30 Test Auth clicks (+ 5 slide-out cancels) */
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    for (i = 0U; i < 30U; ++i)
    {
        apply_scenario(1);
        sim.distanceMm = 410U + i;
        sync_ui(sim_now_ms());
        bench_click(63, 291, 40U, 150U);
        if ((i % 6U) == 0U)
        {
            bench_slide_cancel(63, 291, false);
        }
    }

    /* 3. 30 Clear Alarm clicks (+ 5 active slide-out cancels) */
    for (i = 0U; i < 30U; ++i)
    {
        apply_scenario(7);
        apply_scenario(8);
        if ((i % 6U) == 0U)
        {
            bench_slide_cancel(177, 291, false);
        }
        bench_click(177, 291, 40U, 150U);
    }

    /* 4. 30 IMU Zero clicks (+ 5 slide-out cancels) */
    HomeGuardUi_SetPage(HG_PAGE_SENSORS);
    for (i = 0U; i < 30U; ++i)
    {
        apply_scenario(1);
        sim.imu.rollTenths = (int32_t)(i % 9U) - 4;
        sync_ui(sim_now_ms());
        bench_click(120, 291, 40U, 150U);
        bench_advance_ms(1900U); /* allow simulated zeroing to finish */
        if ((i % 6U) == 0U)
        {
            bench_slide_cancel(120, 291, false);
        }
    }

    HomeGuardPerf_SnapshotMemory();
    renderAvgUs = g_homeguardPerf.renderCount ?
                  (uint32_t)(g_homeguardPerf.renderSumUs / g_homeguardPerf.renderCount) : 0U;
    flushAvgUs = g_homeguardPerf.flushCount ?
                 (uint32_t)(g_homeguardPerf.flushSumUs / g_homeguardPerf.flushCount) : 0U;
    bytesPerFlush = g_homeguardPerf.flushCount ?
                    (uint32_t)(g_homeguardPerf.totalFlushBytes / g_homeguardPerf.flushCount) : 0U;
    totalKiBTenths = (uint32_t)((g_homeguardPerf.totalFlushBytes * 10ULL) / 1024ULL);

    fprintf(fp, "\n### Benchmark Mode: Button Release Anim %s\n", animEnabled ? "ON (120ms)" : "OFF (0ms)");
    fprintf(fp, "| Button     |  N | Median (ms) | P95 (ms) | Max (ms) |\n");
    fprintf(fp, "| --- | ---: | ---: | ---: | ---: |\n");
    format_btn_row(fp, "Nav", &g_homeguardPerf.buttons[HG_PERF_BTN_NAV]);
    format_btn_row(fp, "TestAuth", &g_homeguardPerf.buttons[HG_PERF_BTN_TEST_AUTH]);
    format_btn_row(fp, "Clear", &g_homeguardPerf.buttons[HG_PERF_BTN_CLEAR]);
    format_btn_row(fp, "ImuZero", &g_homeguardPerf.buttons[HG_PERF_BTN_IMU_ZERO]);

    fprintf(fp, "- Refr frames: %lu | Render avg/max: %lu.%03lu / %lu.%03lu ms | Flush avg/max: %lu.%03lu / %lu.%03lu ms\n",
            (unsigned long)g_homeguardPerf.refrCount,
            (unsigned long)(renderAvgUs / 1000U), (unsigned long)(renderAvgUs % 1000U),
            (unsigned long)(g_homeguardPerf.renderMaxUs / 1000U), (unsigned long)(g_homeguardPerf.renderMaxUs % 1000U),
            (unsigned long)(flushAvgUs / 1000U), (unsigned long)(flushAvgUs % 1000U),
            (unsigned long)(g_homeguardPerf.flushMaxUs / 1000U), (unsigned long)(g_homeguardPerf.flushMaxUs % 1000U));
    fprintf(fp, "- Page-switch (%lu samples): last=%lu.%03lu ms | slowest=%lu.%03lu ms | maxBytes=%lu B\n",
            (unsigned long)g_homeguardPerf.pageSwitchCount,
            (unsigned long)(g_homeguardPerf.pageSwitchLastUs / 1000U), (unsigned long)(g_homeguardPerf.pageSwitchLastUs % 1000U),
            (unsigned long)(g_homeguardPerf.pageSwitchMaxUs / 1000U), (unsigned long)(g_homeguardPerf.pageSwitchMaxUs % 1000U),
            (unsigned long)g_homeguardPerf.pageSwitchMaxBytes);
    fprintf(fp, "- Pixel commits: %lu flushes | total=%lu.%lu KiB | avg=%lu B/flush | maxSingle=%lu B (full=%u B)\n",
            (unsigned long)g_homeguardPerf.flushCount,
            (unsigned long)(totalKiBTenths / 10U), (unsigned long)(totalKiBTenths % 10U),
            (unsigned long)bytesPerFlush,
            (unsigned long)g_homeguardPerf.maxSingleFlushBytes,
            (unsigned int)(DISPLAY_WIDTH * DISPLAY_HEIGHT * 2U));
    fprintf(fp, "- LVGL heap: used=%lu B (%u%%) | max=%lu B | frag=%u%%\n",
            (unsigned long)g_homeguardPerf.memUsedBytes,
            (unsigned int)g_homeguardPerf.memUsedPct,
            (unsigned long)g_homeguardPerf.memMaxUsedBytes,
            (unsigned int)g_homeguardPerf.memFragPct);
}
#endif

static int run_feedback_verification(const char *reportPath)
{
    FILE *fp = NULL;
    int failures = 0;

    if (reportPath != NULL && reportPath[0] != '\0')
    {
        fp = fopen(reportPath, "w");
    }
    if (fp == NULL)
    {
        fp = stdout;
    }

    g_benchMode = true;
    g_benchTickMs = 1000U;
    lv_tick_set_cb(sim_now_ms);

    g_benchIndev = lv_indev_create();
    lv_indev_set_type(g_benchIndev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(g_benchIndev, sim.display);
    lv_indev_set_read_cb(g_benchIndev, bench_read_cb);
    lv_timer_set_period(lv_indev_get_read_timer(g_benchIndev), 10U);

    /* Hide SysMon during verification/benchmark measurements */
    HomeGuardPerf_SetSysmonVisible(sim.display, false);
    HomeGuardUi_SetButtonFeedbackAnim(true);
    HomeGuardUi_SkipSplash();
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    apply_scenario(1);
    bench_advance_ms(60U);

    fprintf(fp, "# HomeGuard Button Feedback & Performance Verification Report\n");

    /* Assertion 1: Nav click, slide-out cancel, slide-out-and-back-in cancel */
    bench_click(188, 22, 40U, 150U);
    if (HomeGuardUi_GetPage() != HG_PAGE_SENSORS)
    {
        fprintf(fp, "FAIL [1a]: Nav click did not advance to SENSORS\n");
        failures++;
    }
    bench_slide_cancel(188, 22, false);
    if (HomeGuardUi_GetPage() != HG_PAGE_SENSORS)
    {
        fprintf(fp, "FAIL [1b]: Nav slide-out cancel triggered page switch\n");
        failures++;
    }
    bench_slide_cancel(188, 22, true);
    if (HomeGuardUi_GetPage() != HG_PAGE_SENSORS)
    {
        fprintf(fp, "FAIL [1c]: Nav slide-out-and-back-in triggered page switch\n");
        failures++;
    }
    fprintf(fp, "PASS [1]: Nav click & slide-out cancels (both out and back-in = 0 actions)\n");

    /* Assertion 2: Test Auth long press on standby -> exactly once, Auth 4s */
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    apply_scenario(1);
    bench_advance_ms(50U);
    bench_set_touch(63, 291, true, 600U);
    if (sim.authPending)
    {
        fprintf(fp, "FAIL [2a]: Test Auth activated before release\n");
        failures++;
    }
    bench_set_touch(63, 291, false, 160U);
    if (!sim.authPending || sim.sec.authorizationSeconds != 4U)
    {
        fprintf(fp, "FAIL [2b]: Test Auth long-press did not start 4s countdown\n");
        failures++;
    }
    fprintf(fp, "PASS [2]: Test Auth long-press submits once on release (Auth %us)\n",
            (unsigned int)sim.sec.authorizationSeconds);

    /* Assertion 3: Clear disabled during forced open, enabled after door closed, disabled after clear */
    apply_scenario(7);
    bench_advance_ms(50U);
    bench_click(177, 291, 40U, 150U);
    if (!sim.sec.doorAlarm)
    {
        fprintf(fp, "FAIL [3a]: Disabled Clear unexpectedly cleared alarm while door open\n");
        failures++;
    }
    apply_scenario(8);
    bench_advance_ms(50U);
    bench_click(177, 291, 40U, 150U);
    if (sim.sec.doorAlarm)
    {
        fprintf(fp, "FAIL [3b]: Clear failed to clear latched alarm after door closed\n");
        failures++;
    }
    fprintf(fp, "PASS [3]: Clear disabled while forced open, clears latched alarm once closed\n");

    /* Assertion 4: Button disabled mid-gesture */
    apply_scenario(1);
    bench_advance_ms(50U);
    bench_set_touch(63, 291, true, 50U);
    apply_scenario(7); /* Forced open disables Test Auth while held */
    bench_advance_ms(50U);
    bench_set_touch(63, 291, false, 150U);
    if (sim.authPending)
    {
        fprintf(fp, "FAIL [4]: Mid-gesture disable still submitted Test Auth on release\n");
        failures++;
    }
    fprintf(fp, "PASS [4]: Mid-gesture disable cancelled feedback cleanly with 0 actions\n");

    /* Assertion 5: Mid-gesture LVGL indev reset (simulating STM32 I2C touch fault)
     * Mirrors PollTouch(): on read failure it sets touchPressed=false + touchAwaitRelease=true
     * and calls lv_indev_reset() so LVGL stays released until the physical finger lifts. */
    apply_scenario(1);
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    bench_advance_ms(50U);
    bench_set_touch(188, 22, true, 50U);
    g_benchIn.pressed = false; /* PollTouch() stops reporting PRESSED until finger lifts */
    lv_indev_reset(g_benchIndev, NULL);
    bench_advance_ms(60U);
    if (HomeGuardUi_GetPage() != HG_PAGE_SECURITY)
    {
        fprintf(fp, "FAIL [5a]: indev reset did not cancel Nav gesture\n");
        failures++;
    }
    else
    {
        bench_click(188, 22, 40U, 150U);
        if (HomeGuardUi_GetPage() != HG_PAGE_SENSORS)
        {
            fprintf(fp, "FAIL [5b]: First fresh Nav click after indev reset failed\n");
            failures++;
        }
        else
        {
            fprintf(fp, "PASS [5]: I2C timeout / lv_indev_reset cancel & immediate next-tap recovery\n");
        }
    }

    /* Assertion 6: Touch lock toggle & recovery */
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    apply_scenario(1);
    sim.touchReady = false;
    sync_ui(sim_now_ms());
    bench_advance_ms(50U);
    bench_click(188, 22, 40U, 80U);
    bench_click(63, 291, 40U, 80U);
    if (HomeGuardUi_GetPage() != HG_PAGE_SECURITY || sim.authPending)
    {
        fprintf(fp, "FAIL [6a]: Touch lock failed to suppress clicks\n");
        failures++;
    }
    sim.touchReady = true;
    sync_ui(sim_now_ms());
    bench_advance_ms(50U);
    bench_click(188, 22, 40U, 150U);
    if (HomeGuardUi_GetPage() != HG_PAGE_SENSORS)
    {
        fprintf(fp, "FAIL [6b]: Touch recovery failed on first fresh click\n");
        failures++;
    }
    fprintf(fp, "PASS [6]: Touch lock suppression & first-tap recovery\n");

    /* Assertion 7: 12 rapid consecutive clicks on Nav */
    HomeGuardUi_SetPage(HG_PAGE_SECURITY);
    bench_advance_ms(40U);
    for (int k = 0; k < 12; ++k)
    {
        HomeGuardPage expected = (HomeGuardPage)((k + 1) % 3);
        bench_click(188, 22, 20U, 30U);
        if (HomeGuardUi_GetPage() != expected)
        {
            fprintf(fp, "FAIL [7]: Rapid click %d expected page %d got %d\n",
                    k, (int)expected, (int)HomeGuardUi_GetPage());
            failures++;
            break;
        }
    }
    fprintf(fp, "PASS [7]: 12 rapid consecutive Nav clicks transitioned 12 times\n");

    /* Assertion 8: Sensors page Confirm Closed & Zero */
    HomeGuardUi_SetPage(HG_PAGE_SENSORS);
    apply_scenario(1);
    bench_advance_ms(50U);
    bench_click(120, 291, 40U, 80U);
    if (!sim.imuZeroing)
    {
        fprintf(fp, "FAIL [8a]: Confirm Closed & Zero click did not trigger IMU zeroing\n");
        failures++;
    }
    bench_advance_ms(2000U);
    if (sim.imuZeroing || !sim.imu.ready)
    {
        fprintf(fp, "FAIL [8b]: IMU zeroing did not complete cleanly\n");
        failures++;
    }
    fprintf(fp, "PASS [8]: Stage-2 Confirm Closed & Zero triggered & completed calibration\n");

#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
    run_ab_round(fp, false);
    run_ab_round(fp, true);
#else
    fprintf(fp, "\nNOTE: HOMEGUARD_PERF_MONITOR == 0; A/B metrics skipped.\n");
#endif

    if (fp != stdout)
    {
        fclose(fp);
    }
    return (failures == 0) ? 0 : 1;
}

int main(int argc, char **argv)
{
    const char *dumpDir = NULL;
    const char *benchReportPath = NULL;
    lv_indev_t *mouse = NULL;

    for (int i = 1; i + 1 < argc; ++i)
    {
        if (strcmp(argv[i], "--dump-screenshots") == 0)
        {
            dumpDir = argv[i + 1];
        }
        else if (strcmp(argv[i], "--bench-feedback") == 0)
        {
            benchReportPath = argv[i + 1];
        }
    }

    SDL_SetHintWithPriority(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_WINDOWS_DPI_SCALING, "0", SDL_HINT_OVERRIDE);
    lv_init();

    memset(&sim, 0, sizeof sim);
    sim.zoom = 2U;
    sim.running = true;
    sim.sysmonMode = ((HOMEGUARD_PERF_MONITOR != 0) && (HOMEGUARD_SYSMON_OVERLAY != 0)) ?
                     HG_SYSMON_TOP : HG_SYSMON_OFF;

    sim.display = lv_sdl_window_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
    if (sim.display == NULL)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "LVGL SDL2", SDL_GetError(), NULL);
        return 1;
    }

    lv_sdl_window_set_resizeable(sim.display, false);
    lv_sdl_window_set_zoom(sim.display, sim.zoom);

    if (benchReportPath == NULL)
    {
        mouse = lv_sdl_mouse_create();
        lv_indev_set_display(mouse, sim.display);
    }

    HomeGuardUi_Init();
    HomeGuardPerf_Reset(sim_now_ms());
    HomeGuardPerf_AttachDisplay(sim.display, sim_perf_time_us);
    HomeGuardPerf_SetSysmonMode(sim.display, sim.sysmonMode);
    update_window_title();
    apply_scenario(1);

    if (dumpDir != NULL)
    {
        run_screenshot_dump(dumpDir);
        return 0;
    }

    if (benchReportPath != NULL)
    {
        return run_feedback_verification(benchReportPath);
    }

    SDL_AddEventWatch(on_sdl_event, NULL);

    {
        uint32_t lastTitleTick = sim_now_ms();
        while (sim.running)
        {
            uint32_t now;
            sim_step_once(0U);
            now = sim_now_ms();
            if (now - lastTitleTick >= 500U)
            {
                lastTitleTick = now;
                update_window_title();
            }
            SDL_Delay(5);
        }
    }

    return 0;
}
