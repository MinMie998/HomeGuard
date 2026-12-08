#ifndef HOMEGUARD_OTA_H
#define HOMEGUARD_OTA_H

#include <stddef.h>
#include <stdint.h>

#define OTA_APP_A         0x08020000u
#define OTA_APP_B         0x08120000u
#define OTA_META_A        0x08010000u
#define OTA_META_B        0x08110000u
#define OTA_SLOT_SIZE     0x000E0000u
#define OTA_CHUNK_SIZE    1024u
#define OTA_REQUEST_MAGIC 0x544F4748u /* HGOT */
#define OTA_REPLY_MAGIC   0x414F4748u /* HGOA */
#define OTA_IMAGE_MAGIC   0x494F4748u /* HGOI */
#define OTA_PACKAGE_MAGIC 0x35464748u /* HGF5 */
#define OTA_NO_SLOT       0xFFFFFFFFu

enum { OTA_STATUS = 1, OTA_ENTER, OTA_BEGIN, OTA_DATA, OTA_FINISH, OTA_RUN };
enum { OTA_OK = 0, OTA_BAD_REQUEST, OTA_INCOMPATIBLE, OTA_FLASH_ERROR, OTA_BAD_IMAGE };
enum { OTA_BOOTLOADER = 0, OTA_APPLICATION = 1 };

typedef struct { uint32_t magic, command, offset, length; } OtaRequest;
typedef struct { uint32_t magic, command, status, slot, version, value, crc; } OtaReply;
typedef struct { uint32_t slot, version, length, crc; } OtaImage;
typedef struct { uint32_t magic, length, crc, version, attempted, confirmed; } OtaMetadata;
typedef struct {
    uint32_t magic, version, length[2], crc[2];
    uint8_t sha256[2][32];
    uint8_t hmac[32];
} OtaPackage;

/* 串口遇到噪声或短帧时，逐字节寻找下一处四字节帧头。 */
static inline unsigned ota_sync_push(uint32_t magic, unsigned matched, uint8_t byte)
{
    if (byte == (uint8_t)(magic >> (matched * 8u))) return matched + 1u;
    return byte == (uint8_t)magic;
}

static inline uint32_t ota_crc_update(uint32_t crc, const void *data, size_t length)
{
    static const uint32_t table[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu,
        0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu,
        0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu
    };
    const uint8_t *bytes = data;
    while (length--) {
        crc ^= *bytes++;
        crc = (crc >> 4) ^ table[crc & 15u];
        crc = (crc >> 4) ^ table[crc & 15u];
    }
    return crc;
}

static inline uint32_t ota_crc(const void *data, size_t length)
{
    return ~ota_crc_update(0xFFFFFFFFu, data, length);
}

static inline uint32_t ota_app_address(unsigned slot)
{
    return slot == 0 ? OTA_APP_A : OTA_APP_B;
}

static inline uint32_t ota_meta_address(unsigned slot)
{
    return slot == 0 ? OTA_META_A : OTA_META_B;
}

static inline int ota_vectors_valid(uint32_t base, uint32_t length, uint32_t stack, uint32_t entry)
{
    uint32_t address = entry & ~1u;
    return (stack & 7u) == 0 && stack > 0x20000000u && stack <= 0x20030000u
           && (entry & 1u) != 0 && address >= base && address < base + length;
}

/* bit 0 对应 A，bit 1 对应 B。只启动已确认版本，或尚未尝试的新版本。 */
static inline uint32_t ota_choose(const OtaMetadata images[2], unsigned valid, int allow_trial)
{
    uint32_t selected = OTA_NO_SLOT;
    unsigned slot;
    for (slot = 0; slot < 2; ++slot) {
        const OtaMetadata *item = &images[slot];
        if (!(valid & (1u << slot))) continue;
        if (item->confirmed != 0 && (!allow_trial || item->attempted != 0xFFFFFFFFu)) continue;
        if (selected == OTA_NO_SLOT || item->version > images[selected].version) selected = slot;
    }
    return selected;
}

#endif
