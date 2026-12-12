#ifndef HOMEGUARD_UART_H
#define HOMEGUARD_UART_H

#include <stddef.h>
#include <stdint.h>

/* 在首次调用 printf 之前初始化调试串口。 */
void Uart_Init(void);
void Uart_GetStats(uint32_t *pc, uint32_t *gateway, uint16_t *peak);
void Uart_Write(const uint8_t *data, size_t length);

#ifdef HOMEGUARD_ESP32_GATEWAY
/* 把一帧放入 UART5 发送缓冲区，由中断逐字节发送。 */
void Uart_GatewayQueue(const uint8_t *data, size_t length);
#endif

#endif
