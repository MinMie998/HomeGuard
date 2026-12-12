#include "uart.h"

#include <stdio.h>

#include "stm32f4xx.h"

#pragma import(__use_no_semihosting)

struct __FILE
{
    int handle;
};

FILE __stdout;

static volatile uint32_t gatewayDrops;
static volatile uint32_t pcDrops;
static volatile uint16_t pcPeak;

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
        ++gatewayDrops;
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
    NVIC_SetPriority(USART1_IRQn, 10U);
    NVIC_EnableIRQ(USART1_IRQn);
#ifdef HOMEGUARD_ESP32_GATEWAY
    InitGatewayUart();
#endif
}

/* 生产者只在完整写入后发布新头指针，中断逐字节消费。 */
#define PC_QUEUE_SIZE 1024U
#define PC_MASK (PC_QUEUE_SIZE - 1U)
static volatile uint8_t pcTx[PC_QUEUE_SIZE];
static volatile uint16_t pcHead;
static volatile uint16_t pcTail;

void Uart_Write(const uint8_t *data, size_t length)
{
    uint16_t head = pcHead;
    const size_t used = (head - pcTail) & PC_MASK;
    if (length > PC_MASK - used)
    {
        ++pcDrops;
        return;
    }
    if (used + length > pcPeak)
    {
        pcPeak = (uint16_t)(used + length);
    }
    while (length-- != 0U)
    {
        pcTx[head] = *data++;
        head = (head + 1U) & PC_MASK;
    }
    pcHead = head;
    USART_ITConfig(USART1, USART_IT_TXE, ENABLE);
}

void USART1_IRQHandler(void)
{
    if (pcTail == pcHead)
    {
        USART_ITConfig(USART1, USART_IT_TXE, DISABLE);
        return;
    }
    USART_SendData(USART1, pcTx[pcTail]);
    pcTail = (pcTail + 1U) & PC_MASK;
}

void Uart_GetStats(uint32_t *pc, uint32_t *gateway, uint16_t *peak)
{
    *pc = pcDrops;
    *gateway = gatewayDrops;
    *peak = pcPeak;
}

int fputc(int ch, FILE *file)
{
    const uint8_t byte = (uint8_t)ch;
    (void)file;
    Uart_Write(&byte, 1U);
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
