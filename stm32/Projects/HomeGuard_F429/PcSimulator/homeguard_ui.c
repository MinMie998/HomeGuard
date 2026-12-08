#include "homeguard_ui.h"

#include <stdio.h>
#include <string.h>

#include "homeguard_assets.h"
#include "homeguard_perf.h"
#include "lvgl.h"

/* =========================================================================
 * Modern Smart-Home Glassmorphic Palette ("家庭管家" 深邃蓝磨砂玻璃)
 * ========================================================================= */
#define COL_DEEP_NAVY       lv_color_hex(0x0A1628)
#define COL_GLASS_DARK      lv_color_hex(0x081224)
#define COL_WHITE           lv_color_hex(0xFFFFFF)
#define COL_ICE_TEXT        lv_color_hex(0xDCEBFF)
#define COL_ICE_MUTED       lv_color_hex(0x9BB6D6)
#define COL_ICE_DIM         lv_color_hex(0x8FB2D9)
#define COL_ICE_DIS         lv_color_hex(0x6F87A6)
#define COL_RAW_INK         lv_color_hex(0xE2EEFF)

/* Semantic luminous accents */
#define COL_MINT            lv_color_hex(0x34D399)
#define COL_MINT_BG         lv_color_hex(0x10B981)
#define COL_MINT_BD         lv_color_hex(0x6EE7B7)
#define COL_MINT_TEXT       lv_color_hex(0xA7F3D0)

#define COL_SKY             lv_color_hex(0x38BDF8)
#define COL_SKY_BD          lv_color_hex(0x7DD3FC)
#define COL_SKY_TEXT        lv_color_hex(0xE0F2FE)
#define COL_COBALT          lv_color_hex(0x2563EB)

#define COL_CORAL           lv_color_hex(0xFB7185)
#define COL_CORAL_BG        lv_color_hex(0xF43F5E)
#define COL_CORAL_BD        lv_color_hex(0xFDA4AF)
#define COL_CORAL_TEXT      lv_color_hex(0xFFE4E6)

#define COL_GOLD            lv_color_hex(0xFBBF24)
#define COL_GOLD_BG         lv_color_hex(0xF59E0B)
#define COL_GOLD_BD         lv_color_hex(0xFCD34D)
#define COL_GOLD_TEXT       lv_color_hex(0xFEF3C7)

#define BUTTON_RELEASE_ANIM_MS 120U

typedef enum
{
    TONE_OK = 0,
    TONE_ALERT,
    TONE_AUTH,
    TONE_WARN
} UiTone;

typedef enum
{
    CAL_OFF = 0,
    CAL_LEFT,
    CAL_RIGHT
} CalStep;

typedef struct
{
    lv_color_t bgCol;
    lv_opa_t bgOpa;
    lv_color_t bdCol;
    lv_opa_t bdOpa;
} ButtonPalette;

typedef struct
{
    lv_obj_t *obj;
    HomeGuardPerfBtnId perfId;
    bool enabled;
    bool pressed;
    bool gestureValid;
    uint8_t level;
    ButtonPalette rest;
    ButtonPalette active;
    lv_color_t appliedBg;
    lv_opa_t appliedBgOpa;
    lv_color_t appliedBd;
    lv_opa_t appliedBdOpa;
    bool styleInit;
} ButtonFeedback;

/* =========================================================================
 * UI State & Widget Handles
 * ========================================================================= */
static struct
{
    HomeGuardPage page;
    CalStep calStep;
    bool calError;
    bool touchReady;
    bool testAuthEnabled;
    bool buttonFeedbackAnim;
    bool hasImuReport;
    bool heroDrawn;
    UiTone heroTone;
    HomeGuardRangeStatus rangeStatus;
    uint32_t distanceMm;
    HomeGuardImuState imu;
    HomeGuardSecurityState sec;
    HomeGuardUiAction pendingAction;

    int lastTile;
    uint32_t tapCount;
    bool calibratedOnce;

    /* Floating header */
    lv_obj_t *hdrStatusDot;
    lv_obj_t *hdrDots[3];
    lv_obj_t *hdrPageNum;
    lv_obj_t *btnNav;
    lv_obj_t *btnNavIco;
    lv_obj_t *btnNavLabel;

    /* Page containers */
    lv_obj_t *viewSecurity;
    lv_obj_t *viewSensors;
    lv_obj_t *viewTouch;
    lv_obj_t *viewCalibration;
    lv_obj_t *viewSplash;

    /* Security page */
    lv_obj_t *secHeroCard;
    lv_obj_t *secHeroWord;
    lv_obj_t *secHeroBadge;
    lv_obj_t *secHeroBadgeLbl;
    lv_obj_t *secHeroSub;
    lv_obj_t *secHeroHalo;
    lv_obj_t *secHeroEmblem;

    lv_obj_t *secDistVal;
    lv_obj_t *secDistUnit;
    lv_obj_t *secDistBar;

    lv_obj_t *secDoorState;
    lv_obj_t *secDoorAngle;

    lv_obj_t *secRedCell;
    lv_obj_t *secRedIco;
    lv_obj_t *secRedText;
    lv_obj_t *secRedVal;
    lv_obj_t *secBzrCell;
    lv_obj_t *secBzrIco;
    lv_obj_t *secBzrText;
    lv_obj_t *secBzrVal;

    lv_obj_t *btnTestAuth;
    lv_obj_t *btnTestAuthLbl;
    lv_obj_t *btnClearAlarm;
    lv_obj_t *btnClearAlarmLbl;
    lv_obj_t *secTouchLock;

    /* Sensors page */
    lv_obj_t *senRangeBadge;
    lv_obj_t *senRangeBadgeLbl;
    lv_obj_t *senDistCm;
    lv_obj_t *senDistMm;
    lv_obj_t *senMiniBar;

    lv_obj_t *senImuStatus;
    lv_obj_t *senCalBar;

    lv_obj_t *senTurnCell;
    lv_obj_t *senRollVal;
    lv_obj_t *senPitchVal;
    lv_obj_t *senTurnVal;

    lv_obj_t *rawAccX;
    lv_obj_t *rawAccY;
    lv_obj_t *rawAccZ;
    lv_obj_t *rawGyrX;
    lv_obj_t *rawGyrY;
    lv_obj_t *rawGyrZ;

    lv_obj_t *btnImuZero;
    lv_obj_t *btnImuZeroLbl;
    lv_obj_t *senTouchLock;

    /* Touch page */
    lv_obj_t *touchCoordIco;
    lv_obj_t *touchCoordLbl;
    lv_obj_t *touchStatLbl;
    lv_obj_t *touchTiles[9];
    lv_obj_t *touchTileLbls[9];
    lv_obj_t *touchHintLbl;

    /* Calibration overlay */
    lv_obj_t *calStepTitle;
    lv_obj_t *calStepCoords;
    lv_obj_t *calStepSub;
    lv_obj_t *calTarget;
    lv_obj_t *calRing;
    lv_obj_t *calLineH;
    lv_obj_t *calLineV;

    /* Tactile feedback states */
    ButtonFeedback fbNav;
    ButtonFeedback fbTestAuth;
    ButtonFeedback fbClearAlarm;
    ButtonFeedback fbImuZero;

    /* Boot Splash overlay */
    lv_obj_t *splashBar;
    lv_obj_t *splashStageLbl;
    lv_timer_t *splashTimer;
    uint8_t splashStep;
} ui;

/* =========================================================================
 * Performance Instrumentation (kept outside ui so HomeGuardUi_Init preserves it)
 * ========================================================================= */
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR

HomeGuardPerfStats g_homeguardPerf;

static struct
{
    lv_display_t *attachedDisp;
    HomeGuardPerfTimeUsFn timeUsFn;
    bool windowInit;
    uint32_t refrStartUs;
    uint32_t renderStartUs;
    uint32_t flushStartUs;
    uint32_t renderFlushAccumUs;
    bool renderInProgress;

    bool pressArmed;
    HomeGuardPerfBtnId pressBtnId;
    lv_area_t pressBtnArea;
    uint32_t pressStartUs;

    bool pageSwitchArmed;
    uint32_t pageSwitchStartUs;
    uint32_t pageSwitchBytesAccum;
} perf;

static uint32_t perf_now_us(void)
{
    if (perf.timeUsFn != NULL)
    {
        return perf.timeUsFn();
    }
    return lv_tick_get() * 1000U;
}

static bool areas_intersect(const lv_area_t *a, const lv_area_t *b)
{
    return (a->x1 <= b->x2) && (a->x2 >= b->x1) &&
           (a->y1 <= b->y2) && (a->y2 >= b->y1);
}

static void perf_disp_event_cb(lv_event_t *e)
{
    const lv_event_code_t code = lv_event_get_code(e);
    const uint32_t nowUs = perf_now_us();

    switch (code)
    {
        case LV_EVENT_REFR_START:
            perf.refrStartUs = nowUs;
            break;

        case LV_EVENT_RENDER_START:
            perf.renderInProgress = true;
            perf.renderStartUs = nowUs;
            perf.renderFlushAccumUs = 0U;
            break;

        case LV_EVENT_FLUSH_START:
            perf.flushStartUs = nowUs;
            break;

        case LV_EVENT_FLUSH_FINISH:
        {
            const uint32_t flushUs = nowUs - perf.flushStartUs;
            const lv_area_t *area = (const lv_area_t *)lv_event_get_param(e);
            uint32_t bytes = 0U;

            if (area != NULL)
            {
                const int32_t w = area->x2 - area->x1 + 1;
                const int32_t h = area->y2 - area->y1 + 1;
                if (w > 0 && h > 0)
                {
                    bytes = (uint32_t)w * (uint32_t)h * 2U;
                }
            }

            g_homeguardPerf.flushCount += 1U;
            g_homeguardPerf.totalFlushBytes += bytes;
            if (bytes > g_homeguardPerf.maxSingleFlushBytes)
            {
                g_homeguardPerf.maxSingleFlushBytes = bytes;
            }
            g_homeguardPerf.flushSumUs += flushUs;
            if (flushUs > g_homeguardPerf.flushMaxUs)
            {
                g_homeguardPerf.flushMaxUs = flushUs;
            }
            g_homeguardPerf.windowFlushCount += 1U;
            g_homeguardPerf.windowFlushBytes += bytes;
            g_homeguardPerf.windowFlushUs += flushUs;

            if (perf.renderInProgress)
            {
                perf.renderFlushAccumUs += flushUs;
            }
            if (perf.pageSwitchArmed)
            {
                perf.pageSwitchBytesAccum += bytes;
            }
            if (perf.pressArmed && area != NULL && areas_intersect(area, &perf.pressBtnArea))
            {
                const uint32_t latUs = nowUs - perf.pressStartUs;
                HomeGuardPerfBtnStats *bs = &g_homeguardPerf.buttons[perf.pressBtnId];

                bs->lastUs = latUs;
                bs->sumUs += latUs;
                if (bs->sampleCount == 0U || latUs < bs->minUs)
                {
                    bs->minUs = latUs;
                }
                if (latUs > bs->maxUs)
                {
                    bs->maxUs = latUs;
                }
                bs->samples[bs->sampleWriteIdx] = latUs;
                bs->sampleWriteIdx = (bs->sampleWriteIdx + 1U) % HG_PERF_BTN_SAMPLE_CAP;
                bs->sampleCount += 1U;
                perf.pressArmed = false;
            }
            break;
        }

        case LV_EVENT_RENDER_READY:
        {
            const uint32_t grossUs = nowUs - perf.renderStartUs;
            const uint32_t netUs = (grossUs > perf.renderFlushAccumUs) ?
                                   (grossUs - perf.renderFlushAccumUs) : 0U;
            perf.renderInProgress = false;
            g_homeguardPerf.renderCount += 1U;
            g_homeguardPerf.renderSumUs += netUs;
            if (netUs > g_homeguardPerf.renderMaxUs)
            {
                g_homeguardPerf.renderMaxUs = netUs;
            }
            g_homeguardPerf.windowRenderUs += netUs;
            break;
        }

        case LV_EVENT_REFR_READY:
        {
            const uint32_t frameUs = nowUs - perf.refrStartUs;
            g_homeguardPerf.refrCount += 1U;
            g_homeguardPerf.windowRefrCount += 1U;
            if (frameUs > g_homeguardPerf.frameMaxUs)
            {
                g_homeguardPerf.frameMaxUs = frameUs;
            }
            if (perf.pageSwitchArmed)
            {
                const uint32_t psUs = nowUs - perf.pageSwitchStartUs;
                g_homeguardPerf.pageSwitchCount += 1U;
                g_homeguardPerf.pageSwitchLastUs = psUs;
                if (psUs > g_homeguardPerf.pageSwitchMaxUs)
                {
                    g_homeguardPerf.pageSwitchMaxUs = psUs;
                }
                g_homeguardPerf.pageSwitchLastBytes = perf.pageSwitchBytesAccum;
                if (perf.pageSwitchBytesAccum > g_homeguardPerf.pageSwitchMaxBytes)
                {
                    g_homeguardPerf.pageSwitchMaxBytes = perf.pageSwitchBytesAccum;
                }
                perf.pageSwitchArmed = false;
            }
            break;
        }

        default:
            break;
    }
}

