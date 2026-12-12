#ifndef HOMEGUARD_SECURITY_H
#define HOMEGUARD_SECURITY_H

#include "hc_sr04.h"
#include "imu_motion.h"

/* 课程演示的触屏授权入口。接入实际读卡器后可关闭。 */
#ifndef HOMEGUARD_ENABLE_TEST_AUTH
#define HOMEGUARD_ENABLE_TEST_AUTH 1
#endif

typedef enum
{
    SECURITY_DOOR_UNKNOWN,
    SECURITY_DOOR_CLOSED,
    SECURITY_DOOR_AUTHORIZED,
    SECURITY_DOOR_FORCED
} SecurityDoorState;

typedef struct
{
    SecurityDoorState door;
    bool nearAlarm;
    bool doorAlarm;
    uint8_t authorizationSeconds;
} SecurityStatus;

void Security_Init(void);
void Security_UpdateRange(HcSr04Result result, uint32_t distanceMm);
/* 掉线或门角参考无效时，门状态视为未知。 */
void Security_UpdateImu(const ImuMotion *motion, uint32_t now);
bool Security_CanZeroImu(void);
/* 与遥测 07 的结果码一致。1 保留给旧固件的名单命中。 */
typedef enum
{
    SECURITY_CARD_DENIED = 0,
    SECURITY_GRANTED = 2,
    SECURITY_NO_REFERENCE = 3,
    SECURITY_NOT_CLOSED = 4,
    SECURITY_ALARM_LATCHED = 5
} SecurityGrantResult;
SecurityGrantResult Security_GrantDoorAuthorization(uint32_t now);
void Security_ClearDoorAlarm(void);
void Security_GetStatus(uint32_t now, SecurityStatus *status);

#endif
