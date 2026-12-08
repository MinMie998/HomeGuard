#include "stm32f4xx.h"
#include "hc_sr04.h"

#define ECHO_TIMEOUT_US  35000U
#define MIN_ECHO_US        116U
#define MAX_ECHO_US      23200U
#define CAPTURE_FLAGS    (TIM_FLAG_CC1 | TIM_FLAG_CC2 | TIM_FLAG_CC1OF | TIM_FLAG_CC2OF)

static uint32_t triggeredAtUs;

void HcSr04_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_ClocksTypeDef clocks;
    TIM_TimeBaseInitTypeDef timebase;
    TIM_ICInitTypeDef capture;
    uint32_t timerClock;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* PC8 输出 TRIG。ECHO 经分压接入 PA5，由 TIM2 通道 1 捕获。 */
    GPIO_ResetBits(GPIOC, GPIO_Pin_8);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_8;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_Init(GPIOC, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_5;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init(GPIOA, &gpio);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource5, GPIO_AF_TIM2);

    RCC_GetClocksFreq(&clocks);
    timerClock = clocks.PCLK1_Frequency;
    if (clocks.PCLK1_Frequency != clocks.HCLK_Frequency)
    {
        timerClock *= 2U;
    }
    TIM_TimeBaseStructInit(&timebase);
    timebase.TIM_Prescaler = (uint16_t)(timerClock / 1000000U - 1U);
    timebase.TIM_Period = 0xFFFFFFFFU;
    TIM_TimeBaseInit(TIM2, &timebase);

    TIM_ICStructInit(&capture);
    capture.TIM_ICFilter = 3U;
    TIM_ICInit(TIM2, &capture);
    capture.TIM_Channel = TIM_Channel_2;
    capture.TIM_ICSelection = TIM_ICSelection_IndirectTI;
    capture.TIM_ICPolarity = TIM_ICPolarity_Falling;
    TIM_ICInit(TIM2, &capture);
    TIM_Cmd(TIM2, ENABLE);
}

void HcSr04_Start(void)
{
    TIM_ClearFlag(TIM2, CAPTURE_FLAGS);
    GPIO_SetBits(GPIOC, GPIO_Pin_8);
    triggeredAtUs = TIM_GetCounter(TIM2);
    while (TIM_GetCounter(TIM2) - triggeredAtUs < 12U)
    {
    }
    GPIO_ResetBits(GPIOC, GPIO_Pin_8);
}

HcSr04Result HcSr04_Read(uint32_t *distanceMm)
{
    const uint16_t flags = (uint16_t)TIM2->SR;

    if ((flags & (TIM_FLAG_CC1OF | TIM_FLAG_CC2OF)) != 0U)
    {
        return HC_SR04_OUT_OF_RANGE;
    }
    if ((flags & (TIM_FLAG_CC1 | TIM_FLAG_CC2)) == (TIM_FLAG_CC1 | TIM_FLAG_CC2))
    {
        const uint32_t rise = TIM_GetCapture1(TIM2);
        const uint32_t fall = TIM_GetCapture2(TIM2);
        const uint32_t width = fall - rise;

        if (fall - triggeredAtUs > ECHO_TIMEOUT_US ||
            width < MIN_ECHO_US || width > MAX_ECHO_US)
        {
            return HC_SR04_OUT_OF_RANGE;
        }
        *distanceMm = (width * 10U + 29U) / 58U;
        return HC_SR04_VALID;
    }
    return (TIM_GetCounter(TIM2) - triggeredAtUs < ECHO_TIMEOUT_US) ?
           HC_SR04_PENDING : HC_SR04_NO_ECHO;
}
