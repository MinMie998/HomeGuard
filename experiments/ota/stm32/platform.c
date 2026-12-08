#include "platform.h"
#include "stm32f4xx_flash.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_rcc.h"
#include "stm32f4xx_usart.h"

void OtaUart_Init(void)
{
    GPIO_InitTypeDef pin;
    USART_InitTypeDef serial;
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC | RCC_AHB1Periph_GPIOD | RCC_AHB1Periph_CCMDATARAMEN, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_UART5, ENABLE);
    GPIO_StructInit(&pin);
    pin.GPIO_Mode = GPIO_Mode_AF;
    pin.GPIO_PuPd = GPIO_PuPd_UP;
    pin.GPIO_Pin = GPIO_Pin_12;
    GPIO_Init(GPIOC, &pin);
    pin.GPIO_Pin = GPIO_Pin_2;
    GPIO_Init(GPIOD, &pin);
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource12, GPIO_AF_UART5);
    GPIO_PinAFConfig(GPIOD, GPIO_PinSource2, GPIO_AF_UART5);
    USART_StructInit(&serial);
    serial.USART_BaudRate = 115200;
    USART_Init(UART5, &serial);
    USART_Cmd(UART5, ENABLE);
}

void OtaUart_Send(const void *data, uint32_t size)
{
    const uint8_t *bytes = data;
    while (size--) {
        while (!(UART5->SR & USART_SR_TXE)) {}
        UART5->DR = *bytes++;
    }
    while (!(UART5->SR & USART_SR_TC)) {}
}

void OtaUart_Reply(uint32_t command, uint32_t status, uint32_t slot, uint32_t version, uint32_t value)
{
    OtaReply reply = {OTA_REPLY_MAGIC, command, status, slot, version, value, 0};
    reply.crc = ota_crc(&reply, offsetof(OtaReply, crc));
    OtaUart_Send(&reply, sizeof(reply));
}

static void FlashStart(void)
{
    FLASH_Unlock();
    /* 避免擦写后的读回命中旧数据。 */
    FLASH_DataCacheCmd(DISABLE);
    FLASH_InstructionCacheCmd(DISABLE);
    FLASH_DataCacheReset();
    FLASH_InstructionCacheReset();
    FLASH_ClearFlag(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                    FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
}

static void FlashEnd(uint32_t previous)
{
    FLASH_Lock();
    if (previous & FLASH_ACR_DCEN) FLASH_DataCacheCmd(ENABLE);
    if (previous & FLASH_ACR_ICEN) FLASH_InstructionCacheCmd(ENABLE);
}

int OtaFlash_Erase(uint16_t sector)
{
    uint32_t previous = FLASH->ACR;
    FLASH_Status status;
    FlashStart();
    status = FLASH_EraseSector(sector, VoltageRange_3);
    FlashEnd(previous);
    return status == FLASH_COMPLETE;
}

int OtaFlash_Write(uint32_t address, const void *data, uint32_t length)
{
    const uint8_t *bytes = data;
    uint32_t previous = FLASH->ACR;
    int ok = 1;
    FlashStart();
    while (length != 0) {
        uint32_t word = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
                        ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
        if (FLASH_ProgramWord(address, word) != FLASH_COMPLETE || *(volatile uint32_t *)address != word) {
            ok = 0;
            break;
        }
        length -= 4;
        bytes += 4;
        address += 4;
    }
    FlashEnd(previous);
    return ok;
}
