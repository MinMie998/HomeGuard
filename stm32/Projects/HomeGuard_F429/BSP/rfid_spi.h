#ifndef HOMEGUARD_RFID_SPI_H
#define HOMEGUARD_RFID_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void RfidSpi_Init(void);
void RfidSpi_SetReset(bool asserted);
/* 在一次片选内收发 length 个字节。rx 为 NULL 时丢弃接收数据。传输需要系统节拍。 */
bool RfidSpi_Transfer(const uint8_t *tx, uint8_t *rx, size_t length);

#endif
