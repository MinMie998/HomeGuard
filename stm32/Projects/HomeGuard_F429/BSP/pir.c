#include "pir.h"

#include "stm32f4xx.h"

void Pir_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOD, ENABLE);

    /* HC-SR501 的 OUT 接 PD7，输入下拉使断线时默认为低电平。 */
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init(GPIOD, &gpio);
}

bool Pir_IsMotionDetected(void)
{
    return GPIO_ReadInputDataBit(GPIOD, GPIO_Pin_7) == Bit_SET;
}
