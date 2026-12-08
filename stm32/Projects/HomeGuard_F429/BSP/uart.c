#include "uart.h"

#include <stdio.h>

#include "stm32f4xx.h"

#pragma import(__use_no_semihosting)

struct __FILE
{
    int handle;
};

FILE __stdout;

#ifdef HOMEGUARD_ESP32_GATEWAY

/* 单生产者为主循环，UART5 中断消费。保留一个空位区分满和空。 */
static volatile uint8_t gatewayTx[256];
static volatile uint8_t gatewayHead;
static volatile uint8_t gatewayTail;

static void InitGatewayUart(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_UART5, ENABLE);

    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_12;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource12, GPIO_AF_UART5);
    GPIO_Init(GPIOC, &gpio);

    USART_StructInit(&usart);
    usart.USART_BaudRate = 115200U;
    usart.USART_Mode = USART_Mode_Tx;
    USART_Init(UART5, &usart);
    USART_Cmd(UART5, ENABLE);

    NVIC_SetPriority(UART5_IRQn, 10U);
    NVIC_EnableIRQ(UART5_IRQn);
}

void Uart_GatewayQueue(const uint8_t *data, size_t length)
{
    uint8_t head = gatewayHead;
    const uint8_t freeBytes = (uint8_t)(gatewayTail - head - 1U);

    /* 拥塞时丢完整帧，序号仍递增，后续有效帧可继续解析。 */
    if (length > freeBytes)
    {
        return;
    }
    while (length-- != 0U)
    {
        gatewayTx[head++] = *data++;
    }
    gatewayHead = head;
    USART_ITConfig(UART5, USART_IT_TXE, ENABLE);
}

void UART5_IRQHandler(void)
{
    if (gatewayTail != gatewayHead)
    {
        const uint8_t tail = gatewayTail;
        USART_SendData(UART5, gatewayTx[tail]);
        gatewayTail = (uint8_t)(tail + 1U);
    }
    else
    {
        USART_ITConfig(UART5, USART_IT_TXE, DISABLE);
    }
}

#endif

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
#ifdef HOMEGUARD_ESP32_GATEWAY
    InitGatewayUart();
#endif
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
