#ifndef HOMEGUARD_APP_CONFIG_H
#define HOMEGUARD_APP_CONFIG_H
#include <stdbool.h>

/* 应用参数。距离为毫米，角度为 0.1 度，时间为毫秒。 */
#define RANGE_ALERT_THRESHOLD_MM    300U
#define DOOR_OPEN_TENTHS            150
#define DOOR_CLOSED_TENTHS          80
#define AUTHORIZATION_MS            4000U
#define BUZZER_ACTIVE_HIGH          true
#define DOOR_ALARM_BEEP_MS          120U
#define DOOR_ALARM_PAUSE_MS         1000U
#define RANGE_INTERVAL_MS           120U
#define IMU_INTERVAL_MS             20U
#define IMU_REPORT_MS               200U
#define IMU_RETRY_MS                1000U
#define MAX_SAMPLE_GAP_MS           100U
#define HG_SENSOR_PERIOD_MS         10U
#define HG_BUS_WAIT_MS              5U
#define HG_COMMAND_TTL_MS           250U

#if DOOR_CLOSED_TENTHS >= DOOR_OPEN_TENTHS || AUTHORIZATION_MS > 4000U
#error Check door hysteresis and v1 authorization range
#endif
#if IMU_INTERVAL_MS < HG_SENSOR_PERIOD_MS || IMU_INTERVAL_MS >= MAX_SAMPLE_GAP_MS
#error Check IMU sampling period
#endif
#endif
