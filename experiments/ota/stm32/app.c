#include "platform.h"

static volatile uint8_t receiveBuffer[64];
static volatile uint8_t receiveHead, receiveTail;
static const OtaMetadata *running;
static uint32_t slot;
static OtaRequest request;
static uint32_t received;
static uint32_t check;

void UART5_IRQHandler(void)
{
    uint32_t status = UART5->SR;
    if (status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
        uint8_t byte = (uint8_t)UART5->DR;
        uint8_t next = (receiveHead + 1u) & 63u;
        if (next != receiveTail && (status & (USART_SR_ORE | USART_SR_FE | USART_SR_NE)) == 0) {
            receiveBuffer[receiveHead] = byte;
            receiveHead = next;
        }
    }
}

void OtaApp_Init(void)
{
    OtaUart_Init();
    slot = (SCB->VTOR == OTA_APP_B);
    running = (const OtaMetadata *)ota_meta_address(slot);
    NVIC_EnableIRQ(UART5_IRQn);
    UART5->CR1 |= USART_CR1_RXNEIE;
}

void OtaApp_Update(void)
{
    /* 已完成一轮实际应用调度才确认，不在 SystemInit 里提前接受新镜像。 */
    IWDG->KR = 0xAAAAu;
    if (running->magic == OTA_IMAGE_MAGIC && running->attempted == 0 && running->confirmed != 0) {
        const uint32_t done = 0;
        if (!OtaFlash_Write((uint32_t)&running->confirmed, &done, sizeof(done))) {
            NVIC_SystemReset();
        }
    }

    while (receiveTail != receiveHead) {
        uint8_t byte = receiveBuffer[receiveTail];
        uint8_t *frame = (uint8_t *)&request;
        receiveTail = (receiveTail + 1u) & 63u;
        if (received < sizeof(request.magic)) {
            received = ota_sync_push(OTA_REQUEST_MAGIC, received, byte);
            if (received == sizeof(request.magic)) request.magic = OTA_REQUEST_MAGIC;
            continue;
        }
        if (received < sizeof(request)) frame[received] = byte;
        else ((uint8_t *)&check)[received - sizeof(request)] = byte;
        if (++received != sizeof(request) + sizeof(check)) continue;
        received = 0;

        if (request.offset != 0 || request.length != 0 || check != ota_crc(&request, sizeof(request))) continue;
        if (request.command == OTA_STATUS) {
            OtaUart_Reply(OTA_STATUS, OTA_OK, slot, running->version, OTA_APPLICATION);
        } else if (request.command == OTA_ENTER) {
            OTA_RESET_MARKER = OTA_RESET_VALUE;
            __DSB();
            NVIC_SystemReset();
        }
    }
}