static void perf_style_sysmon_child(lv_obj_t *child, bool isRight, HomeGuardPerfSysmonMode mode)
{
    if (child == NULL) return;
    lv_obj_remove_flag(child, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(child, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_line_space(child, 0, 0);
    lv_obj_set_style_pad_ver(child, 2, 0);
    lv_obj_set_style_pad_hor(child, 4, 0);
    lv_obj_set_style_radius(child, 5, 0);
    lv_obj_set_style_bg_color(child, COL_GLASS_DARK, 0);
    lv_obj_set_style_bg_opa(child, 204, 0);
    lv_obj_set_style_border_width(child, 1, 0);
    lv_obj_set_style_border_color(child, COL_SKY_BD, 0);
    lv_obj_set_style_border_opa(child, 96, 0);
    lv_obj_set_style_text_color(child, COL_ICE_TEXT, 0);

    if (mode == HG_SYSMON_TOP)
    {
        lv_obj_align(child, isRight ? LV_ALIGN_TOP_RIGHT : LV_ALIGN_TOP_LEFT, isRight ? -4 : 4, 46);
    }
    else if (mode == HG_SYSMON_BOTTOM)
    {
        lv_obj_align(child, isRight ? LV_ALIGN_BOTTOM_RIGHT : LV_ALIGN_BOTTOM_LEFT, isRight ? -4 : 4, -2);
    }
}

void HomeGuardPerf_AttachDisplay(lv_display_t *disp, HomeGuardPerfTimeUsFn timeUsFn)
{
    if (disp == NULL) disp = lv_display_get_default();
    perf.timeUsFn = timeUsFn;
    if (disp != NULL)
    {
        lv_obj_t *sysLayer = lv_display_get_layer_sys(disp);
        if (perf.attachedDisp != disp)
        {
            lv_display_add_event_cb(disp, perf_disp_event_cb, LV_EVENT_ALL, NULL);
            perf.attachedDisp = disp;
        }
        if (sysLayer != NULL)
        {
            uint32_t count = lv_obj_get_child_count(sysLayer);
            for (uint32_t i = 0U; i < count; ++i)
            {
                perf_style_sysmon_child(lv_obj_get_child(sysLayer, (int32_t)i), i == 0U, HG_SYSMON_TOP);
            }
        }
    }
}

void HomeGuardPerf_Reset(uint32_t nowMs)
{
    memset(&g_homeguardPerf, 0, sizeof g_homeguardPerf);
    g_homeguardPerf.windowStartMs = nowMs;
    perf.windowInit = true;
    perf.renderInProgress = false;
    perf.pressArmed = false;
    perf.pageSwitchArmed = false;
}

void HomeGuardPerf_SetSysmonMode(lv_display_t *disp, HomeGuardPerfSysmonMode mode)
{
    lv_obj_t *sysLayer;
    uint32_t count;
    uint32_t i;

    if (disp == NULL) disp = lv_display_get_default();
    if (disp == NULL) return;

    sysLayer = lv_display_get_layer_sys(disp);
    if (sysLayer == NULL) return;

    count = lv_obj_get_child_count(sysLayer);
    for (i = 0U; i < count; ++i)
    {
        lv_obj_t *child = lv_obj_get_child(sysLayer, (int32_t)i);
        if (child != NULL)
        {
            perf_style_sysmon_child(child, i == 0U, mode);
            if (mode == HG_SYSMON_OFF)
            {
                lv_obj_add_flag(child, LV_OBJ_FLAG_HIDDEN);
            }
            else
            {
                lv_obj_remove_flag(child, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

void HomeGuardPerf_SetSysmonVisible(lv_display_t *disp, bool visible)
{
    HomeGuardPerf_SetSysmonMode(disp, visible ? HG_SYSMON_TOP : HG_SYSMON_OFF);
}

void HomeGuardPerf_RecordFlushCopy(const lv_area_t *area, uint32_t copyUs)
{
    (void)area;
    g_homeguardPerf.flushCopySumUs += copyUs;
    if (copyUs > g_homeguardPerf.flushCopyMaxUs)
    {
        g_homeguardPerf.flushCopyMaxUs = copyUs;
    }
}

void HomeGuardPerf_RecordImuSample(uint32_t sampleMs)
{
    g_homeguardPerf.imuSampleCount += 1U;
    if (g_homeguardPerf.imuHasPrev)
    {
        const uint32_t dt = sampleMs - g_homeguardPerf.imuLastSampleMs;
        g_homeguardPerf.imuLastIntervalMs = dt;
        if (dt > g_homeguardPerf.imuMaxIntervalMs)
        {
            g_homeguardPerf.imuMaxIntervalMs = dt;
        }
        if (dt > 100U)
        {
            g_homeguardPerf.imuOver100MsCount += 1U;
        }
    }
    g_homeguardPerf.imuLastSampleMs = sampleMs;
    g_homeguardPerf.imuHasPrev = true;
}

void HomeGuardPerf_ResetImuBaseline(void)
{
    g_homeguardPerf.imuHasPrev = false;
}

void HomeGuardPerf_NotifyButtonPressed(HomeGuardPerfBtnId btnId, const lv_area_t *area)
{
    if (btnId >= HG_PERF_BTN_COUNT || area == NULL) return;
    perf.pressArmed = true;
    perf.pressBtnId = btnId;
    perf.pressBtnArea = *area;
    perf.pressStartUs = perf_now_us();
}

void HomeGuardPerf_NotifyButtonCancelled(HomeGuardPerfBtnId btnId)
{
    if (perf.pressArmed && perf.pressBtnId == btnId)
    {
        perf.pressArmed = false;
    }
}

void HomeGuardPerf_NotifyPageSwitchBegin(void)
{
    perf.pageSwitchArmed = true;
    perf.pageSwitchStartUs = perf_now_us();
    perf.pageSwitchBytesAccum = 0U;
}

void HomeGuardPerf_SnapshotMemory(void)
{
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    g_homeguardPerf.memUsedBytes = (uint32_t)(mon.total_size - mon.free_size);
    g_homeguardPerf.memMaxUsedBytes = (uint32_t)mon.max_used;
    g_homeguardPerf.memUsedPct = mon.used_pct;
    g_homeguardPerf.memFragPct = mon.frag_pct;
}

bool HomeGuardPerf_PollWindowReport(uint32_t nowMs, char *buf, size_t bufSize)
{
    uint32_t elapsedMs;
    uint32_t fps;
    uint32_t kbpsTenths;
    uint32_t avgRenderUs;
    uint32_t avgCopyUs;

    if (!perf.windowInit)
    {
        g_homeguardPerf.windowStartMs = nowMs;
        perf.windowInit = true;
        return false;
    }

    elapsedMs = nowMs - g_homeguardPerf.windowStartMs;
    if (elapsedMs < 1000U)
    {
        return false;
    }

    HomeGuardPerf_SnapshotMemory();
    fps = (g_homeguardPerf.windowRefrCount * 1000U + elapsedMs / 2U) / elapsedMs;
    kbpsTenths = (uint32_t)(((uint64_t)g_homeguardPerf.windowFlushBytes * 10000ULL) /
                            ((uint64_t)elapsedMs * 1024ULL));
    avgRenderUs = g_homeguardPerf.renderCount ?
                  (uint32_t)(g_homeguardPerf.renderSumUs / g_homeguardPerf.renderCount) : 0U;
    avgCopyUs = g_homeguardPerf.flushCount ?
                (uint32_t)(g_homeguardPerf.flushCopySumUs / g_homeguardPerf.flushCount) : 0U;

    if (buf != NULL && bufSize > 0U)
    {
        lv_snprintf(buf, (uint32_t)bufSize,
                    "PERF fps=%lu flush=%lu.%luKiB/s maxF=%luus rnd=%lu/%luus cpy=%lu/%luus "
                    "imu=%lu/%lums(>100:%lu) mem=%luB(%u%%,frag=%u%%) nav=%luus auth=%luus clr=%luus zero=%luus",
                    (unsigned long)fps,
                    (unsigned long)(kbpsTenths / 10U), (unsigned long)(kbpsTenths % 10U),
                    (unsigned long)g_homeguardPerf.frameMaxUs,
                    (unsigned long)avgRenderUs, (unsigned long)g_homeguardPerf.renderMaxUs,
                    (unsigned long)avgCopyUs, (unsigned long)g_homeguardPerf.flushCopyMaxUs,
                    (unsigned long)g_homeguardPerf.imuLastIntervalMs, (unsigned long)g_homeguardPerf.imuMaxIntervalMs,
                    (unsigned long)g_homeguardPerf.imuOver100MsCount,
                    (unsigned long)g_homeguardPerf.memUsedBytes,
                    (unsigned int)g_homeguardPerf.memUsedPct,
                    (unsigned int)g_homeguardPerf.memFragPct,
                    (unsigned long)g_homeguardPerf.buttons[HG_PERF_BTN_NAV].lastUs,
                    (unsigned long)g_homeguardPerf.buttons[HG_PERF_BTN_TEST_AUTH].lastUs,
                    (unsigned long)g_homeguardPerf.buttons[HG_PERF_BTN_CLEAR].lastUs,
                    (unsigned long)g_homeguardPerf.buttons[HG_PERF_BTN_IMU_ZERO].lastUs);
    }

    g_homeguardPerf.windowStartMs = nowMs;
    g_homeguardPerf.windowRefrCount = 0U;
    g_homeguardPerf.windowFlushCount = 0U;
    g_homeguardPerf.windowFlushBytes = 0U;
    g_homeguardPerf.windowRenderUs = 0U;
    g_homeguardPerf.windowFlushUs = 0U;
    return true;
}

#endif /* HOMEGUARD_PERF_MONITOR */

/* =========================================================================
 * Glassmorphic Widget Helpers
 * ========================================================================= */
static void strip_obj(lv_obj_t *obj)
{
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_outline_width(obj, 0, 0);
}

static lv_obj_t *create_plain_container(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    strip_obj(obj);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    return obj;
}

static lv_obj_t *create_glass_card(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                                   int32_t radius, lv_color_t bgCol, lv_opa_t bgOpa,
                                   lv_color_t borderCol, lv_opa_t borderOpa)
{
    lv_obj_t *card = lv_obj_create(parent);
    strip_obj(card);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_radius(card, radius, 0);
    lv_obj_set_style_bg_color(card, bgCol, 0);
    lv_obj_set_style_bg_opa(card, bgOpa, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, borderCol, 0);
    lv_obj_set_style_border_opa(card, borderOpa, 0);
    return card;
}

static lv_obj_t *create_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, color, 0);
    lv_label_set_text(lbl, text);
    return lbl;
}

static lv_obj_t *create_a8_icon(lv_obj_t *parent, const lv_image_dsc_t *src, lv_color_t color)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, src);
    lv_obj_set_style_image_recolor(img, color, 0);
    lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    return img;
}

static lv_obj_t *create_touch_lock_banner(lv_obj_t *parent)
{
    lv_obj_t *banner = create_glass_card(parent, 10, 226, 220, 42, 10,
                                         COL_CORAL_BG, 72, COL_CORAL_BD, 140);

    lv_obj_t *dot = lv_obj_create(banner);
    strip_obj(dot);
    lv_obj_set_size(dot, 7, 7);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dot, COL_WHITE, 0);
    lv_obj_set_pos(dot, 46, 17);

    lv_obj_t *lbl = create_label(banner, &lv_font_montserrat_12, COL_WHITE, "Touch unavailable");
    lv_obj_set_pos(lbl, 59, 13);
    lv_obj_add_flag(banner, LV_OBJ_FLAG_HIDDEN);
    return banner;
}

static void format_signed_tenths(char *buf, size_t size, int32_t tenths)
{
    unsigned long mag = (unsigned long)((tenths < 0) ? -tenths : tenths);
    lv_snprintf(buf, (uint32_t)size, "%c%lu.%lu\xC2\xB0",
                (tenths < 0) ? '-' : '+', mag / 10UL, mag % 10UL);
}

/* LVGL 会复制并重绘每次设置的文本。数字或状态相同就保留原控件。 */
static bool set_label_text_if_changed(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) == 0)
    {
        return false;
    }
    lv_label_set_text(label, text);
    return true;
}

static bool can_use_test_auth(void)
{
    return ui.testAuthEnabled && ui.touchReady && ui.sec.door == HG_DOOR_CLOSED && !ui.sec.doorAlarm;
}

static bool can_clear_alarm(void)
{
    return ui.touchReady && ui.sec.doorAlarm && ui.sec.door == HG_DOOR_CLOSED;
}

static bool can_zero_imu(void)
{
    return ui.touchReady && ui.imu.online && (ui.imu.ready || ui.imu.needsReference) &&
           (ui.sec.door == HG_DOOR_CLOSED || ui.sec.door == HG_DOOR_UNKNOWN);
}

/* =========================================================================
 * Tactile Button Feedback Engine (0ms attack + 120ms release ease-out)
 * ========================================================================= */
static ButtonPalette make_palette(lv_color_t bgCol, lv_opa_t bgOpa, lv_color_t bdCol, lv_opa_t bdOpa)
{
    ButtonPalette pal;
    pal.bgCol = bgCol;
    pal.bgOpa = bgOpa;
    pal.bdCol = bdCol;
    pal.bdOpa = bdOpa;
    return pal;
}

static void feedback_apply_style(ButtonFeedback *fb)
{
    uint8_t level;
    lv_color_t bg;
    lv_opa_t bgOpa;
    lv_color_t bd;
    lv_opa_t bdOpa;

    if (fb->obj == NULL) return;

    level = fb->enabled ? fb->level : 0U;
    if (level == 0U)
    {
        bg = fb->rest.bgCol;
        bgOpa = fb->rest.bgOpa;
        bd = fb->rest.bdCol;
        bdOpa = fb->rest.bdOpa;
    }
    else if (level == 255U)
    {
        bg = fb->active.bgCol;
        bgOpa = fb->active.bgOpa;
        bd = fb->active.bdCol;
        bdOpa = fb->active.bdOpa;
    }
    else
    {
        bg = lv_color_mix(fb->active.bgCol, fb->rest.bgCol, level);
        bgOpa = (lv_opa_t)(((uint32_t)fb->rest.bgOpa * (255U - level) +
                            (uint32_t)fb->active.bgOpa * level + 127U) / 255U);
        bd = lv_color_mix(fb->active.bdCol, fb->rest.bdCol, level);
        bdOpa = (lv_opa_t)(((uint32_t)fb->rest.bdOpa * (255U - level) +
                            (uint32_t)fb->active.bdOpa * level + 127U) / 255U);
    }

    if (!fb->styleInit || !lv_color_eq(fb->appliedBg, bg))
    {
        lv_obj_set_style_bg_color(fb->obj, bg, 0);
        fb->appliedBg = bg;
    }
    if (!fb->styleInit || fb->appliedBgOpa != bgOpa)
    {
        lv_obj_set_style_bg_opa(fb->obj, bgOpa, 0);
        fb->appliedBgOpa = bgOpa;
    }
    if (!fb->styleInit || !lv_color_eq(fb->appliedBd, bd))
    {
        lv_obj_set_style_border_color(fb->obj, bd, 0);
        fb->appliedBd = bd;
    }
    if (!fb->styleInit || fb->appliedBdOpa != bdOpa)
    {
        lv_obj_set_style_border_opa(fb->obj, bdOpa, 0);
        fb->appliedBdOpa = bdOpa;
    }
    fb->styleInit = true;
}

