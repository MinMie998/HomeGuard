#ifndef HOMEGUARD_UI_H
#define HOMEGUARD_UI_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef HOMEGUARD_BUTTON_FEEDBACK_ANIM
#define HOMEGUARD_BUTTON_FEEDBACK_ANIM 1
#endif

typedef enum
{
    HG_RANGE_PENDING = 0,
    HG_RANGE_VALID,
    HG_RANGE_NO_ECHO,
    HG_RANGE_OUT_OF_RANGE
} HomeGuardRangeStatus;

typedef enum
{
    HG_DOOR_UNKNOWN = 0,
    HG_DOOR_CLOSED,
    HG_DOOR_AUTHORIZED,
    HG_DOOR_FORCED
} HomeGuardDoorState;

typedef struct
{
    HomeGuardDoorState door;
    bool nearAlarm;
    bool doorAlarm;
    uint8_t authorizationSeconds;
} HomeGuardSecurityState;

typedef struct
{
    bool online;
    bool ready;
    bool stationary;
    bool needsReference;
    uint8_t calibrationPercent;
    int32_t rollTenths;
    int32_t pitchTenths;
    int32_t turnTenths;
    int16_t ax;
    int16_t ay;
    int16_t az;
    int16_t gx;
    int16_t gy;
    int16_t gz;
} HomeGuardImuState;

typedef enum
{
    HG_ACTION_NONE = 0,
    HG_ACTION_TEST_AUTH,
    HG_ACTION_CLEAR_ALARM,
    HG_ACTION_IMU_ZERO
} HomeGuardUiAction;

typedef enum
{
    HG_PAGE_SECURITY = 0,
    HG_PAGE_SENSORS,
    HG_PAGE_TOUCH
} HomeGuardPage;

void HomeGuardUi_Init(void);
void HomeGuardUi_SetRange(HomeGuardRangeStatus status, uint32_t distanceMm);
void HomeGuardUi_SetImu(const HomeGuardImuState *imu);
void HomeGuardUi_SetSecurity(const HomeGuardSecurityState *sec);
void HomeGuardUi_SetTouchReady(bool ready);
void HomeGuardUi_SetTestAuthEnabled(bool enabled);
void HomeGuardUi_SetPage(HomeGuardPage page);
void HomeGuardUi_StartCalibration(void);
/* 板端校准由触摸驱动采样。step 为 1/2 表示左右校准点，0 表示校准完成。 */
void HomeGuardUi_ShowBoardCalibration(uint8_t step, bool pressed, bool rejected);
void HomeGuardUi_ReplaySplash(void);
void HomeGuardUi_SkipSplash(void);
HomeGuardUiAction HomeGuardUi_TakeAction(void);
void HomeGuardUi_SetButtonFeedbackAnim(bool enabled);
bool HomeGuardUi_GetButtonFeedbackAnim(void);
HomeGuardPage HomeGuardUi_GetPage(void);

#ifdef __cplusplus
}
#endif

#endif /* HOMEGUARD_UI_H */
