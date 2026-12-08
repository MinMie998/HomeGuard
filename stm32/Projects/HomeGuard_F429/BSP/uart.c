#include "uart.h"

#include <stdio.h>

#include "stm32f4xx.h"

#pragma import(__use_no_semihosting)

struct __FILE
{
    int handle;
};

FILE __stdout;

void Uart_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);

    /* 调试日志通过 PA9 输出，串口格式为 115200 8N1。 */
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);
    GPIO_Init(GPIOA, &gpio);

    USART_StructInit(&usart);
    usart.USART_BaudRate = 115200U;
    usart.USART_Mode = USART_Mode_Tx;
    USART_Init(USART1, &usart);
    USART_Cmd(USART1, ENABLE);
}

static void WriteByte(uint8_t byte)
{
    /* TXE 置位后即可写入下一个字节。 */
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
    USART_SendData(USART1, byte);
}

void Uart_Write(const uint8_t *data, size_t length)
{
    while (length-- != 0U)
    {
        WriteByte(*data++);
    }
}

int fputc(int ch, FILE *file)
{
    (void)file;
    WriteByte((uint8_t)ch);
    return ch;
}

void _sys_exit(int status)
{
    (void)status;
    /* ARMCC 裸机退出时，等待最后一个字符发完。 */
    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
    {
    }
    while (1)
    {
        __WFI();
    }
}