static void feedback_anim_exec_cb(void *var, int32_t v)
{
    ButtonFeedback *fb = (ButtonFeedback *)var;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    fb->level = (uint8_t)v;
    feedback_apply_style(fb);
}

static void feedback_init(ButtonFeedback *fb, lv_obj_t *obj, HomeGuardPerfBtnId perfId)
{
    memset(fb, 0, sizeof *fb);
    fb->obj = obj;
    fb->perfId = perfId;
}

static void feedback_cancel(ButtonFeedback *fb, bool resetIndev)
{
    bool wasPressed;

    if (fb->obj == NULL) return;
    wasPressed = fb->pressed;
    lv_anim_delete(fb, feedback_anim_exec_cb);
    fb->pressed = false;
    fb->gestureValid = false;
    fb->level = 0U;
    lv_obj_clear_state(fb->obj, LV_STATE_PRESSED);
    if (wasPressed)
    {
        HomeGuardPerf_NotifyButtonCancelled(fb->perfId);
        if (resetIndev)
        {
            lv_indev_reset(NULL, fb->obj);
        }
    }
    feedback_apply_style(fb);
}

static void feedback_configure(ButtonFeedback *fb, bool enabled, ButtonPalette rest, ButtonPalette active)
{
    if (fb->obj == NULL) return;
    fb->rest = rest;
    fb->active = active;
    if (!enabled)
    {
        const bool wasActive = fb->enabled || fb->pressed || fb->gestureValid || fb->level != 0U;
        fb->enabled = false;
        if (wasActive)
        {
            feedback_cancel(fb, true);
        }
        else
        {
            feedback_apply_style(fb);
        }
        return;
    }
    fb->enabled = true;
    feedback_apply_style(fb);
}

static void feedback_hide_and_cancel(ButtonFeedback *fb)
{
    if (fb->obj == NULL) return;
    lv_obj_add_flag(fb->obj, LV_OBJ_FLAG_HIDDEN);
    fb->enabled = false;
    feedback_cancel(fb, true);
}

static bool handle_button_event(ButtonFeedback *fb, lv_event_t *e, bool canAct)
{
    const lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_PRESSED)
    {
        lv_area_t btnCoords;

        if (!canAct || !fb->enabled || lv_obj_has_flag(fb->obj, LV_OBJ_FLAG_HIDDEN))
        {
            return false;
        }
        lv_anim_delete(fb, feedback_anim_exec_cb);
        fb->pressed = true;
        fb->gestureValid = true;
        fb->level = 255U;
        feedback_apply_style(fb);
        lv_obj_get_coords(fb->obj, &btnCoords);
        HomeGuardPerf_NotifyButtonPressed(fb->perfId, &btnCoords);
        return false;
    }
    if (code == LV_EVENT_RELEASED)
    {
        fb->pressed = false;
        if (fb->gestureValid && fb->enabled && ui.buttonFeedbackAnim)
        {
            lv_anim_t a;
            lv_anim_delete(fb, feedback_anim_exec_cb);
            lv_anim_init(&a);
            lv_anim_set_var(&a, fb);
            lv_anim_set_exec_cb(&a, feedback_anim_exec_cb);
            lv_anim_set_values(&a, (int32_t)fb->level, 0);
            lv_anim_set_duration(&a, BUTTON_RELEASE_ANIM_MS);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_start(&a);
        }
        else
        {
            lv_anim_delete(fb, feedback_anim_exec_cb);
            fb->level = 0U;
            feedback_apply_style(fb);
        }
        return false;
    }
    if (code == LV_EVENT_PRESS_LOST)
    {
        lv_indev_t *indev = lv_indev_active();
        lv_anim_delete(fb, feedback_anim_exec_cb);
        fb->pressed = false;
        fb->gestureValid = false;
        fb->level = 0U;
        lv_obj_clear_state(fb->obj, LV_STATE_PRESSED);
        feedback_apply_style(fb);
        HomeGuardPerf_NotifyButtonCancelled(fb->perfId);
        if (indev != NULL)
        {
            lv_indev_wait_release(indev);
            lv_indev_reset(indev, NULL);
        }
        return false;
    }
    if (code == LV_EVENT_INDEV_RESET)
    {
        lv_anim_delete(fb, feedback_anim_exec_cb);
        fb->pressed = false;
        fb->gestureValid = false;
        fb->level = 0U;
        lv_obj_clear_state(fb->obj, LV_STATE_PRESSED);
        feedback_apply_style(fb);
        HomeGuardPerf_NotifyButtonCancelled(fb->perfId);
        return false;
    }
    if (code == LV_EVENT_CLICKED)
    {
        const bool valid = fb->gestureValid && fb->enabled && canAct &&
                           !lv_obj_has_flag(fb->obj, LV_OBJ_FLAG_HIDDEN);
        fb->gestureValid = false;
        return valid;
    }
    return false;
}

/* =========================================================================
 * Tone & State Refresh Helpers
 * ========================================================================= */
static UiTone compute_hero_tone(const char **word, const char **tag, const char **sub,
                                const lv_image_dsc_t **emblem, char *tagBuf, size_t tagBufSize)
{
    const bool redLed = ui.sec.nearAlarm || ui.sec.doorAlarm;

    if (redLed)
    {
        *emblem = &img_emblem_alert;
        if (ui.sec.doorAlarm)
        {
            *word = "ALERT";
            if (ui.sec.door == HG_DOOR_CLOSED)
            {
                *tag = "LATCHED";
                *sub = "Door closed. Tap Clear.";
            }
            else
            {
                *tag = (!ui.imu.online || !ui.imu.ready) ? "LATCHED" : "FORCED";
                *sub = ui.imu.needsReference ? "Close door, zero in Sensors" : "Close door before clear";
            }
            return TONE_ALERT;
        }
        *word = "ALERT";
        *tag = "NEAR";
        *sub = "Distance <= 30 cm";
        return TONE_ALERT;
    }

    if (ui.sec.authorizationSeconds > 0U)
    {
        lv_snprintf(tagBuf, (uint32_t)tagBufSize, "AUTH %us", (unsigned int)ui.sec.authorizationSeconds);
        *word = "AUTH";
        *tag = tagBuf;
        *sub = "Test authorization";
        *emblem = &img_emblem_auth;
        return TONE_AUTH;
    }

    if (ui.sec.door == HG_DOOR_AUTHORIZED)
    {
        *word = "AUTH";
        *tag = "OPEN";
        *sub = "Authorized open";
        *emblem = &img_emblem_auth;
        return TONE_AUTH;
    }

    if (!ui.imu.online)
    {
        *word = "WAIT IMU";
        *tag = ui.hasImuReport ? "OFFLINE" : "WAIT";
        *sub = ui.hasImuReport ? "MPU6050 no response" : "Waiting for MPU6050";
        *emblem = &img_emblem_calibrate;
        return TONE_WARN;
    }

    if (!ui.imu.ready)
    {
        lv_snprintf(tagBuf, (uint32_t)tagBufSize, "%u%%", (unsigned int)ui.imu.calibrationPercent);
        *word = "CALIBRATE";
        *tag = ui.imu.needsReference ? "DOOR ZERO" : tagBuf;
        *sub = ui.imu.needsReference ? "Close door, zero in Sensors" : "Keep door still";
        *emblem = &img_emblem_calibrate;
        return TONE_WARN;
    }

    *word = "STANDBY";
    *tag = "ARMED";
    *sub = "Monitoring";
    *emblem = &img_emblem_standby;
    return TONE_OK;
}

static void get_tone_glass(UiTone tone, lv_color_t *accent, lv_color_t *bg, lv_opa_t *bgOpa,
                           lv_color_t *bd, lv_opa_t *bdOpa, lv_color_t *badgeText)
{
    switch (tone)
    {
        case TONE_ALERT:
            *accent = COL_CORAL;
            *bg = COL_CORAL_BG;
            *bgOpa = 82;
            *bd = COL_CORAL_BD;
            *bdOpa = 148;
            *badgeText = COL_CORAL_TEXT;
            break;
        case TONE_AUTH:
            *accent = COL_SKY;
            *bg = COL_SKY;
            *bgOpa = 66;
            *bd = COL_SKY_BD;
            *bdOpa = 140;
            *badgeText = COL_SKY_TEXT;
            break;
        case TONE_WARN:
            *accent = COL_GOLD;
            *bg = COL_GOLD_BG;
            *bgOpa = 62;
            *bd = COL_GOLD_BD;
            *bdOpa = 128;
            *badgeText = COL_GOLD_TEXT;
            break;
        default:
            *accent = COL_MINT;
            *bg = COL_MINT_BG;
            *bgOpa = 52;
            *bd = COL_MINT_BD;
            *bdOpa = 104;
            *badgeText = COL_MINT_TEXT;
            break;
    }
}

static void sync_nav_feedback_style(void)
{
    const ButtonPalette disabledPal = make_palette(COL_WHITE, 20, COL_WHITE, 40);

    if (!ui.touchReady)
    {
        lv_obj_set_style_text_color(ui.btnNavLabel, COL_ICE_DIS, 0);
        lv_obj_set_style_image_recolor(ui.btnNavIco, COL_ICE_DIS, 0);
        feedback_configure(&ui.fbNav, false, disabledPal, disabledPal);
        return;
    }

    lv_obj_set_style_text_color(ui.btnNavLabel, COL_WHITE, 0);
    lv_obj_set_style_image_recolor(ui.btnNavIco, COL_WHITE, 0);
    feedback_configure(&ui.fbNav, true,
                       make_palette(COL_WHITE, 40, COL_WHITE, 76),
                       make_palette(COL_SKY, 118, COL_SKY_BD, 205));
}

