#include <assert.h>
#include <stdio.h>
#include "security.h"
#include "buzzer.h"
#include "stm32f429i_discovery.h"

static bool red, repeating;
void STM_EVAL_LEDInit(int led) { assert(led == LED4); }
void STM_EVAL_LEDOn(int led) { assert(led == LED4); red = true; }
void STM_EVAL_LEDOff(int led) { assert(led == LED4); red = false; }
void Buzzer_Init(bool high) { assert(high); }
void Buzzer_SetEnabled(bool value) { repeating = value; }
void Buzzer_StartRepeating(uint32_t on, uint32_t off)
{
    assert(on == 120 && off == 1000);
    repeating = true;
}

int main(void)
{
    ImuMotion motion = {0};
    SecurityStatus status;
    motion.ready = true;
    Security_Init();
    assert(Security_GrantDoorAuthorization(0) == SECURITY_NO_REFERENCE);
    Security_UpdateRange(HC_SR04_VALID, 300);
    assert(red && !repeating);
    Security_UpdateRange(HC_SR04_NO_ECHO, 0);
    assert(!red);
    Security_UpdateImu(&motion, UINT32_MAX - 2000);
    assert(Security_GrantDoorAuthorization(UINT32_MAX - 1999) == SECURITY_GRANTED);
    Security_GetStatus(0, &status);
    assert(status.authorizationSeconds == 2);
    motion.turnTenths = 150;
    Security_UpdateImu(&motion, 1999);
    Security_GetStatus(1999, &status);
    assert(status.door == SECURITY_DOOR_AUTHORIZED && !status.authorizationSeconds);
    assert(Security_GrantDoorAuthorization(1999) == SECURITY_NOT_CLOSED);
    motion.turnTenths = 80;
    Security_UpdateImu(&motion, 2000);
    Security_GrantDoorAuthorization(2000);
    motion.turnTenths = -150;
    Security_UpdateImu(&motion, 6000);
    Security_GetStatus(6000, &status);
    assert(status.door == SECURITY_DOOR_FORCED && repeating && red);
    Security_UpdateImu(NULL, 6001);
    Security_ClearDoorAlarm();
    assert(red && repeating);
    motion.turnTenths = 0;
    Security_UpdateImu(&motion, 6002);
    assert(Security_GrantDoorAuthorization(6002) == SECURITY_ALARM_LATCHED);
    Security_ClearDoorAlarm();
    assert(!red && !repeating);
    Security_GrantDoorAuthorization(6003);
    Security_UpdateImu(NULL, 6004);
    Security_GetStatus(6004, &status);
    assert(!status.authorizationSeconds && status.door == SECURITY_DOOR_UNKNOWN);
    puts("PASS: range, wrap, authorization, expiry, alarm latch and reference loss");
    return 0;
}
