#include "buzzer.h"

#include "stm32f4xx.h"
#include "stm32f4xx_it.h"

typedef enum
{
    BUZZER_IDLE,
    BUZZER_CONTINUOUS,
    BUZZER_ONE_SHOT,
    BUZZER_REPEATING
} BuzzerMode;

static bool buzzerActiveHigh;
static bool sounding;
static BuzzerMode mode;
static uint32_t phaseStartedAt;
static uint32_t onDurationMs;
static uint32_t offDurationMs;

static void WriteOutput(bool enabled)
{
    sounding = enabled;
    GPIO_WriteBit(GPIOB, GPIO_Pin_7, (enabled == buzzerActiveHigh) ? Bit_SET : Bit_RESET);
}

void Buzzer_Init(bool activeHigh)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB, ENABLE);

    /* 先写关闭电平，再切换 PB7 为输出，避免初始化时误鸣。 */
    buzzerActiveHigh = activeHigh;
    Buzzer_SetEnabled(false);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_Init(GPIOB, &gpio);
}

void Buzzer_SetEnabled(bool enabled)
{
    mode = enabled ? BUZZER_CONTINUOUS : BUZZER_IDLE;
    WriteOutput(enabled);
}

void Buzzer_PlayFor(uint32_t durationMs)
{
    /* 告警期间优先保持当前响法。 */
    if (mode == BUZZER_CONTINUOUS || mode == BUZZER_REPEATING)
    {
        return;
    }
    if (durationMs == 0U)
    {
        Buzzer_SetEnabled(false);
        return;
    }

    mode = BUZZER_ONE_SHOT;
    phaseStartedAt = SystemTick_GetMilliseconds();
    onDurationMs = durationMs;
    WriteOutput(true);
}

void Buzzer_StartRepeating(uint32_t onMs, uint32_t offMs)
{
    if (onMs == 0U || offMs == 0U)
    {
        return;
    }

    mode = BUZZER_REPEATING;
    phaseStartedAt = SystemTick_GetMilliseconds();
    onDurationMs = onMs;
    offDurationMs = offMs;
    WriteOutput(true);
}

bool Buzzer_IsSounding(void)
{
    return sounding;
}

void Buzzer_Update(uint32_t now)
{
    uint32_t phaseDurationMs;

    if (mode != BUZZER_ONE_SHOT && mode != BUZZER_REPEATING)
    {
        return;
    }

    phaseDurationMs = sounding ? onDurationMs : offDurationMs;
    if (now - phaseStartedAt < phaseDurationMs)
    {
        return;
    }

    if (mode == BUZZER_ONE_SHOT)
    {
        Buzzer_SetEnabled(false);
        return;
    }

    phaseStartedAt = now;
    WriteOutput(!sounding);
}
