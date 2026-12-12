#ifndef HOMEGUARD_BUZZER_H
#define HOMEGUARD_BUZZER_H

#include <stdbool.h>
#include <stdint.h>

/* activeHigh 取决于蜂鸣器驱动电路。初始化后输出为关闭电平。 */
void Buzzer_Init(bool activeHigh);
/* 设置持续鸣响或关闭，同时取消已安排的响停模式。 */
void Buzzer_SetEnabled(bool enabled);
/* 播放一次提示音。单位为毫秒，0 取消提示音，告警期间忽略。 */
void Buzzer_PlayFor(uint32_t durationMs);
/* 立即开始交替响停，直到关闭。系统节拍启动后调用，两段时长均以毫秒计且须大于 0。 */
void Buzzer_StartRepeating(uint32_t onMs, uint32_t offMs);
/* 在主循环中传入当前系统毫秒计数。 */
bool Buzzer_IsSounding(void);
void Buzzer_Update(uint32_t now);

#endif