static void refresh_header(UiTone tone)
{
    static const char *const nextNames[] = { "Sensors >", "Touch >", "Security >" };
    static const char *const pageNums[] = { "1/3", "2/3", "3/3" };
    const lv_image_dsc_t *nextIcons[] = { &img_icon_imu, &img_icon_touch, &img_icon_door };
    const bool inCal = (ui.calStep != CAL_OFF);
    lv_color_t accent, bg, bd, badgeText;
    lv_opa_t bgOpa, bdOpa;
    int dotX = 26;

    get_tone_glass(tone, &accent, &bg, &bgOpa, &bd, &bdOpa, &badgeText);
    lv_obj_set_style_bg_color(ui.hdrStatusDot, accent, 0);

    for (int i = 0; i < 3; ++i)
    {
        const bool active = ((int)ui.page == i);
        const int32_t w = active ? 14 : 6;
        lv_obj_set_pos(ui.hdrDots[i], dotX, 29);
        lv_obj_set_size(ui.hdrDots[i], w, 2);
        lv_obj_set_style_bg_color(ui.hdrDots[i], COL_WHITE, 0);
        lv_obj_set_style_bg_opa(ui.hdrDots[i], active ? LV_OPA_COVER : LV_OPA_30, 0);
        dotX += w + 4;
    }
    set_label_text_if_changed(ui.hdrPageNum, pageNums[ui.page]);

    if (inCal)
    {
        feedback_hide_and_cancel(&ui.fbNav);
    }
    else
    {
        lv_obj_remove_flag(ui.btnNav, LV_OBJ_FLAG_HIDDEN);
        if (lv_image_get_src(ui.btnNavIco) != nextIcons[ui.page])
        {
            lv_image_set_src(ui.btnNavIco, nextIcons[ui.page]);
        }
        set_label_text_if_changed(ui.btnNavLabel, nextNames[ui.page]);
        if (ui.touchReady)
        {
            lv_obj_add_flag(ui.btnNav, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(ui.btnNav, LV_STATE_DISABLED);
        }
        else
        {
            lv_obj_remove_flag(ui.btnNav, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_state(ui.btnNav, LV_STATE_DISABLED);
        }
        sync_nav_feedback_style();
    }

    if (inCal)
    {
        feedback_cancel(&ui.fbTestAuth, true);
        feedback_cancel(&ui.fbClearAlarm, true);
        feedback_cancel(&ui.fbImuZero, true);
        lv_obj_add_flag(ui.viewSecurity, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui.viewSensors, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui.viewTouch, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(ui.viewCalibration, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        lv_obj_add_flag(ui.viewCalibration, LV_OBJ_FLAG_HIDDEN);
        if (ui.page == HG_PAGE_SECURITY)
        {
            lv_obj_remove_flag(ui.viewSecurity, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            feedback_cancel(&ui.fbTestAuth, true);
            feedback_cancel(&ui.fbClearAlarm, true);
            lv_obj_add_flag(ui.viewSecurity, LV_OBJ_FLAG_HIDDEN);
        }

        if (ui.page == HG_PAGE_SENSORS)
        {
            lv_obj_remove_flag(ui.viewSensors, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            feedback_cancel(&ui.fbImuZero, true);
            lv_obj_add_flag(ui.viewSensors, LV_OBJ_FLAG_HIDDEN);
        }

        if (ui.page == HG_PAGE_TOUCH) lv_obj_remove_flag(ui.viewTouch, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(ui.viewTouch, LV_OBJ_FLAG_HIDDEN);
    }
}

static void refresh_security_hero(UiTone tone, const char *word, const char *tag,
                                  const char *sub, const lv_image_dsc_t *emblem)
{
    const bool firstDraw = !ui.heroDrawn;

    if (firstDraw || ui.heroTone != tone)
    {
        lv_color_t accent, bg, bd, badgeText;
        lv_opa_t bgOpa, bdOpa;

        get_tone_glass(tone, &accent, &bg, &bgOpa, &bd, &bdOpa, &badgeText);
        lv_obj_set_style_bg_color(ui.secHeroCard, bg, 0);
        lv_obj_set_style_bg_opa(ui.secHeroCard, bgOpa, 0);
        lv_obj_set_style_border_color(ui.secHeroCard, bd, 0);
        lv_obj_set_style_border_opa(ui.secHeroCard, bdOpa, 0);
        lv_obj_set_style_bg_color(ui.secHeroBadge, bg, 0);
        lv_obj_set_style_bg_opa(ui.secHeroBadge, 96, 0);
        lv_obj_set_style_border_color(ui.secHeroBadge, bd, 0);
        lv_obj_set_style_border_opa(ui.secHeroBadge, 140, 0);
        lv_obj_set_style_text_color(ui.secHeroBadgeLbl, badgeText, 0);
        lv_obj_set_style_bg_color(ui.secHeroHalo, bg, 0);
        lv_obj_set_style_bg_opa(ui.secHeroHalo, 76, 0);
        lv_obj_set_style_border_color(ui.secHeroHalo, bd, 0);
        lv_obj_set_style_border_opa(ui.secHeroHalo, 150, 0);
        ui.heroTone = tone;
        ui.heroDrawn = true;
    }
    set_label_text_if_changed(ui.secHeroWord, word);
    if (set_label_text_if_changed(ui.secHeroBadgeLbl, tag) || firstDraw)
    {
        lv_obj_update_layout(ui.secHeroBadge);
        lv_obj_align(ui.secHeroBadge, LV_ALIGN_TOP_RIGHT, -62, 10);
    }
    set_label_text_if_changed(ui.secHeroSub, sub);
    if (lv_image_get_src(ui.secHeroEmblem) != emblem)
    {
        lv_image_set_src(ui.secHeroEmblem, emblem);
    }
}

static void refresh_security_range(bool appearanceChanged)
{
    char buf[32];

    if (ui.rangeStatus == HG_RANGE_VALID)
    {
        uint32_t clampedMm = (ui.distanceMm > 1000U) ? 1000U : ui.distanceMm;
        lv_snprintf(buf, sizeof buf, "%lu.%lu",
                    (unsigned long)(ui.distanceMm / 10U), (unsigned long)(ui.distanceMm % 10U));
        if (appearanceChanged)
        {
            lv_obj_set_style_text_font(ui.secDistVal, &lv_font_montserrat_22, 0);
            lv_obj_set_style_text_color(ui.secDistVal, ui.sec.nearAlarm ? COL_CORAL : COL_WHITE, 0);
            lv_obj_set_pos(ui.secDistVal, 10, 34);
            lv_obj_remove_flag(ui.secDistUnit, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(ui.secDistBar, ui.sec.nearAlarm ? COL_CORAL : COL_SKY, LV_PART_INDICATOR);
        }
        if (set_label_text_if_changed(ui.secDistVal, buf) || appearanceChanged)
        {
            lv_obj_update_layout(ui.secDistVal);
            lv_obj_align_to(ui.secDistUnit, ui.secDistVal, LV_ALIGN_OUT_RIGHT_BOTTOM, 3, -3);
        }
        lv_bar_set_value(ui.secDistBar, (int32_t)clampedMm, LV_ANIM_OFF);
    }
    else
    {
        const char *statusStr = "Waiting";
        lv_color_t col = COL_GOLD;
        if (ui.rangeStatus == HG_RANGE_NO_ECHO)
        {
            statusStr = "No echo";
            col = COL_CORAL;
        }
        else if (ui.rangeStatus == HG_RANGE_OUT_OF_RANGE)
        {
            statusStr = "Out range";
            col = COL_CORAL;
        }
        lv_label_set_text(ui.secDistVal, statusStr);
        lv_obj_set_style_text_font(ui.secDistVal, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(ui.secDistVal, col, 0);
        lv_obj_set_pos(ui.secDistVal, 10, 38);
        lv_obj_add_flag(ui.secDistUnit, LV_OBJ_FLAG_HIDDEN);
        lv_bar_set_value(ui.secDistBar, 0, LV_ANIM_OFF);
    }
}

static void refresh_security_door(void)
{
    const char *doorStr = "Unknown";
    lv_color_t doorCol = COL_GOLD;
    switch (ui.sec.door)
    {
        case HG_DOOR_CLOSED:
            doorStr = "Closed";
            doorCol = COL_MINT;
            break;
        case HG_DOOR_AUTHORIZED:
            doorStr = "Auth Open";
            doorCol = COL_SKY;
            break;
        case HG_DOOR_FORCED:
            doorStr = "Forced";
            doorCol = COL_CORAL;
            break;
        default:
            break;
    }
    lv_label_set_text(ui.secDoorState, doorStr);
    lv_obj_set_style_text_color(ui.secDoorState, doorCol, 0);
}

static void refresh_security_angle(bool appearanceChanged)
{
    const bool ready = ui.imu.online && ui.imu.ready;
    char buf[16];

    if (ready)
    {
        format_signed_tenths(buf, sizeof buf, ui.imu.turnTenths);
        set_label_text_if_changed(ui.secDoorAngle, buf);
    }
    else
    {
        set_label_text_if_changed(ui.secDoorAngle, !ui.imu.online ? "No IMU" :
                                  ui.imu.needsReference ? "Zero needed" : "Calibrating");
    }
    if (appearanceChanged)
    {
        lv_obj_set_style_text_color(ui.secDoorAngle, ready ? COL_ICE_TEXT : COL_ICE_MUTED, 0);
    }
}

static void refresh_security_io(void)
{
    const bool redLed = ui.sec.nearAlarm || ui.sec.doorAlarm;
    const bool buzzerOn = ui.sec.doorAlarm;

    lv_obj_set_style_bg_color(ui.secRedCell, redLed ? COL_CORAL_BG : COL_WHITE, 0);
    lv_obj_set_style_bg_opa(ui.secRedCell, redLed ? 100 : 0, 0);
    lv_obj_set_style_image_recolor(ui.secRedIco, redLed ? COL_WHITE : COL_ICE_MUTED, 0);
    lv_obj_set_style_text_color(ui.secRedText, redLed ? COL_WHITE : COL_ICE_MUTED, 0);
    lv_obj_set_style_text_color(ui.secRedVal, redLed ? COL_WHITE : COL_ICE_DIM, 0);
    lv_label_set_text(ui.secRedVal, redLed ? "ON" : "OFF");

    lv_obj_set_style_bg_color(ui.secBzrCell, buzzerOn ? COL_GOLD_BG : COL_WHITE, 0);
    lv_obj_set_style_bg_opa(ui.secBzrCell, buzzerOn ? 96 : 0, 0);
    lv_obj_set_style_image_recolor(ui.secBzrIco, buzzerOn ? COL_WHITE : COL_ICE_MUTED, 0);
    lv_obj_set_style_text_color(ui.secBzrText, buzzerOn ? COL_WHITE : COL_ICE_MUTED, 0);
    lv_obj_set_style_text_color(ui.secBzrVal, buzzerOn ? COL_WHITE : COL_ICE_DIM, 0);
    lv_label_set_text(ui.secBzrVal, buzzerOn ? "ON" : "OFF");
}

static void refresh_security_actions(void)
{
    char buf[32];
    const ButtonPalette disabledPal = make_palette(COL_WHITE, 20, COL_WHITE, 40);

    if (!ui.touchReady)
    {
        feedback_hide_and_cancel(&ui.fbTestAuth);
        feedback_hide_and_cancel(&ui.fbClearAlarm);
        lv_obj_remove_flag(ui.secTouchLock, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        const bool authEnabled = can_use_test_auth();
        const bool clearEnabled = can_clear_alarm();
        lv_obj_remove_flag(ui.btnTestAuth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(ui.btnClearAlarm, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui.secTouchLock, LV_OBJ_FLAG_HIDDEN);

        if (ui.sec.authorizationSeconds > 0U)
        {
            lv_snprintf(buf, sizeof buf, "Auth %us", (unsigned int)ui.sec.authorizationSeconds);
            set_label_text_if_changed(ui.btnTestAuthLbl, buf);
            lv_obj_set_style_text_color(ui.btnTestAuthLbl, COL_WHITE, 0);
            lv_obj_add_flag(ui.btnTestAuth, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(ui.btnTestAuth, LV_STATE_DISABLED);
            feedback_configure(&ui.fbTestAuth, true,
                               make_palette(COL_COBALT, 235, COL_SKY_BD, 215),
                               make_palette(COL_SKY, 250, COL_WHITE, 245));
        }
        else if (authEnabled)
        {
            set_label_text_if_changed(ui.btnTestAuthLbl, "Test Auth");
            lv_obj_set_style_text_color(ui.btnTestAuthLbl, COL_WHITE, 0);
            lv_obj_add_flag(ui.btnTestAuth, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(ui.btnTestAuth, LV_STATE_DISABLED);
            feedback_configure(&ui.fbTestAuth, true,
                               make_palette(COL_SKY, 76, COL_SKY_BD, 158),
                               make_palette(COL_SKY, 158, COL_WHITE, 235));
        }
        else
        {
            set_label_text_if_changed(ui.btnTestAuthLbl, "Test Auth");
            lv_obj_set_style_text_color(ui.btnTestAuthLbl, COL_ICE_DIS, 0);
            lv_obj_remove_flag(ui.btnTestAuth, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_state(ui.btnTestAuth, LV_STATE_DISABLED);
            feedback_configure(&ui.fbTestAuth, false, disabledPal, disabledPal);
        }

        if (clearEnabled)
        {
            lv_obj_set_style_text_color(ui.btnClearAlarmLbl, COL_WHITE, 0);
            lv_obj_add_flag(ui.btnClearAlarm, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(ui.btnClearAlarm, LV_STATE_DISABLED);
            feedback_configure(&ui.fbClearAlarm, true,
                               make_palette(COL_CORAL_BG, 210, COL_CORAL_BD, 190),
                               make_palette(COL_CORAL, 248, COL_WHITE, 245));
        }
        else
        {
            lv_obj_set_style_text_color(ui.btnClearAlarmLbl, COL_ICE_DIS, 0);
            lv_obj_remove_flag(ui.btnClearAlarm, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_state(ui.btnClearAlarm, LV_STATE_DISABLED);
            feedback_configure(&ui.fbClearAlarm, false, disabledPal, disabledPal);
        }
    }
}

static void refresh_sensors_range(bool appearanceChanged)
{
    char buf[32];

    if (ui.rangeStatus == HG_RANGE_VALID)
    {
        uint32_t clampedMm = (ui.distanceMm > 1000U) ? 1000U : ui.distanceMm;
        if (appearanceChanged)
        {
            lv_label_set_text(ui.senRangeBadgeLbl, "Ready");
            lv_obj_set_style_bg_color(ui.senRangeBadge, COL_MINT_BG, 0);
            lv_obj_set_style_bg_opa(ui.senRangeBadge, 70, 0);
            lv_obj_set_style_border_color(ui.senRangeBadge, COL_MINT_BD, 0);
            lv_obj_set_style_border_opa(ui.senRangeBadge, 130, 0);
            lv_obj_set_style_text_color(ui.senRangeBadgeLbl, COL_MINT_TEXT, 0);
            lv_obj_update_layout(ui.senRangeBadge);
            lv_obj_align(ui.senRangeBadge, LV_ALIGN_TOP_RIGHT, -10, 6);
            lv_obj_set_style_text_color(ui.senDistCm, ui.sec.nearAlarm ? COL_CORAL : COL_WHITE, 0);
            lv_obj_set_style_bg_color(ui.senMiniBar, ui.sec.nearAlarm ? COL_CORAL : COL_SKY, LV_PART_INDICATOR);
        }

        lv_snprintf(buf, sizeof buf, "%lu.%lu cm",
                    (unsigned long)(ui.distanceMm / 10U), (unsigned long)(ui.distanceMm % 10U));
        lv_label_set_text(ui.senDistCm, buf);

        lv_snprintf(buf, sizeof buf, "%lu mm", (unsigned long)ui.distanceMm);
        lv_label_set_text(ui.senDistMm, buf);

        lv_bar_set_value(ui.senMiniBar, (int32_t)clampedMm, LV_ANIM_OFF);
    }
    else
    {
        const char *badge = "Waiting";
        lv_color_t bCol = COL_GOLD_TEXT, bBg = COL_GOLD_BG, bBd = COL_GOLD_BD;
        if (ui.rangeStatus == HG_RANGE_NO_ECHO)
        {
            badge = "No echo";
            bCol = COL_CORAL_TEXT;
            bBg = COL_CORAL_BG;
            bBd = COL_CORAL_BD;
        }
        else if (ui.rangeStatus == HG_RANGE_OUT_OF_RANGE)
        {
            badge = "Out of range";
            bCol = COL_CORAL_TEXT;
            bBg = COL_CORAL_BG;
            bBd = COL_CORAL_BD;
        }
        lv_label_set_text(ui.senRangeBadgeLbl, badge);
        lv_obj_set_style_bg_color(ui.senRangeBadge, bBg, 0);
        lv_obj_set_style_bg_opa(ui.senRangeBadge, 84, 0);
        lv_obj_set_style_border_color(ui.senRangeBadge, bBd, 0);
        lv_obj_set_style_border_opa(ui.senRangeBadge, 140, 0);
        lv_obj_set_style_text_color(ui.senRangeBadgeLbl, bCol, 0);
        lv_obj_update_layout(ui.senRangeBadge);
        lv_obj_align(ui.senRangeBadge, LV_ALIGN_TOP_RIGHT, -10, 6);

        lv_label_set_text(ui.senDistCm, "--.- cm");
        lv_obj_set_style_text_color(ui.senDistCm, (ui.rangeStatus == HG_RANGE_PENDING) ? COL_ICE_TEXT : COL_CORAL, 0);
        lv_label_set_text(ui.senDistMm, "-- mm");
        lv_bar_set_value(ui.senMiniBar, 0, LV_ANIM_OFF);
    }
}

static void refresh_imu_status(void)
{
    char buf[32];

    if (!ui.imu.online)
    {
        lv_label_set_text(ui.senImuStatus, ui.hasImuReport ? "No response" : "Waiting for IMU");
        lv_obj_set_style_text_color(ui.senImuStatus, COL_CORAL, 0);
        lv_bar_set_value(ui.senCalBar, 0, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(ui.senCalBar, COL_CORAL, LV_PART_INDICATOR);
    }
    else if (!ui.imu.ready)
    {
        lv_snprintf(buf, sizeof buf, "Keep still %u%%", (unsigned int)ui.imu.calibrationPercent);
        lv_label_set_text(ui.senImuStatus, ui.imu.needsReference ? "Close door to zero" : buf);
        lv_obj_set_style_text_color(ui.senImuStatus, COL_GOLD, 0);
        lv_bar_set_value(ui.senCalBar, ui.imu.calibrationPercent, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(ui.senCalBar, COL_GOLD, LV_PART_INDICATOR);
    }
    else
    {
        lv_label_set_text(ui.senImuStatus, ui.imu.stationary ? "Ready / Still" : "Ready / Moving");
        lv_obj_set_style_text_color(ui.senImuStatus, ui.imu.stationary ? COL_MINT : COL_SKY, 0);
        lv_bar_set_value(ui.senCalBar, 100, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(ui.senCalBar, COL_MINT, LV_PART_INDICATOR);
    }
}

static void refresh_sensor_angles(void)
{
    char buf[16];

    if (ui.imu.online && ui.imu.ready)
    {
        format_signed_tenths(buf, sizeof buf, ui.imu.rollTenths);
        set_label_text_if_changed(ui.senRollVal, buf);
        format_signed_tenths(buf, sizeof buf, ui.imu.pitchTenths);
        set_label_text_if_changed(ui.senPitchVal, buf);
        format_signed_tenths(buf, sizeof buf, ui.imu.turnTenths);
        set_label_text_if_changed(ui.senTurnVal, buf);
    }
    else
    {
        set_label_text_if_changed(ui.senRollVal, "--");
        set_label_text_if_changed(ui.senPitchVal, "--");
        set_label_text_if_changed(ui.senTurnVal, "--");
    }
}

static void refresh_sensor_turn_style(void)
{
    const bool ready = ui.imu.online && ui.imu.ready;

    if (ready && ui.sec.door == HG_DOOR_FORCED)
    {
        lv_obj_set_style_bg_color(ui.senTurnCell, COL_CORAL_BG, 0);
        lv_obj_set_style_bg_opa(ui.senTurnCell, 76, 0);
        lv_obj_set_style_border_color(ui.senTurnCell, COL_CORAL_BD, 0);
        lv_obj_set_style_border_opa(ui.senTurnCell, 140, 0);
        lv_obj_set_style_text_color(ui.senTurnVal, COL_CORAL_TEXT, 0);
    }
    else if (ready && ui.sec.door == HG_DOOR_AUTHORIZED)
    {
        lv_obj_set_style_bg_color(ui.senTurnCell, COL_SKY, 0);
        lv_obj_set_style_bg_opa(ui.senTurnCell, 66, 0);
        lv_obj_set_style_border_color(ui.senTurnCell, COL_SKY_BD, 0);
        lv_obj_set_style_border_opa(ui.senTurnCell, 130, 0);
        lv_obj_set_style_text_color(ui.senTurnVal, COL_WHITE, 0);
    }
    else
    {
        lv_obj_set_style_bg_color(ui.senTurnCell, COL_WHITE, 0);
        lv_obj_set_style_bg_opa(ui.senTurnCell, 36, 0);
        lv_obj_set_style_border_color(ui.senTurnCell, COL_WHITE, 0);
        lv_obj_set_style_border_opa(ui.senTurnCell, 62, 0);
        lv_obj_set_style_text_color(ui.senTurnVal, COL_WHITE, 0);
    }
}

static void refresh_raw_axes(void)
{
    char buf[12];

    if (ui.imu.online)
    {
        lv_snprintf(buf, sizeof buf, "%d", (int)ui.imu.ax);
        set_label_text_if_changed(ui.rawAccX, buf);
        lv_snprintf(buf, sizeof buf, "%d", (int)ui.imu.ay);
        set_label_text_if_changed(ui.rawAccY, buf);
        lv_snprintf(buf, sizeof buf, "%d", (int)ui.imu.az);
        set_label_text_if_changed(ui.rawAccZ, buf);

        lv_snprintf(buf, sizeof buf, "%d", (int)ui.imu.gx);
        set_label_text_if_changed(ui.rawGyrX, buf);
        lv_snprintf(buf, sizeof buf, "%d", (int)ui.imu.gy);
        set_label_text_if_changed(ui.rawGyrY, buf);
        lv_snprintf(buf, sizeof buf, "%d", (int)ui.imu.gz);
        set_label_text_if_changed(ui.rawGyrZ, buf);
    }
    else
    {
        set_label_text_if_changed(ui.rawAccX, "--");
        set_label_text_if_changed(ui.rawAccY, "--");
        set_label_text_if_changed(ui.rawAccZ, "--");
        set_label_text_if_changed(ui.rawGyrX, "--");
        set_label_text_if_changed(ui.rawGyrY, "--");
        set_label_text_if_changed(ui.rawGyrZ, "--");
    }
}

static void refresh_imu_zero(void)
{
    char buf[32];
    const ButtonPalette disabledPal = make_palette(COL_WHITE, 20, COL_WHITE, 40);

    if (!ui.touchReady)
    {
        feedback_hide_and_cancel(&ui.fbImuZero);
        lv_obj_remove_flag(ui.senTouchLock, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        const bool zeroEnabled = can_zero_imu();
        const bool isCalibrating = ui.imu.online && !ui.imu.ready && !ui.imu.needsReference;
        lv_obj_remove_flag(ui.btnImuZero, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui.senTouchLock, LV_OBJ_FLAG_HIDDEN);

        if (isCalibrating)
        {
            lv_snprintf(buf, sizeof buf, "Calibrating (%u%%)", (unsigned int)ui.imu.calibrationPercent);
            set_label_text_if_changed(ui.btnImuZeroLbl, buf);
        }
        else
        {
            set_label_text_if_changed(ui.btnImuZeroLbl, "Confirm Closed & Zero");
        }

        if (!zeroEnabled)
        {
            lv_obj_set_style_text_color(ui.btnImuZeroLbl, COL_ICE_DIS, 0);
            lv_obj_remove_flag(ui.btnImuZero, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_state(ui.btnImuZero, LV_STATE_DISABLED);
            feedback_configure(&ui.fbImuZero, false, disabledPal, disabledPal);
        }
        else if (isCalibrating)
        {
            lv_obj_set_style_text_color(ui.btnImuZeroLbl, COL_WHITE, 0);
            lv_obj_add_flag(ui.btnImuZero, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(ui.btnImuZero, LV_STATE_DISABLED);
            feedback_configure(&ui.fbImuZero, true,
                               make_palette(COL_GOLD_BG, 82, COL_GOLD_BD, 158),
                               make_palette(COL_GOLD, 152, COL_WHITE, 235));
        }
        else
        {
            lv_obj_set_style_text_color(ui.btnImuZeroLbl, COL_WHITE, 0);
            lv_obj_add_flag(ui.btnImuZero, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(ui.btnImuZero, LV_STATE_DISABLED);
            feedback_configure(&ui.fbImuZero, true,
                               make_palette(COL_WHITE, 52, COL_WHITE, 98),
                               make_palette(COL_SKY, 126, COL_SKY_BD, 215));
        }
    }
}

static void refresh_touch_page(bool pressed, int32_t x, int32_t y)
{
    char buf[32];

    if (!ui.touchReady)
    {
        lv_obj_add_flag(ui.touchCoordIco, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(ui.touchCoordLbl, 10, 12);
        lv_label_set_text(ui.touchCoordLbl, "Touch unavailable");
        lv_obj_set_style_text_color(ui.touchCoordLbl, COL_CORAL, 0);
    }
    else
    {
        lv_obj_remove_flag(ui.touchCoordIco, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(ui.touchCoordLbl, 28, 12);
        lv_obj_set_style_text_color(ui.touchCoordLbl, COL_WHITE, 0);
        if (pressed)
        {
            lv_snprintf(buf, sizeof buf, "X:%03d Y:%03d", (int)x, (int)y);
            lv_label_set_text(ui.touchCoordLbl, buf);
        }
        else
        {
            lv_label_set_text(ui.touchCoordLbl, "Touch ready");
        }
    }

    if (ui.lastTile >= 0)
    {
        lv_snprintf(buf, sizeof buf, "KEY %d | TAPS %lu", ui.lastTile + 1, (unsigned long)ui.tapCount);
    }
    else
    {
        lv_snprintf(buf, sizeof buf, "KEY -- | TAPS %lu", (unsigned long)ui.tapCount);
    }
    lv_label_set_text(ui.touchStatLbl, buf);

    for (int i = 0; i < 9; ++i)
    {
        lv_obj_t *tile = ui.touchTiles[i];
        lv_obj_t *lbl = ui.touchTileLbls[i];
        if (!ui.touchReady)
        {
            lv_obj_remove_flag(tile, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_state(tile, LV_STATE_DISABLED);
            lv_obj_set_style_bg_color(tile, COL_WHITE, 0);
            lv_obj_set_style_bg_opa(tile, 18, 0);
            lv_obj_set_style_border_width(tile, 1, 0);
            lv_obj_set_style_border_color(tile, COL_WHITE, 0);
            lv_obj_set_style_border_opa(tile, 32, 0);
            lv_obj_set_style_text_color(lbl, COL_ICE_DIS, 0);
        }
        else
        {
            const bool isLast = (i == ui.lastTile);
            const bool isPressed = lv_obj_has_state(tile, LV_STATE_PRESSED);
            lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_state(tile, LV_STATE_DISABLED);
            if (isPressed)
            {
                lv_obj_set_style_bg_color(tile, COL_SKY, 0);
                lv_obj_set_style_bg_opa(tile, 115, 0);
                lv_obj_set_style_border_width(tile, 2, 0);
                lv_obj_set_style_border_color(tile, COL_SKY_BD, 0);
                lv_obj_set_style_border_opa(tile, 200, 0);
                lv_obj_set_style_text_color(lbl, COL_WHITE, 0);
            }
            else if (isLast)
            {
                lv_obj_set_style_bg_color(tile, COL_MINT_BG, 0);
                lv_obj_set_style_bg_opa(tile, 66, 0);
                lv_obj_set_style_border_width(tile, 2, 0);
                lv_obj_set_style_border_color(tile, COL_MINT, 0);
                lv_obj_set_style_border_opa(tile, 190, 0);
                lv_obj_set_style_text_color(lbl, COL_MINT_TEXT, 0);
            }
            else
            {
                lv_obj_set_style_bg_color(tile, COL_WHITE, 0);
                lv_obj_set_style_bg_opa(tile, 38, 0);
                lv_obj_set_style_border_width(tile, 1, 0);
                lv_obj_set_style_border_color(tile, COL_WHITE, 0);
                lv_obj_set_style_border_opa(tile, 66, 0);
                lv_obj_set_style_text_color(lbl, COL_WHITE, 0);
            }
        }
    }

    if (ui.calibratedOnce)
    {
        lv_label_set_text(ui.touchHintLbl, "X CALIBRATED - TAP A KEY");
        lv_obj_set_style_text_color(ui.touchHintLbl, COL_MINT, 0);
    }
    else
    {
        lv_label_set_text(ui.touchHintLbl, "B1: 2-POINT X CALIBRATION");
        lv_obj_set_style_text_color(ui.touchHintLbl, COL_ICE_DIM, 0);
    }
}

static void refresh_calibration_overlay(void)
{
    if (ui.calStep == CAL_LEFT)
    {
        lv_label_set_text(ui.calStepTitle, "X CALIBRATION 1/2");
        lv_label_set_text(ui.calStepCoords, "(040, 168)");
        lv_obj_set_pos(ui.calTarget, 40 - 28, (168 - 44) - 28);
        lv_label_set_text(ui.calStepSub, ui.calError ? "Tap inside cross target" : "Tap and release left cross");
    }
    else if (ui.calStep == CAL_RIGHT)
    {
        lv_label_set_text(ui.calStepTitle, "X CALIBRATION 2/2");
        lv_label_set_text(ui.calStepCoords, "(199, 168)");
        lv_obj_set_pos(ui.calTarget, 199 - 28, (168 - 44) - 28);
        lv_label_set_text(ui.calStepSub, ui.calError ? "Tap inside cross target" : "Tap and release right cross");
    }
    lv_obj_set_style_text_color(ui.calStepSub, ui.calError ? COL_CORAL : COL_ICE_TEXT, 0);
}

static void refresh_status(bool layoutChanged)
{
    const char *word = "STANDBY";
    const char *tag = "ARMED";
    const char *sub = "Monitoring";
    const lv_image_dsc_t *emblem = &img_emblem_standby;
    char tagBuf[16];

    UiTone tone = compute_hero_tone(&word, &tag, &sub, &emblem, tagBuf, sizeof tagBuf);
    if (layoutChanged)
    {
        refresh_header(tone);
    }
    else
    {
        lv_color_t accent, bg, bd, badgeText;
        lv_opa_t bgOpa, bdOpa;
        get_tone_glass(tone, &accent, &bg, &bgOpa, &bd, &bdOpa, &badgeText);
        if (!lv_color_eq(lv_obj_get_style_bg_color(ui.hdrStatusDot, LV_PART_MAIN), accent))
        {
            lv_obj_set_style_bg_color(ui.hdrStatusDot, accent, 0);
        }
    }
    if (ui.calStep == CAL_OFF && ui.page == HG_PAGE_SECURITY)
    {
        refresh_security_hero(tone, word, tag, sub, emblem);
    }
}

static void refresh_all(void)
{
    refresh_status(true);
    /* 切页或退出校准时，用缓存的最新状态初始化整页。 */
    if (ui.calStep == CAL_OFF)
    {
        switch (ui.page)
        {
            case HG_PAGE_SECURITY:
                refresh_security_range(true);
                refresh_security_door();
                refresh_security_angle(true);
                refresh_security_io();
                refresh_security_actions();
                break;
            case HG_PAGE_SENSORS:
                refresh_sensors_range(true);
                refresh_imu_status();
                refresh_sensor_angles();
                refresh_sensor_turn_style();
                refresh_raw_axes();
                refresh_imu_zero();
                break;
            case HG_PAGE_TOUCH:
                refresh_touch_page(false, 0, 0);
                break;
            default:
                break;
        }
    }
    refresh_calibration_overlay();
}

/* =========================================================================
 * Event Callbacks
 * ========================================================================= */
static void on_nav_event(lv_event_t *e)
{
    if (handle_button_event(&ui.fbNav, e, ui.touchReady && ui.calStep == CAL_OFF))
    {
        HomeGuardPerf_NotifyPageSwitchBegin();
        ui.page = (HomeGuardPage)(((int)ui.page + 1) % 3);
        refresh_all();
    }
}

static void on_test_auth_event(lv_event_t *e)
{
    if (handle_button_event(&ui.fbTestAuth, e, ui.page == HG_PAGE_SECURITY && ui.calStep == CAL_OFF && can_use_test_auth()))
    {
        ui.pendingAction = HG_ACTION_TEST_AUTH;
    }
}

static void on_clear_alarm_event(lv_event_t *e)
{
    if (handle_button_event(&ui.fbClearAlarm, e, ui.page == HG_PAGE_SECURITY && ui.calStep == CAL_OFF && can_clear_alarm()))
    {
        ui.pendingAction = HG_ACTION_CLEAR_ALARM;
    }
}

static void on_imu_zero_event(lv_event_t *e)
{
    if (handle_button_event(&ui.fbImuZero, e, ui.page == HG_PAGE_SENSORS && ui.calStep == CAL_OFF && can_zero_imu()))
    {
        ui.pendingAction = HG_ACTION_IMU_ZERO;
    }
}

static void on_touch_tile_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    lv_point_t pt = { 0, 0 };

    if (!ui.touchReady || ui.page != HG_PAGE_TOUCH || ui.calStep != CAL_OFF) return;

    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING)
    {
        lv_indev_t *indev = lv_indev_active();
        if (indev != NULL) lv_indev_get_point(indev, &pt);
        refresh_touch_page(true, pt.x, pt.y);
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST || code == LV_EVENT_INDEV_RESET)
    {
        refresh_touch_page(false, 0, 0);
    }
    else if (code == LV_EVENT_CLICKED)
    {
        ui.lastTile = idx;
        ui.tapCount += 1U;
        refresh_touch_page(false, 0, 0);
    }
}

static void on_touch_bg_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t pt = { 0, 0 };

    if (!ui.touchReady || ui.page != HG_PAGE_TOUCH || ui.calStep != CAL_OFF) return;
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING)
    {
        lv_indev_t *indev = lv_indev_active();
        if (indev != NULL) lv_indev_get_point(indev, &pt);
        refresh_touch_page(true, pt.x, pt.y);
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST || code == LV_EVENT_INDEV_RESET)
    {
        refresh_touch_page(false, 0, 0);
    }
}

static void sync_cal_target_visual(bool pressed)
{
    lv_obj_set_style_bg_color(ui.calRing, pressed ? COL_SKY : COL_WHITE, 0);
    lv_obj_set_style_bg_opa(ui.calRing, pressed ? 130 : 48, 0);
    lv_obj_set_style_border_color(ui.calRing, pressed ? COL_WHITE : COL_SKY_BD, 0);
    lv_obj_set_style_bg_color(ui.calLineH, COL_WHITE, 0);
    lv_obj_set_style_bg_color(ui.calLineV, COL_WHITE, 0);
}

static void on_cal_target_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (ui.calStep == CAL_OFF) return;

    if (code == LV_EVENT_PRESSED)
    {
        ui.calError = false;
        sync_cal_target_visual(true);
        refresh_calibration_overlay();
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        sync_cal_target_visual(false);
    }
    else if (code == LV_EVENT_CLICKED)
    {
        sync_cal_target_visual(false);
        ui.calError = false;
        if (ui.calStep == CAL_LEFT)
        {
            ui.calStep = CAL_RIGHT;
            refresh_all();
        }
        else
        {
            ui.calStep = CAL_OFF;
            ui.calibratedOnce = true;
            refresh_all();
        }
    }
}

static void on_cal_bg_clicked(lv_event_t *e)
{
    (void)e;
    if (ui.calStep != CAL_OFF)
    {
        ui.calError = true;
        refresh_calibration_overlay();
    }
}

static void on_splash_clicked(lv_event_t *e)
{
    (void)e;
    HomeGuardUi_SkipSplash();
}

static void on_splash_timer(lv_timer_t *t)
{
    static const uint8_t pcts[] = { 24, 56, 84, 100 };
    static const char *const stages[] = {
        "DISPLAY READY",
        "LOADING INTERFACE",
        "STARTING MONITOR",
        "HOMEGUARD READY"
    };
    (void)t;

    if (ui.splashStep < 4U)
    {
        lv_bar_set_value(ui.splashBar, pcts[ui.splashStep], LV_ANIM_OFF);
        lv_label_set_text(ui.splashStageLbl, stages[ui.splashStep]);
        ui.splashStep += 1U;
    }
    else
    {
        HomeGuardUi_SkipSplash();
    }
}

/* =========================================================================
 * UI Construction (Smart-Home Bento & Frosted Glass)
 * ========================================================================= */
static void build_header(lv_obj_t *scr)
{
    lv_obj_t *hdr = create_plain_container(scr, 0, 0, 240, 44);

    ui.hdrStatusDot = lv_obj_create(hdr);
    strip_obj(ui.hdrStatusDot);
    lv_obj_set_pos(ui.hdrStatusDot, 12, 12);
    lv_obj_set_size(ui.hdrStatusDot, 8, 8);
    lv_obj_set_style_radius(ui.hdrStatusDot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ui.hdrStatusDot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ui.hdrStatusDot, COL_MINT, 0);

    lv_obj_t *title = create_label(hdr, &lv_font_montserrat_14, COL_WHITE, "HomeGuard");
    lv_obj_set_pos(title, 26, 8);

    for (int i = 0; i < 3; ++i)
    {
        ui.hdrDots[i] = lv_obj_create(hdr);
        strip_obj(ui.hdrDots[i]);
        lv_obj_set_style_radius(ui.hdrDots[i], 1, 0);
    }
    ui.hdrPageNum = create_label(hdr, &lv_font_montserrat_10, COL_ICE_DIM, "1/3");
    lv_obj_set_pos(ui.hdrPageNum, 62, 24);

    /* Right Nav Glass Pill (144, 2, 88, 40) */
    ui.btnNav = create_glass_card(hdr, 144, 2, 88, 40, 10, COL_WHITE, 40, COL_WHITE, 76);
    lv_obj_remove_flag(ui.btnNav, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_flag(ui.btnNav, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ui.btnNav, on_nav_event, LV_EVENT_ALL, NULL);
    feedback_init(&ui.fbNav, ui.btnNav, HG_PERF_BTN_NAV);

    ui.btnNavIco = create_a8_icon(ui.btnNav, &img_icon_imu, COL_WHITE);
    lv_obj_set_pos(ui.btnNavIco, 7, 11);

    ui.btnNavLabel = create_label(ui.btnNav, &lv_font_montserrat_12, COL_WHITE, "Sensors >");
    lv_obj_set_pos(ui.btnNavLabel, 26, 12);
}

static void build_security_view(lv_obj_t *scr)
{
    ui.viewSecurity = create_plain_container(scr, 0, 44, 240, 276);

    /* 1. Hero Butler Status Card (10, 6, 220, 64) */
    ui.secHeroCard = create_glass_card(ui.viewSecurity, 10, 6, 220, 64, 12,
                                       COL_MINT_BG, 52, COL_MINT_BD, 104);

    ui.secHeroWord = create_label(ui.secHeroCard, &lv_font_montserrat_16, COL_WHITE, "STANDBY");
    lv_obj_set_pos(ui.secHeroWord, 12, 9);

    ui.secHeroBadge = create_glass_card(ui.secHeroCard, 110, 10, 50, 17, 6,
                                        COL_MINT_BG, 96, COL_MINT_BD, 140);
    lv_obj_set_size(ui.secHeroBadge, LV_SIZE_CONTENT, 17);
    lv_obj_set_style_pad_hor(ui.secHeroBadge, 5, 0);
    ui.secHeroBadgeLbl = create_label(ui.secHeroBadge, &lv_font_montserrat_10, COL_MINT_TEXT, "ARMED");
    lv_obj_center(ui.secHeroBadgeLbl);

    ui.secHeroSub = create_label(ui.secHeroCard, &lv_font_montserrat_10, COL_ICE_TEXT, "Monitoring");
    lv_obj_set_pos(ui.secHeroSub, 12, 41);
    lv_obj_set_width(ui.secHeroSub, 146);
    lv_label_set_long_mode(ui.secHeroSub, LV_LABEL_LONG_CLIP);

    ui.secHeroHalo = create_glass_card(ui.secHeroCard, 164, 10, 44, 44, LV_RADIUS_CIRCLE,
                                       COL_MINT_BG, 76, COL_MINT_BD, 150);
    ui.secHeroEmblem = create_a8_icon(ui.secHeroHalo, &img_emblem_standby, COL_WHITE);
    lv_obj_center(ui.secHeroEmblem);

    /* 2A. Left Bento Tile: Range (10, 78, 106, 82) */
    lv_obj_t *rangeTile = create_glass_card(ui.viewSecurity, 10, 78, 106, 82, 12,
                                            COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *usIco = create_a8_icon(rangeTile, &img_icon_ultrasonic, COL_WHITE);
    lv_obj_set_pos(usIco, 10, 10);
    lv_obj_t *usLbl = create_label(rangeTile, &lv_font_montserrat_10, COL_ICE_MUTED, "RANGE");
    lv_obj_set_pos(usLbl, 30, 12);

    ui.secDistVal = create_label(rangeTile, &lv_font_montserrat_22, COL_WHITE, "42.6");
    lv_obj_set_pos(ui.secDistVal, 10, 34);
    ui.secDistUnit = create_label(rangeTile, &lv_font_montserrat_10, COL_ICE_MUTED, "cm");

    ui.secDistBar = lv_bar_create(rangeTile);
    strip_obj(ui.secDistBar);
    lv_obj_set_pos(ui.secDistBar, 10, 68);
    lv_obj_set_size(ui.secDistBar, 86, 4);
    lv_bar_set_range(ui.secDistBar, 0, 1000);
    lv_obj_set_style_radius(ui.secDistBar, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui.secDistBar, 46, LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui.secDistBar, COL_WHITE, LV_PART_MAIN);
    lv_obj_set_style_radius(ui.secDistBar, 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(ui.secDistBar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui.secDistBar, COL_SKY, LV_PART_INDICATOR);

    lv_obj_t *tick = lv_obj_create(rangeTile);
    strip_obj(tick);
    lv_obj_set_pos(tick, 10 + (86 * 30) / 100, 66);
    lv_obj_set_size(tick, 2, 8);
    lv_obj_set_style_bg_opa(tick, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(tick, COL_CORAL, 0);

    /* 2B. Right Bento Tile: Door (124, 78, 106, 82) */
    lv_obj_t *doorTile = create_glass_card(ui.viewSecurity, 124, 78, 106, 82, 12,
                                           COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *doorIco = create_a8_icon(doorTile, &img_icon_door, COL_WHITE);
    lv_obj_set_pos(doorIco, 10, 10);
    lv_obj_t *doorLbl = create_label(doorTile, &lv_font_montserrat_10, COL_ICE_MUTED, "DOOR");
    lv_obj_set_pos(doorLbl, 30, 12);

    ui.secDoorState = create_label(doorTile, &lv_font_montserrat_14, COL_MINT, "Closed");
    lv_obj_set_pos(ui.secDoorState, 10, 36);
    ui.secDoorAngle = create_label(doorTile, &lv_font_montserrat_12, COL_ICE_TEXT, "+0.0\xC2\xB0");
    lv_obj_set_pos(ui.secDoorAngle, 10, 58);

    /* 3. Aux & Hardware IO Card (10, 168, 220, 50) */
    lv_obj_t *ioCard = create_glass_card(ui.viewSecurity, 10, 168, 220, 50, 10,
                                         COL_WHITE, 30, COL_WHITE, 56);
    lv_obj_set_style_clip_corner(ioCard, true, 0);

    lv_obj_t *hDiv = lv_obj_create(ioCard);
    strip_obj(hDiv);
    lv_obj_set_pos(hDiv, 0, 24);
    lv_obj_set_size(hDiv, 220, 1);
    lv_obj_set_style_bg_color(hDiv, COL_WHITE, 0);
    lv_obj_set_style_bg_opa(hDiv, 36, 0);

    lv_obj_t *vDiv = lv_obj_create(ioCard);
    strip_obj(vDiv);
    lv_obj_set_pos(vDiv, 110, 0);
    lv_obj_set_size(vDiv, 1, 50);
    lv_obj_set_style_bg_color(vDiv, COL_WHITE, 0);
    lv_obj_set_style_bg_opa(vDiv, 36, 0);

    lv_obj_t *pirIco = create_a8_icon(ioCard, &img_icon_pir, COL_ICE_MUTED);
    lv_obj_set_pos(pirIco, 8, 4);
    lv_obj_t *pirKey = create_label(ioCard, &lv_font_montserrat_10, COL_ICE_MUTED, "PIR");
    lv_obj_set_pos(pirKey, 27, 6);
    lv_obj_t *pirVal = create_label(ioCard, &lv_font_montserrat_10, COL_ICE_TEXT, "Pending");
    lv_obj_set_width(pirVal, 50);
    lv_obj_set_style_text_align(pirVal, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(pirVal, 52, 6);

    lv_obj_t *rfidIco = create_a8_icon(ioCard, &img_icon_rfid, COL_ICE_MUTED);
    lv_obj_set_pos(rfidIco, 118, 4);
    lv_obj_t *rfidKey = create_label(ioCard, &lv_font_montserrat_10, COL_ICE_MUTED, "RFID");
    lv_obj_set_pos(rfidKey, 137, 6);
    lv_obj_t *rfidVal = create_label(ioCard, &lv_font_montserrat_10, COL_ICE_TEXT, "Pending");
    lv_obj_set_width(rfidVal, 50);
    lv_obj_set_style_text_align(rfidVal, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(rfidVal, 162, 6);

    ui.secRedCell = create_plain_container(ioCard, 1, 25, 108, 24);
    ui.secRedIco = create_a8_icon(ui.secRedCell, &img_icon_led, COL_ICE_MUTED);
    lv_obj_set_pos(ui.secRedIco, 7, 4);
    ui.secRedText = create_label(ui.secRedCell, &lv_font_montserrat_10, COL_ICE_MUTED, "RED");
    lv_obj_set_pos(ui.secRedText, 26, 6);
    ui.secRedVal = create_label(ui.secRedCell, &lv_font_montserrat_10, COL_ICE_DIM, "OFF");
    lv_obj_align(ui.secRedVal, LV_ALIGN_RIGHT_MID, -8, 0);

    ui.secBzrCell = create_plain_container(ioCard, 111, 25, 108, 24);
    ui.secBzrIco = create_a8_icon(ui.secBzrCell, &img_icon_buzzer, COL_ICE_MUTED);
    lv_obj_set_pos(ui.secBzrIco, 7, 4);
    ui.secBzrText = create_label(ui.secBzrCell, &lv_font_montserrat_10, COL_ICE_MUTED, "BUZZER");
    lv_obj_set_pos(ui.secBzrText, 26, 6);
    ui.secBzrVal = create_label(ui.secBzrCell, &lv_font_montserrat_10, COL_ICE_DIM, "OFF");
    lv_obj_align(ui.secBzrVal, LV_ALIGN_RIGHT_MID, -8, 0);

    /* 4. Tactile Glass Action Buttons (10, 226, 106, 42) & (124, 226, 106, 42) */
    ui.btnTestAuth = create_glass_card(ui.viewSecurity, 10, 226, 106, 42, 10,
                                       COL_SKY, 76, COL_SKY_BD, 158);
    lv_obj_remove_flag(ui.btnTestAuth, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_flag(ui.btnTestAuth, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ui.btnTestAuth, on_test_auth_event, LV_EVENT_ALL, NULL);
    feedback_init(&ui.fbTestAuth, ui.btnTestAuth, HG_PERF_BTN_TEST_AUTH);
    ui.btnTestAuthLbl = create_label(ui.btnTestAuth, &lv_font_montserrat_12, COL_WHITE, "Test Auth");
    lv_obj_center(ui.btnTestAuthLbl);

    ui.btnClearAlarm = create_glass_card(ui.viewSecurity, 124, 226, 106, 42, 10,
                                         COL_WHITE, 20, COL_WHITE, 40);
    lv_obj_remove_flag(ui.btnClearAlarm, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(ui.btnClearAlarm, on_clear_alarm_event, LV_EVENT_ALL, NULL);
    feedback_init(&ui.fbClearAlarm, ui.btnClearAlarm, HG_PERF_BTN_CLEAR);
    ui.btnClearAlarmLbl = create_label(ui.btnClearAlarm, &lv_font_montserrat_12, COL_ICE_DIS, "Clear");
    lv_obj_center(ui.btnClearAlarmLbl);

    ui.secTouchLock = create_touch_lock_banner(ui.viewSecurity);
}

static void build_sensors_view(lv_obj_t *scr)
{
    ui.viewSensors = create_plain_container(scr, 0, 44, 240, 276);
    lv_obj_add_flag(ui.viewSensors, LV_OBJ_FLAG_HIDDEN);

    /* 1. HC-SR04 Glass Card (10, 6, 220, 54) */
    lv_obj_t *rangeCard = create_glass_card(ui.viewSensors, 10, 6, 220, 54, 12,
                                            COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *usIco = create_a8_icon(rangeCard, &img_icon_ultrasonic, COL_WHITE);
    lv_obj_set_pos(usIco, 10, 7);
    lv_obj_t *usKey = create_label(rangeCard, &lv_font_montserrat_10, COL_ICE_MUTED, "HC-SR04");
    lv_obj_set_pos(usKey, 30, 9);

    ui.senRangeBadge = create_glass_card(rangeCard, 150, 6, 60, 17, 6,
                                         COL_MINT_BG, 70, COL_MINT_BD, 130);
    lv_obj_set_size(ui.senRangeBadge, LV_SIZE_CONTENT, 17);
    lv_obj_set_style_pad_hor(ui.senRangeBadge, 6, 0);
    ui.senRangeBadgeLbl = create_label(ui.senRangeBadge, &lv_font_montserrat_10, COL_MINT_TEXT, "Ready");
    lv_obj_center(ui.senRangeBadgeLbl);
    lv_obj_align(ui.senRangeBadge, LV_ALIGN_TOP_RIGHT, -10, 6);

    ui.senDistCm = create_label(rangeCard, &lv_font_montserrat_18, COL_WHITE, "42.6 cm");
    lv_obj_set_pos(ui.senDistCm, 10, 26);

    ui.senDistMm = create_label(rangeCard, &lv_font_montserrat_10, COL_ICE_TEXT, "426 mm");
    lv_obj_align(ui.senDistMm, LV_ALIGN_TOP_RIGHT, -10, 27);

    ui.senMiniBar = lv_bar_create(rangeCard);
    strip_obj(ui.senMiniBar);
    lv_obj_set_pos(ui.senMiniBar, 134, 42);
    lv_obj_set_size(ui.senMiniBar, 76, 4);
    lv_bar_set_range(ui.senMiniBar, 0, 1000);
    lv_obj_set_style_radius(ui.senMiniBar, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui.senMiniBar, 46, LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui.senMiniBar, COL_WHITE, LV_PART_MAIN);
    lv_obj_set_style_radius(ui.senMiniBar, 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(ui.senMiniBar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui.senMiniBar, COL_SKY, LV_PART_INDICATOR);

    lv_obj_t *miniTick = lv_obj_create(rangeCard);
    strip_obj(miniTick);
    lv_obj_set_pos(miniTick, 134 + (76 * 30) / 100, 40);
    lv_obj_set_size(miniTick, 2, 8);
    lv_obj_set_style_bg_opa(miniTick, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(miniTick, COL_CORAL, 0);

    /* 2. MPU6050 Glass Card (10, 68, 220, 42) */
    lv_obj_t *imuCard = create_glass_card(ui.viewSensors, 10, 68, 220, 42, 10,
                                          COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *imuIco = create_a8_icon(imuCard, &img_icon_imu, COL_WHITE);
    lv_obj_set_pos(imuIco, 10, 7);
    lv_obj_t *imuKey = create_label(imuCard, &lv_font_montserrat_10, COL_ICE_MUTED, "MPU6050 0x68");
    lv_obj_set_pos(imuKey, 30, 9);

    ui.senImuStatus = create_label(imuCard, &lv_font_montserrat_10, COL_MINT, "Ready / Still");
    lv_obj_align(ui.senImuStatus, LV_ALIGN_TOP_RIGHT, -10, 9);

    ui.senCalBar = lv_bar_create(imuCard);
    strip_obj(ui.senCalBar);
    lv_obj_set_pos(ui.senCalBar, 10, 29);
    lv_obj_set_size(ui.senCalBar, 200, 4);
    lv_bar_set_range(ui.senCalBar, 0, 100);
    lv_obj_set_style_radius(ui.senCalBar, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui.senCalBar, 46, LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui.senCalBar, COL_WHITE, LV_PART_MAIN);
    lv_obj_set_style_radius(ui.senCalBar, 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(ui.senCalBar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui.senCalBar, COL_MINT, LV_PART_INDICATOR);

    /* 3. Three Independent Glass Attitude Tiles (10, 118, 220, 50) */
    lv_obj_t *t1 = create_glass_card(ui.viewSensors, 10, 118, 68, 50, 10, COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *k1 = create_label(t1, &lv_font_montserrat_10, COL_ICE_MUTED, "ROLL");
    lv_obj_align(k1, LV_ALIGN_TOP_MID, 0, 7);
    ui.senRollVal = create_label(t1, &lv_font_montserrat_14, COL_WHITE, "+0.0\xC2\xB0");
    lv_obj_align(ui.senRollVal, LV_ALIGN_BOTTOM_MID, 0, -8);

    lv_obj_t *t2 = create_glass_card(ui.viewSensors, 86, 118, 68, 50, 10, COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *k2 = create_label(t2, &lv_font_montserrat_10, COL_ICE_MUTED, "PITCH");
    lv_obj_align(k2, LV_ALIGN_TOP_MID, 0, 7);
    ui.senPitchVal = create_label(t2, &lv_font_montserrat_14, COL_WHITE, "+0.0\xC2\xB0");
    lv_obj_align(ui.senPitchVal, LV_ALIGN_BOTTOM_MID, 0, -8);

    ui.senTurnCell = create_glass_card(ui.viewSensors, 162, 118, 68, 50, 10, COL_WHITE, 36, COL_WHITE, 62);
    lv_obj_t *k3 = create_label(ui.senTurnCell, &lv_font_montserrat_10, COL_ICE_MUTED, "TURN");
    lv_obj_align(k3, LV_ALIGN_TOP_MID, 0, 7);
    ui.senTurnVal = create_label(ui.senTurnCell, &lv_font_montserrat_14, COL_WHITE, "+0.0\xC2\xB0");
    lv_obj_align(ui.senTurnVal, LV_ALIGN_BOTTOM_MID, 0, -8);

    /* 4. Darker Translucent Glass Raw 6-Axis Card (10, 176, 220, 44) */
    lv_obj_t *rawCard = create_glass_card(ui.viewSensors, 10, 176, 220, 44, 10,
                                          COL_GLASS_DARK, 115, COL_WHITE, 46);

    lv_obj_t *rh = create_label(rawCard, &lv_font_montserrat_10, COL_ICE_MUTED, "RAW");
    lv_obj_set_pos(rh, 8, 3);
    lv_obj_t *hx = create_label(rawCard, &lv_font_montserrat_10, COL_ICE_MUTED, "X");
    lv_obj_set_width(hx, 54);
    lv_obj_set_style_text_align(hx, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(hx, 36, 3);
    lv_obj_t *hy = create_label(rawCard, &lv_font_montserrat_10, COL_ICE_MUTED, "Y");
    lv_obj_set_width(hy, 54);
    lv_obj_set_style_text_align(hy, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(hy, 94, 3);
    lv_obj_t *hz = create_label(rawCard, &lv_font_montserrat_10, COL_ICE_MUTED, "Z");
    lv_obj_set_width(hz, 54);
    lv_obj_set_style_text_align(hz, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(hz, 152, 3);

    lv_obj_t *ra = create_label(rawCard, &lv_font_montserrat_10, COL_ICE_MUTED, "ACC");
    lv_obj_set_pos(ra, 8, 16);
    ui.rawAccX = create_label(rawCard, &lv_font_montserrat_10, COL_RAW_INK, "14");
    lv_obj_set_width(ui.rawAccX, 54);
    lv_obj_set_style_text_align(ui.rawAccX, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(ui.rawAccX, 36, 16);

    ui.rawAccY = create_label(rawCard, &lv_font_montserrat_10, COL_RAW_INK, "-28");
    lv_obj_set_width(ui.rawAccY, 54);
    lv_obj_set_style_text_align(ui.rawAccY, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(ui.rawAccY, 94, 16);

    ui.rawAccZ = create_label(rawCard, &lv_font_montserrat_10, COL_RAW_INK, "16384");
    lv_obj_set_width(ui.rawAccZ, 54);
    lv_obj_set_style_text_align(ui.rawAccZ, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(ui.rawAccZ, 152, 16);

    lv_obj_t *rg = create_label(rawCard, &lv_font_montserrat_10, COL_ICE_MUTED, "GYR");
    lv_obj_set_pos(rg, 8, 29);
    ui.rawGyrX = create_label(rawCard, &lv_font_montserrat_10, COL_RAW_INK, "0");
    lv_obj_set_width(ui.rawGyrX, 54);
    lv_obj_set_style_text_align(ui.rawGyrX, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(ui.rawGyrX, 36, 29);

    ui.rawGyrY = create_label(rawCard, &lv_font_montserrat_10, COL_RAW_INK, "-1");
    lv_obj_set_width(ui.rawGyrY, 54);
    lv_obj_set_style_text_align(ui.rawGyrY, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(ui.rawGyrY, 94, 29);

    ui.rawGyrZ = create_label(rawCard, &lv_font_montserrat_10, COL_RAW_INK, "2");
    lv_obj_set_width(ui.rawGyrZ, 54);
    lv_obj_set_style_text_align(ui.rawGyrZ, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(ui.rawGyrZ, 152, 29);

    /* 5. IMU Zero Glass Pill (10, 226, 220, 42) */
    ui.btnImuZero = create_glass_card(ui.viewSensors, 10, 226, 220, 42, 10,
                                      COL_WHITE, 52, COL_WHITE, 98);
    lv_obj_remove_flag(ui.btnImuZero, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_flag(ui.btnImuZero, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ui.btnImuZero, on_imu_zero_event, LV_EVENT_ALL, NULL);
    feedback_init(&ui.fbImuZero, ui.btnImuZero, HG_PERF_BTN_IMU_ZERO);
    ui.btnImuZeroLbl = create_label(ui.btnImuZero, &lv_font_montserrat_12, COL_WHITE, "Confirm Closed & Zero");
    lv_obj_center(ui.btnImuZeroLbl);

    ui.senTouchLock = create_touch_lock_banner(ui.viewSensors);
}

static void build_touch_view(lv_obj_t *scr)
{
    ui.viewTouch = create_plain_container(scr, 0, 44, 240, 276);
    lv_obj_add_flag(ui.viewTouch, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui.viewTouch, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ui.viewTouch, on_touch_bg_event, LV_EVENT_ALL, NULL);

    lv_obj_t *infoCard = create_glass_card(ui.viewTouch, 10, 6, 220, 38, 10,
                                           COL_WHITE, 36, COL_WHITE, 62);
    ui.touchCoordIco = create_a8_icon(infoCard, &img_icon_touch, COL_WHITE);
    lv_obj_set_pos(ui.touchCoordIco, 8, 11);
    ui.touchCoordLbl = create_label(infoCard, &lv_font_montserrat_10, COL_WHITE, "Touch ready");
    lv_obj_set_pos(ui.touchCoordLbl, 28, 12);

    ui.touchStatLbl = create_label(infoCard, &lv_font_montserrat_10, COL_ICE_TEXT, "KEY -- | TAPS 0");
    lv_obj_align(ui.touchStatLbl, LV_ALIGN_RIGHT_MID, -8, 0);

    /* Exact screen (10, 98) = view (10, 54) */
    for (int i = 0; i < 9; ++i)
    {
        char num[4];
        const int col = i % 3;
        const int row = i / 3;
        lv_obj_t *tile = create_glass_card(ui.viewTouch, 10 + col * 76, 54 + row * 68, 68, 60, 10,
                                           COL_WHITE, 38, COL_WHITE, 66);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(tile, on_touch_tile_event, LV_EVENT_ALL, (void *)(intptr_t)i);

        lv_snprintf(num, sizeof num, "%d", i + 1);
        ui.touchTileLbls[i] = create_label(tile, &lv_font_montserrat_18, COL_WHITE, num);
        lv_obj_center(ui.touchTileLbls[i]);
        ui.touchTiles[i] = tile;
    }

    ui.touchHintLbl = create_label(ui.viewTouch, &lv_font_montserrat_10, COL_ICE_DIM, "B1: 2-POINT X CALIBRATION");
    lv_obj_set_width(ui.touchHintLbl, 220);
    lv_obj_set_style_text_align(ui.touchHintLbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(ui.touchHintLbl, 10, 255);
}

static void build_calibration_view(lv_obj_t *scr)
{
    ui.viewCalibration = create_plain_container(scr, 0, 44, 240, 276);
    lv_obj_add_flag(ui.viewCalibration, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui.viewCalibration, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(ui.viewCalibration, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ui.viewCalibration, COL_DEEP_NAVY, 0);
    lv_obj_add_event_cb(ui.viewCalibration, on_cal_bg_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *calBg = lv_image_create(ui.viewCalibration);
    lv_image_set_src(calBg, &img_bg_silk);
    lv_obj_set_pos(calBg, 0, -44);
    lv_obj_remove_flag(calBg, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *card = create_glass_card(ui.viewCalibration, 10, 8, 220, 44, 10,
                                       COL_WHITE, 36, COL_WHITE, 62);
    ui.calStepTitle = create_label(card, &lv_font_montserrat_10, COL_WHITE, "X CALIBRATION 1/2");
    lv_obj_set_pos(ui.calStepTitle, 10, 7);
    ui.calStepCoords = create_label(card, &lv_font_montserrat_10, COL_SKY_BD, "(040, 168)");
    lv_obj_align(ui.calStepCoords, LV_ALIGN_TOP_RIGHT, -10, 7);
    ui.calStepSub = create_label(card, &lv_font_montserrat_10, COL_ICE_TEXT, "Tap and release left cross");
    lv_obj_set_pos(ui.calStepSub, 10, 24);

    /* 56x56 hit area centered on target cross */
    ui.calTarget = create_plain_container(ui.viewCalibration, 40 - 28, (168 - 44) - 28, 56, 56);
    lv_obj_add_flag(ui.calTarget, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ui.calTarget, on_cal_target_event, LV_EVENT_ALL, NULL);

    ui.calRing = lv_obj_create(ui.calTarget);
    strip_obj(ui.calRing);
    lv_obj_set_size(ui.calRing, 28, 28);
    lv_obj_center(ui.calRing);
    lv_obj_set_style_radius(ui.calRing, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ui.calRing, 48, 0);
    lv_obj_set_style_bg_color(ui.calRing, COL_WHITE, 0);
    lv_obj_set_style_border_width(ui.calRing, 1, 0);
    lv_obj_set_style_border_color(ui.calRing, COL_SKY_BD, 0);
    lv_obj_remove_flag(ui.calRing, LV_OBJ_FLAG_CLICKABLE);

    ui.calLineH = lv_obj_create(ui.calTarget);
    strip_obj(ui.calLineH);
    lv_obj_set_size(ui.calLineH, 20, 2);
    lv_obj_center(ui.calLineH);
    lv_obj_set_style_bg_opa(ui.calLineH, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ui.calLineH, COL_WHITE, 0);
    lv_obj_remove_flag(ui.calLineH, LV_OBJ_FLAG_CLICKABLE);

    ui.calLineV = lv_obj_create(ui.calTarget);
    strip_obj(ui.calLineV);
    lv_obj_set_size(ui.calLineV, 2, 20);
    lv_obj_center(ui.calLineV);
    lv_obj_set_style_bg_opa(ui.calLineV, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ui.calLineV, COL_WHITE, 0);
    lv_obj_remove_flag(ui.calLineV, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *dot = lv_obj_create(ui.calTarget);
    strip_obj(dot);
    lv_obj_set_size(dot, 4, 4);
    lv_obj_center(dot);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dot, COL_CORAL, 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
}

static void build_splash_view(lv_obj_t *scr)
{
    ui.viewSplash = create_plain_container(scr, 0, 0, 240, 320);
    lv_obj_add_flag(ui.viewSplash, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ui.viewSplash, on_splash_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bg = lv_image_create(ui.viewSplash);
    lv_image_set_src(bg, &img_bg_silk);
    lv_obj_set_pos(bg, 0, 0);
    lv_obj_remove_flag(bg, LV_OBJ_FLAG_CLICKABLE);

    /* 在共享底图上叠加启动图案所在的区域。 */
    lv_obj_t *patch = lv_image_create(ui.viewSplash);
    lv_image_set_src(patch, &img_splash_patch);
    lv_obj_set_pos(patch, HOMEGUARD_SPLASH_PATCH_X, HOMEGUARD_SPLASH_PATCH_Y);
    lv_obj_remove_flag(patch, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *wordmark = create_label(ui.viewSplash, &lv_font_montserrat_14, COL_WHITE, "HOMEGUARD F429");
    lv_obj_set_width(wordmark, 200);
    lv_obj_set_style_text_align(wordmark, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(wordmark, 20, 232);

    lv_obj_t *sub = create_label(ui.viewSplash, &lv_font_montserrat_10, COL_ICE_MUTED, "SMART HOME SECURITY");
    lv_obj_set_width(sub, 200);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(sub, 20, 251);

    ui.splashBar = lv_bar_create(ui.viewSplash);
    strip_obj(ui.splashBar);
    lv_obj_set_pos(ui.splashBar, 44, 270);
    lv_obj_set_size(ui.splashBar, 152, 3);
    lv_bar_set_range(ui.splashBar, 0, 100);
    lv_obj_set_style_radius(ui.splashBar, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui.splashBar, 46, LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui.splashBar, COL_WHITE, LV_PART_MAIN);
    lv_obj_set_style_radius(ui.splashBar, 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(ui.splashBar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui.splashBar, COL_SKY, LV_PART_INDICATOR);

    ui.splashStageLbl = create_label(ui.viewSplash, &lv_font_montserrat_10, COL_MINT, "BOOTING F429...");
    lv_obj_set_width(ui.splashStageLbl, 200);
    lv_obj_set_style_text_align(ui.splashStageLbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(ui.splashStageLbl, 20, 279);
}

/* =========================================================================
 * Public API
 * ========================================================================= */
void HomeGuardUi_Init(void)
{
    lv_obj_t *scr = lv_screen_active();
    memset(&ui, 0, sizeof ui);
    ui.page = HG_PAGE_SECURITY;
    ui.calStep = CAL_OFF;
    ui.touchReady = true;
    ui.testAuthEnabled = true;
    ui.buttonFeedbackAnim = (HOMEGUARD_BUTTON_FEEDBACK_ANIM != 0);
    ui.rangeStatus = HG_RANGE_PENDING;
    ui.lastTile = -1;
    ui.sec.door = HG_DOOR_UNKNOWN;

    strip_obj(scr);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(scr, COL_DEEP_NAVY, 0);

    lv_obj_t *bg = lv_image_create(scr);
    lv_image_set_src(bg, &img_bg_silk);
    lv_obj_set_pos(bg, 0, 0);
    lv_obj_remove_flag(bg, LV_OBJ_FLAG_CLICKABLE);

    build_header(scr);
    build_security_view(scr);
    build_sensors_view(scr);
    build_touch_view(scr);
    build_calibration_view(scr);
    build_splash_view(scr);

    refresh_all();
    HomeGuardUi_ReplaySplash();
}

void HomeGuardUi_SetRange(HomeGuardRangeStatus status, uint32_t distanceMm)
{
    const bool statusChanged = ui.rangeStatus != status;

    if (!statusChanged && (status != HG_RANGE_VALID || ui.distanceMm == distanceMm)) return;
    ui.rangeStatus = status;
    ui.distanceMm = distanceMm;
    if (ui.calStep != CAL_OFF) return;
    if (ui.page == HG_PAGE_SECURITY)
    {
        refresh_security_range(statusChanged);
    }
    else if (ui.page == HG_PAGE_SENSORS)
    {
        refresh_sensors_range(statusChanged);
    }
}

void HomeGuardUi_SetImu(const HomeGuardImuState *imu)
{
    const HomeGuardImuState previous = ui.imu;
    const bool firstReport = !ui.hasImuReport;

    if (imu == NULL) return;

    const bool onlineChanged = previous.online != imu->online;
    const bool validAngles = imu->online && imu->ready;
    const bool angleAvailabilityChanged = validAngles != (previous.online && previous.ready);
    const bool stateChanged = firstReport || onlineChanged || angleAvailabilityChanged ||
                              previous.needsReference != imu->needsReference;
    const bool progressChanged = imu->online && !imu->ready &&
                                 previous.calibrationPercent != imu->calibrationPercent;
    const bool turnChanged = validAngles && previous.turnTenths != imu->turnTenths;

    ui.imu = *imu;
    ui.hasImuReport = true;
    if (stateChanged || progressChanged)
    {
        refresh_status(false);
    }
    if (ui.calStep != CAL_OFF) return;
    if (ui.page == HG_PAGE_SECURITY)
    {
        if (stateChanged || turnChanged)
        {
            refresh_security_angle(stateChanged);
        }
    }
    else if (ui.page == HG_PAGE_SENSORS)
    {
        if (stateChanged || progressChanged ||
            (validAngles && previous.stationary != imu->stationary))
        {
            refresh_imu_status();
        }
        if (angleAvailabilityChanged || turnChanged ||
            (validAngles && (previous.rollTenths != imu->rollTenths ||
                             previous.pitchTenths != imu->pitchTenths)))
        {
            refresh_sensor_angles();
        }
        if (angleAvailabilityChanged)
        {
            refresh_sensor_turn_style();
        }
        if (onlineChanged ||
            (imu->online && (previous.ax != imu->ax || previous.ay != imu->ay ||
                             previous.az != imu->az || previous.gx != imu->gx ||
                             previous.gy != imu->gy || previous.gz != imu->gz)))
        {
            refresh_raw_axes();
        }
        if (stateChanged || progressChanged)
        {
            refresh_imu_zero();
        }
    }
}

void HomeGuardUi_SetSecurity(const HomeGuardSecurityState *sec)
{
    if (sec == NULL) return;

    const bool doorChanged = ui.sec.door != sec->door;
    const bool nearChanged = ui.sec.nearAlarm != sec->nearAlarm;
    const bool alarmChanged = ui.sec.doorAlarm != sec->doorAlarm;
    const bool authorizationChanged = ui.sec.authorizationSeconds != sec->authorizationSeconds;

    if (!doorChanged && !nearChanged && !alarmChanged && !authorizationChanged) return;
    ui.sec = *sec;
    refresh_status(false);
    if (ui.calStep != CAL_OFF) return;
    if (ui.page == HG_PAGE_SECURITY)
    {
        if (nearChanged && ui.rangeStatus == HG_RANGE_VALID) refresh_security_range(true);
        if (doorChanged) refresh_security_door();
        if (nearChanged || alarmChanged) refresh_security_io();
        if (doorChanged || alarmChanged || authorizationChanged) refresh_security_actions();
    }
    else if (ui.page == HG_PAGE_SENSORS)
    {
        if (nearChanged && ui.rangeStatus == HG_RANGE_VALID) refresh_sensors_range(true);
        if (doorChanged)
        {
            refresh_sensor_turn_style();
            refresh_imu_zero();
        }
    }
}

void HomeGuardUi_SetTouchReady(bool ready)
{
    if (ui.touchReady == ready) return;
    ui.touchReady = ready;
    if (!ready)
    {
        ui.calStep = CAL_OFF;
    }
    refresh_all();
}

void HomeGuardUi_SetTestAuthEnabled(bool enabled)
{
    if (ui.testAuthEnabled == enabled) return;
    ui.testAuthEnabled = enabled;
    if (ui.calStep == CAL_OFF && ui.page == HG_PAGE_SECURITY)
    {
        refresh_security_actions();
    }
}

void HomeGuardUi_SetPage(HomeGuardPage page)
{
    ui.page = page;
    ui.calStep = CAL_OFF;
    refresh_all();
}

void HomeGuardUi_StartCalibration(void)
{
    if (!ui.touchReady) return;
    ui.calStep = CAL_LEFT;
    ui.calError = false;
    HomeGuardUi_SkipSplash();
    refresh_all();
}

void HomeGuardUi_ShowBoardCalibration(uint8_t step, bool pressed, bool rejected)
{
    const CalStep previous = ui.calStep;

    ui.calStep = (CalStep)step;
    ui.calError = rejected;
    if (ui.calStep == CAL_OFF)
    {
        ui.calibratedOnce = true;
    }
    else if (previous == CAL_OFF)
    {
        HomeGuardUi_SkipSplash();
    }
    sync_cal_target_visual(pressed);
    if (ui.calStep != previous)
    {
        refresh_all();
    }
    else
    {
        refresh_calibration_overlay();
    }
    if (rejected)
    {
        lv_label_set_text(ui.calStepSub, "Points too close. Try again");
    }
}

void HomeGuardUi_ReplaySplash(void)
{
    if (ui.splashTimer != NULL)
    {
        lv_timer_delete(ui.splashTimer);
        ui.splashTimer = NULL;
    }
    ui.splashStep = 0U;
    lv_bar_set_value(ui.splashBar, 8, LV_ANIM_OFF);
    lv_label_set_text(ui.splashStageLbl, "BOOTING F429...");
    lv_obj_remove_flag(ui.viewSplash, LV_OBJ_FLAG_HIDDEN);
    ui.splashTimer = lv_timer_create(on_splash_timer, 320U, NULL);
}

void HomeGuardUi_SkipSplash(void)
{
    if (ui.splashTimer != NULL)
    {
        lv_timer_delete(ui.splashTimer);
        ui.splashTimer = NULL;
    }
    lv_obj_add_flag(ui.viewSplash, LV_OBJ_FLAG_HIDDEN);
}

HomeGuardUiAction HomeGuardUi_TakeAction(void)
{
    HomeGuardUiAction action = ui.pendingAction;
    ui.pendingAction = HG_ACTION_NONE;
    return action;
}

void HomeGuardUi_SetButtonFeedbackAnim(bool enabled)
{
    ui.buttonFeedbackAnim = enabled;
    if (!enabled)
    {
        ButtonFeedback *allBtns[4] = {
            &ui.fbNav, &ui.fbTestAuth, &ui.fbClearAlarm, &ui.fbImuZero
        };
        for (int i = 0; i < 4; ++i)
        {
            if (!allBtns[i]->pressed && allBtns[i]->level != 0U)
            {
                lv_anim_delete(allBtns[i], feedback_anim_exec_cb);
                allBtns[i]->level = 0U;
                feedback_apply_style(allBtns[i]);
            }
        }
    }
}

bool HomeGuardUi_GetButtonFeedbackAnim(void)
{
    return ui.buttonFeedbackAnim;
}

HomeGuardPage HomeGuardUi_GetPage(void)
{
    return ui.page;
}
