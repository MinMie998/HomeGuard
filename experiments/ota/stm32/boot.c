#include <string.h>
#include "platform.h"
#include "stm32f4xx_flash.h"
#include "stm32f4xx_rcc.h"

static OtaMetadata metadata[2];
static unsigned valid;
static uint32_t installed;
static uint32_t tick;
static OtaImage image;
static uint32_t written;
static int receiving;
static uint8_t payload[OTA_CHUNK_SIZE];

extern void OtaJump(uint32_t stack, uint32_t entry);

static uint32_t Now(void)
{
    if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) ++tick;
    return tick;
}

static int ReadBytes(void *data, uint32_t length, uint32_t timeout)
{
    uint8_t *out = data;
    uint32_t start = Now();
    while (length) {
        uint32_t status = UART5->SR;
        if (status & USART_SR_RXNE) {
            uint8_t byte = (uint8_t)UART5->DR;
            if (status & (USART_SR_FE | USART_SR_NE | USART_SR_ORE)) return 0;
            *out++ = byte;
            --length;
        }
        if (Now() - start >= timeout) return 0;
    }
    return 1;
}

static int ReadRequest(OtaRequest *request)
{
    uint32_t digest;
    uint32_t crc;
    const uint32_t started = Now();
    unsigned matched = 0;
    while (matched < sizeof(request->magic)) {
        uint8_t byte;
        const uint32_t elapsed = Now() - started;
        if (elapsed >= 400u || !ReadBytes(&byte, 1, 400u - elapsed)) return 0;
        matched = ota_sync_push(OTA_REQUEST_MAGIC, matched, byte);
    }
    request->magic = OTA_REQUEST_MAGIC;
    if (!ReadBytes((uint8_t *)request + sizeof(request->magic), sizeof(*request) - sizeof(request->magic), 200) ||
        request->length > sizeof(payload) || !ReadBytes(payload, request->length, 1000) ||
        !ReadBytes(&digest, sizeof(digest), 200)) return 0;
    crc = ota_crc_update(0xFFFFFFFFu, request, sizeof(*request));
    return digest == ~ota_crc_update(crc, payload, request->length);
}

static int ImageValid(uint32_t base, uint32_t length, uint32_t crc)
{
    const uint32_t *vectors = (const uint32_t *)base;
    return length >= 8 && length <= OTA_SLOT_SIZE && (length & 3u) == 0 &&
           ota_vectors_valid(base, length, vectors[0], vectors[1]) &&
           ota_crc(vectors, length) == crc;
}

static void LoadImages(void)
{
    unsigned slot;
    for (slot = 0; slot < 2; ++slot) {
        const OtaMetadata *stored = (const OtaMetadata *)ota_meta_address(slot);
        metadata[slot] = *stored;
        if (stored->magic == OTA_IMAGE_MAGIC && stored->version != 0 &&
            ImageValid(ota_app_address(slot), stored->length, stored->crc)) {
            valid |= 1u << slot;
        }
    }
    installed = ota_choose(metadata, valid, 0);
}

static void StartImage(void)
{
    uint32_t selected = ota_choose(metadata, valid, 1);
    uint32_t base;
    const uint32_t *vectors;
    if (selected == OTA_NO_SLOT) return;
    if (metadata[selected].confirmed != 0) {
        const uint32_t mark = 0;
        uint32_t address = ota_meta_address(selected) + offsetof(OtaMetadata, attempted);
        if (!OtaFlash_Write(address, &mark, sizeof(mark))) {
            selected = installed;
            if (selected == OTA_NO_SLOT) return;
        } else {
            /* 试启动超时会复位，下一次启动选择上一份已确认镜像。 */
            IWDG->KR = 0xCCCCu;
            IWDG->KR = 0x5555u;
            IWDG->PR = 6;
            IWDG->RLR = 2000;
            while (IWDG->SR != 0) {}
            IWDG->KR = 0xAAAAu;
        }
    }

    base = ota_app_address(selected);
    vectors = (const uint32_t *)base;
    SysTick->CTRL = 0;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
    RCC_APB1PeriphResetCmd(RCC_APB1Periph_UART5, ENABLE);
    RCC_APB1PeriphResetCmd(RCC_APB1Periph_UART5, DISABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_UART5, DISABLE);
    SCB->VTOR = base;
    __DSB();
    __ISB();
    OtaJump(vectors[0], vectors[1]);
}

