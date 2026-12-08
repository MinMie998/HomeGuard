#ifndef HOMEGUARD_PERF_H
#define HOMEGUARD_PERF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    HG_PERF_BTN_NAV = 0,
    HG_PERF_BTN_TEST_AUTH,
    HG_PERF_BTN_CLEAR,
    HG_PERF_BTN_IMU_ZERO,
    HG_PERF_BTN_COUNT
} HomeGuardPerfBtnId;

typedef uint32_t (*HomeGuardPerfTimeUsFn)(void);

typedef enum
{
    HG_SYSMON_OFF = 0,
    HG_SYSMON_TOP,
    HG_SYSMON_BOTTOM
} HomeGuardPerfSysmonMode;

#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR

#define HG_PERF_BTN_SAMPLE_CAP 64U

typedef struct
{
    uint32_t sampleCount;
    uint32_t lastUs;
    uint32_t minUs;
    uint32_t maxUs;
    uint64_t sumUs;
    uint32_t samples[HG_PERF_BTN_SAMPLE_CAP];
    uint32_t sampleWriteIdx;
} HomeGuardPerfBtnStats;

typedef struct
{
    /* Display / render / flush metrics */
    uint32_t refrCount;
    uint32_t renderCount;
    uint32_t flushCount;
    uint64_t totalFlushBytes;
    uint32_t maxSingleFlushBytes;
    uint64_t renderSumUs;
    uint32_t renderMaxUs;
    uint64_t flushSumUs;
    uint32_t flushMaxUs;
    uint64_t flushCopySumUs;
    uint32_t flushCopyMaxUs;
    uint32_t frameMaxUs;

    /* Page switch metrics (kept separate from button highlight latency) */
    uint32_t pageSwitchCount;
    uint32_t pageSwitchLastUs;
    uint32_t pageSwitchMaxUs;
    uint32_t pageSwitchLastBytes;
    uint32_t pageSwitchMaxBytes;

    /* 1-second sliding window counters */
    uint32_t windowStartMs;
    uint32_t windowRefrCount;
    uint32_t windowFlushCount;
    uint32_t windowFlushBytes;
    uint32_t windowRenderUs;
    uint32_t windowFlushUs;

    /* Per-button press -> first intersecting flush commit latency */
    HomeGuardPerfBtnStats buttons[HG_PERF_BTN_COUNT];

    /* IMU sampling interval metrics */
    bool imuHasPrev;
    uint32_t imuLastSampleMs;
    uint32_t imuSampleCount;
    uint32_t imuLastIntervalMs;
    uint32_t imuMaxIntervalMs;
    uint32_t imuOver100MsCount;

    /* Latest LVGL heap snapshot */
    uint32_t memUsedBytes;
    uint32_t memMaxUsedBytes;
    uint8_t memUsedPct;
    uint8_t memFragPct;
} HomeGuardPerfStats;

extern HomeGuardPerfStats g_homeguardPerf;

void HomeGuardPerf_AttachDisplay(lv_display_t *disp, HomeGuardPerfTimeUsFn timeUsFn);
void HomeGuardPerf_Reset(uint32_t nowMs);
void HomeGuardPerf_SetSysmonMode(lv_display_t *disp, HomeGuardPerfSysmonMode mode);
void HomeGuardPerf_SetSysmonVisible(lv_display_t *disp, bool visible);
void HomeGuardPerf_RecordFlushCopy(const lv_area_t *area, uint32_t copyUs);
void HomeGuardPerf_RecordImuSample(uint32_t sampleMs);
void HomeGuardPerf_ResetImuBaseline(void);
void HomeGuardPerf_NotifyButtonPressed(HomeGuardPerfBtnId btnId, const lv_area_t *area);
void HomeGuardPerf_NotifyButtonCancelled(HomeGuardPerfBtnId btnId);
void HomeGuardPerf_NotifyPageSwitchBegin(void);
void HomeGuardPerf_SnapshotMemory(void);
bool HomeGuardPerf_PollWindowReport(uint32_t nowMs, char *buf, size_t bufSize);

#else /* HOMEGUARD_PERF_MONITOR == 0 */

static inline void HomeGuardPerf_AttachDisplay(lv_display_t *disp, HomeGuardPerfTimeUsFn timeUsFn)
{
    (void)disp;
    (void)timeUsFn;
}

static inline void HomeGuardPerf_Reset(uint32_t nowMs)
{
    (void)nowMs;
}

static inline void HomeGuardPerf_SetSysmonMode(lv_display_t *disp, HomeGuardPerfSysmonMode mode)
{
    (void)disp;
    (void)mode;
}

static inline void HomeGuardPerf_SetSysmonVisible(lv_display_t *disp, bool visible)
{
    (void)disp;
    (void)visible;
}

static inline void HomeGuardPerf_RecordFlushCopy(const lv_area_t *area, uint32_t copyUs)
{
    (void)area;
    (void)copyUs;
}

static inline void HomeGuardPerf_RecordImuSample(uint32_t sampleMs)
{
    (void)sampleMs;
}

static inline void HomeGuardPerf_ResetImuBaseline(void)
{
}

static inline void HomeGuardPerf_NotifyButtonPressed(HomeGuardPerfBtnId btnId, const lv_area_t *area)
{
    (void)btnId;
    (void)area;
}

static inline void HomeGuardPerf_NotifyButtonCancelled(HomeGuardPerfBtnId btnId)
{
    (void)btnId;
}

static inline void HomeGuardPerf_NotifyPageSwitchBegin(void)
{
}

static inline void HomeGuardPerf_SnapshotMemory(void)
{
}

static inline bool HomeGuardPerf_PollWindowReport(uint32_t nowMs, char *buf, size_t bufSize)
{
    (void)nowMs;
    (void)buf;
    (void)bufSize;
    return false;
}

#endif /* HOMEGUARD_PERF_MONITOR */

#ifdef __cplusplus
}
#endif

#endif /* HOMEGUARD_PERF_H */
