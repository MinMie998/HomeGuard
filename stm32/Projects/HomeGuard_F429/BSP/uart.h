#ifndef HOMEGUARD_UART_H
#define HOMEGUARD_UART_H

#include <stddef.h>
#include <stdint.h>

/* 在首次调用 printf 之前初始化调试串口。 */
void Uart_Init(void);
void Uart_Write(const uint8_t *data, size_t length);

#endif