static uint32_t Begin(void)
{
    static const uint16_t sectors[2][8] = {
        {FLASH_Sector_4, FLASH_Sector_5, FLASH_Sector_6, FLASH_Sector_7,
         FLASH_Sector_8, FLASH_Sector_9, FLASH_Sector_10, FLASH_Sector_11},
        {FLASH_Sector_16, FLASH_Sector_17, FLASH_Sector_18, FLASH_Sector_19,
         FLASH_Sector_20, FLASH_Sector_21, FLASH_Sector_22, FLASH_Sector_23}
    };
    unsigned sector;
    receiving = 0;
    memcpy(&image, payload, sizeof(image));
    if (image.slot > 1 || image.slot == installed || image.version == 0 ||
        image.length < 8 || image.length > OTA_SLOT_SIZE || (image.length & 3u) ||
        (installed != OTA_NO_SLOT && image.version <= metadata[installed].version)) {
        return OTA_INCOMPATIBLE;
    }
    written = 0;
    valid &= ~(1u << image.slot);
    /* 先清掉备用槽的启动标记，再擦除它的代码区。 */
    for (sector = 0; sector <= (image.length + 0x1FFFFu) / 0x20000u; ++sector) {
        if (!OtaFlash_Erase(sectors[image.slot][sector])) return OTA_FLASH_ERROR;
    }
    receiving = 1;
    return OTA_OK;
}

static uint32_t Execute(const OtaRequest *request)
{
    if (request->command == OTA_STATUS && request->offset == 0 && request->length == 0) return OTA_OK;
    if (request->command == OTA_BEGIN && request->offset == 0 && request->length == sizeof(image)) return Begin();
    if (!receiving || request->offset != written) return OTA_BAD_REQUEST;

    if (request->command == OTA_DATA && request->length != 0 && !(request->length & 3u) &&
        request->length <= image.length - written) {
        if (!OtaFlash_Write(ota_app_address(image.slot) + written, payload, request->length)) {
            receiving = 0;
            return OTA_FLASH_ERROR;
        }
        written += request->length;
        return OTA_OK;
    }
    if (request->command == OTA_FINISH && request->length == 0 && written == image.length) {
        const OtaMetadata staged = {OTA_IMAGE_MAGIC, image.length, image.crc, image.version,
                                    0xFFFFFFFFu, 0xFFFFFFFFu};
        uint32_t address = ota_meta_address(image.slot);
        receiving = 0;
        if (!ImageValid(ota_app_address(image.slot), image.length, image.crc)) return OTA_BAD_IMAGE;
        /* 先写描述信息，最后才提交 magic；断电时旧镜像仍可启动。 */
        if (!OtaFlash_Write(address + 4u, &staged.length, 12u) ||
            !OtaFlash_Write(address, &staged.magic, 4u)) return OTA_FLASH_ERROR;
        metadata[image.slot] = staged;
        valid |= 1u << image.slot;
        return OTA_OK;
    }
    return OTA_BAD_REQUEST;
}

int main(void)
{
    int32_t requested;
    uint32_t started;
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_CCMDATARAMEN | RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);
    requested = OTA_RESET_MARKER == OTA_RESET_VALUE || (GPIOA->IDR & 1u) != 0;
    OTA_RESET_MARKER = 0;
    /* 此布局仅适用于 2 MiB、未交换两个 Bank 的 F429。 */
    if (*(volatile uint16_t *)0x1FFF7A22u != 2048u || (SYSCFG->MEMRMP & SYSCFG_MEMRMP_FB_MODE) != 0) {
        for (;;) __WFI();
    }
    LoadImages();
    if (!requested) StartImage();

    OtaUart_Init();
    SysTick->LOAD = SystemCoreClock / 1000u - 1u;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    started = Now();
    for (;;) {
        OtaRequest request;
        if (ReadRequest(&request)) {
            uint32_t status;
            uint32_t version = installed == OTA_NO_SLOT ? 0 : metadata[installed].version;
            if (request.command == OTA_RUN && request.length == 0 && request.offset == 0) {
                OtaUart_Reply(OTA_RUN, receiving ? OTA_BAD_REQUEST : OTA_OK, installed, version, written);
                if (!receiving) NVIC_SystemReset();
            } else {
                status = Execute(&request);
                if (status == OTA_OK && request.command != OTA_STATUS) started = Now();
                OtaUart_Reply(request.command, status, installed, version,
                              request.command == OTA_STATUS ? OTA_BOOTLOADER : written);
            }
        }
        /* 有效 CRC 的镜像也可能因试启动失败而不可启动。无可用镜像时保持串口恢复。 */
        if (Now() - started >= 15000u && ota_choose(metadata, valid, 1) != OTA_NO_SLOT) NVIC_SystemReset();
    }
}
