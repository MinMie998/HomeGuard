#ifndef HOMEGUARD_OTA_PLATFORM_H
#define HOMEGUARD_OTA_PLATFORM_H

#include "ota.h"
#include "stm32f4xx.h"

#define OTA_RESET_MARKER (*(volatile uint32_t *)0x1000FFF0u)
#define OTA_RESET_VALUE  0x4F544146u

void OtaUart_Init(void);
void OtaUart_Send(const void *data, uint32_t size);
void OtaUart_Reply(uint32_t command, uint32_t status, uint32_t slot, uint32_t version, uint32_t value);
int OtaFlash_Write(uint32_t address, const void *data, uint32_t length);
int OtaFlash_Erase(uint16_t sector);
void OtaApp_Init(void);
void OtaApp_Update(void);

#endif
