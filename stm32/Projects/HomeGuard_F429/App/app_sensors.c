#include "app_sensors.h"

#include <stddef.h>

#include "hc_sr04.h"
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
#include "homeguard_perf.h"
#endif
#include "imu_motion.h"
#include "mpu6050.h"
#include "screen.h"
#include "security.h"
#include "stm32f4xx_it.h"
#include "telemetry.h"

#ifdef HOMEGUARD_USE_FREERTOS
#include "homeguard_rtos.h"
#define Screen_SetRange Ui_PostRange
#define Screen_SetImu Ui_PostImu
#define Telemetry_Event Comm_PostEvent
#define Telemetry_ImuBias Comm_PostBias
#define Telemetry_Range Comm_PostRange
#define Telemetry_Imu Comm_PostImu
#endif

#define RANGE_INTERVAL_MS  120U
#define IMU_INTERVAL_MS     20U
#define IMU_REPORT_MS      200U
#define IMU_RETRY_MS      1000U

static void UpdateRange(uint32_t now)
{
    static uint32_t lastTrigger;
    static bool pending;
    uint32_t distanceMm = 0U;
    HcSr04Result result;

    /* 触发和回波读取分两步，等待回波时主循环继续处理触摸。 */
    if (!pending)
    {
        if (now - lastTrigger >= RANGE_INTERVAL_MS)
        {
            lastTrigger = now;
            HcSr04_Start();
            pending = true;
        }
        return;
    }

    result = HcSr04_Read(&distanceMm);
    if (result == HC_SR04_PENDING)
    {
        return;
    }
    pending = false;
    Security_UpdateRange(result, distanceMm);
    Screen_SetRange(result, distanceMm);
    Telemetry_Range(result, distanceMm);
}

static void UpdateImu(uint32_t now, bool zeroRequested)
{
    static uint32_t lastPoll;
    static uint32_t lastReport;
    static bool ready;
    static bool calibrated;
    static bool unavailableReported;
#ifdef HOMEGUARD_USE_FREERTOS
    static bool pendingZero;
    static uint32_t zeroAt;
#endif
    Mpu6050Sample sample;
    const ImuMotion *motion;
    /* 掉线后降低重试频率，避免频繁占用触摸共用的 I²C。 */
    const uint32_t interval = ready ? IMU_INTERVAL_MS : IMU_RETRY_MS;

#ifdef HOMEGUARD_USE_FREERTOS
    /* 总线短暂繁忙时保留归零操作，超时后不再执行旧请求。 */
    if (zeroRequested && ready)
    {
        pendingZero = true;
        zeroAt = now;
    }
    zeroRequested = pendingZero && ready && now - zeroAt <= 250U;
#endif
    if (now - lastPoll < interval && !(zeroRequested && ready))
    {
        return;
    }
    /* 总线忙时保留上次有效数据，下个周期重试。 */
#ifdef HOMEGUARD_USE_FREERTOS
    if (!Bus_Take())
    {
        if (ready && now - lastPoll > 100U)
        {
            ImuMotion_InvalidateReference();
            Security_UpdateImu(NULL, now);
            Screen_SetImu(NULL, NULL);
            Telemetry_Event(TELEMETRY_IMU_READ_FAILED);
            ready = calibrated = pendingZero = false;
            unavailableReported = true;
            lastPoll = now;
        }
        return;
    }
    pendingZero = false;
    /* 补偿正常调度抖动，不在掉线或长时间阻塞后追赶历史采样。 */
    if (ready && !zeroRequested && now - lastPoll < interval + 10U)
        lastPoll += interval;
    else
#endif
        lastPoll = now;
    if (!ready)
    {
        ready = Mpu6050_Init();
#ifdef HOMEGUARD_USE_FREERTOS
        Bus_Give();
#endif
        if (ready)
        {
            lastReport = now - IMU_REPORT_MS;
            Telemetry_Event(TELEMETRY_IMU_FOUND);
            unavailableReported = false;
        }
        else
        {
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
            HomeGuardPerf_ResetImuBaseline();
#endif
            if (!unavailableReported)
            {
                ImuMotion_InvalidateReference();
                Screen_SetImu(NULL, NULL);
                unavailableReported = true;
            }
            Telemetry_Event(TELEMETRY_IMU_UNAVAILABLE);
        }
    }
    else
    {
        const bool success = Mpu6050_Read(&sample);
#ifdef HOMEGUARD_USE_FREERTOS
        Bus_Give();
#endif
        if (success)
        {
            const uint32_t sampledAt = SystemTick_GetMilliseconds();

#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
            HomeGuardPerf_RecordImuSample(sampledAt);
#ifdef HOMEGUARD_USE_FREERTOS
            Diag_Record(1U, sampledAt, 0U);
#endif
#endif
            if (zeroRequested && Security_CanZeroImu())
            {
                ImuMotion_BeginReference();
                calibrated = false;
                lastReport = now - IMU_REPORT_MS;
                Telemetry_Event(TELEMETRY_IMU_ZERO_REQUESTED);
            }
            motion = ImuMotion_Update(&sample, sampledAt);
            Security_UpdateImu(motion, sampledAt);
            if (motion->ready != calibrated)
            {
                calibrated = motion->ready;
                lastReport = now - IMU_REPORT_MS;
                if (calibrated)
                {
                    Telemetry_ImuBias(motion);
                }
            }
            if (now - lastReport >= IMU_REPORT_MS)
            {
                lastReport = now;
                Screen_SetImu(&sample, motion);
                Telemetry_Imu(&sample, motion);
            }
        }
        else
        {
#if defined(HOMEGUARD_PERF_MONITOR) && HOMEGUARD_PERF_MONITOR
            HomeGuardPerf_ResetImuBaseline();
#endif
            ImuMotion_InvalidateReference();
            Security_UpdateImu(NULL, now);
            Screen_SetImu(NULL, NULL);
            Telemetry_Event(TELEMETRY_IMU_READ_FAILED);
            ready = false;
            calibrated = false;
            unavailableReported = true;
        }
    }
}

void AppSensors_Init(void)
{
    HcSr04_Init();
    /* 首次上电按课程流程保持门关闭。掉线后须由操作者重新确认。 */
    ImuMotion_BeginReference();
}

void AppSensors_Update(uint32_t now, bool zeroRequested)
{
    UpdateRange(now);
    UpdateImu(now, zeroRequested);
}
