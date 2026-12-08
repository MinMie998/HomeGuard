#include "security.h"

#include <stddef.h>

#include "buzzer.h"
#include "stm32f429i_discovery.h"

#define RANGE_ALERT_THRESHOLD_MM 300U
#define DOOR_OPEN_TENTHS          150
#define DOOR_CLOSED_TENTHS         80
#define AUTHORIZATION_MS         4000U
#define BUZZER_ACTIVE_HIGH       true
#define DOOR_ALARM_BEEP_MS        120U
#define DOOR_ALARM_PAUSE_MS      1000U

static SecurityStatus state;
static bool authorizationPending;
static uint32_t authorizedAt;
static bool redLedOn;

static void ApplyRedLed(void)
{
    const bool on = state.nearAlarm || state.doorAlarm;

    if (on != redLedOn)
    {
        redLedOn = on;
        if (on)
        {
            STM_EVAL_LEDOn(LED4);
        }
        else
        {
            STM_EVAL_LEDOff(LED4);
        }
    }
}

static void SetDoorAlarm(bool on)
{
    if (on != state.doorAlarm)
    {
        state.doorAlarm = on;
        if (on)
        {
            Buzzer_StartRepeating(DOOR_ALARM_BEEP_MS, DOOR_ALARM_PAUSE_MS);
        }
        else
        {
            Buzzer_SetEnabled(false);
        }
        ApplyRedLed();
    }
}

static uint32_t AuthorizationRemaining(uint32_t now)
{
    if (authorizationPending)
    {
        const uint32_t elapsed = now - authorizedAt;

        if (elapsed < AUTHORIZATION_MS)
        {
            return AUTHORIZATION_MS - elapsed;
        }
        authorizationPending = false;
    }
    return 0U;
}

void Security_Init(void)
{
    state.door = SECURITY_DOOR_UNKNOWN;
    state.nearAlarm = false;
    state.doorAlarm = false;
    state.authorizationSeconds = 0U;
    authorizationPending = false;
    redLedOn = false;
    STM_EVAL_LEDInit(LED4);
    STM_EVAL_LEDOff(LED4);
    Buzzer_Init(BUZZER_ACTIVE_HIGH);
}

void Security_UpdateRange(HcSr04Result result, uint32_t distanceMm)
{
    if (result != HC_SR04_PENDING)
    {
        state.nearAlarm = result == HC_SR04_VALID && distanceMm <= RANGE_ALERT_THRESHOLD_MM;
        ApplyRedLed();
    }
}

void Security_UpdateImu(const ImuMotion *motion, uint32_t now)
{
    int32_t turn;

    if (motion == NULL || motion->needsReference || !motion->ready)
    {
        state.door = SECURITY_DOOR_UNKNOWN;
        authorizationPending = false;
        /* 传感器掉线不能自动解除已经触发的声光告警。 */
        return;
    }

    turn = motion->turnTenths;

    /* 开门和关门使用不同的阈值，防止角度在边界附近抖动。 */
    if (turn >= -DOOR_CLOSED_TENTHS && turn <= DOOR_CLOSED_TENTHS)
    {
        state.door = SECURITY_DOOR_CLOSED;
    }
    else if ((turn >= DOOR_OPEN_TENTHS || turn <= -DOOR_OPEN_TENTHS) &&
             (state.door == SECURITY_DOOR_CLOSED || state.door == SECURITY_DOOR_UNKNOWN))
    {
        if (AuthorizationRemaining(now) != 0U)
        {
            state.door = SECURITY_DOOR_AUTHORIZED;
            authorizationPending = false;
        }
        else
        {
            state.door = SECURITY_DOOR_FORCED;
            SetDoorAlarm(true);
        }
    }
}

bool Security_CanZeroImu(void)
{
    /* 已失去门角参考时，允许重新确认关门。归零期间保留已锁存的告警。 */
    return state.door == SECURITY_DOOR_UNKNOWN || state.door == SECURITY_DOOR_CLOSED;
}

void Security_GrantDoorAuthorization(uint32_t now)
{
    if (state.door == SECURITY_DOOR_CLOSED && !state.doorAlarm)
    {
        authorizationPending = true;
        authorizedAt = now;
    }
}

void Security_ClearDoorAlarm(void)
{
    if (state.door == SECURITY_DOOR_CLOSED)
    {
        SetDoorAlarm(false);
    }
}

void Security_GetStatus(uint32_t now, SecurityStatus *status)
{
    const uint32_t remaining = AuthorizationRemaining(now);

    *status = state;
    status->authorizationSeconds = (uint8_t)((remaining + 999U) / 1000U);
}
