#include "ota.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    OtaMetadata slots[2] = {
        {OTA_IMAGE_MAGIC, 512, 123, 1, 0, 0},
        {OTA_IMAGE_MAGIC, 512, 456, 2, 0xFFFFFFFFu, 0xFFFFFFFFu}
    };
    assert(sizeof(OtaRequest) == 16 && sizeof(OtaReply) == 28);
    assert(sizeof(OtaImage) == 16 && sizeof(OtaMetadata) == 24 && sizeof(OtaPackage) == 120);
    assert(offsetof(OtaPackage, hmac) == 88);
    assert(ota_crc("123456789", 9) == 0xCBF43926u);
    assert(ota_choose(slots, 0, 1) == OTA_NO_SLOT);
    assert(ota_choose(slots, 1, 1) == 0); /* 上传中途断电，B 尚未提交。 */
    assert(ota_choose(slots, 3, 0) == 0);
    assert(ota_choose(slots, 3, 1) == 1); /* 新版本只试启动一次。 */
    slots[1].attempted = 0;
    assert(ota_choose(slots, 3, 1) == 0); /* 试启动未确认。 */
    assert(ota_choose(slots, 2, 1) == OTA_NO_SLOT); /* 只有失败的新镜像时保持恢复模式。 */
    slots[1].confirmed = 0;
    assert(ota_choose(slots, 3, 1) == 1);
    assert(ota_choose(slots, 1, 1) == 0); /* 新版本损坏。 */
    slots[0].attempted = slots[0].confirmed = 0xFFFFFFFFu;
    slots[0].version = 3;
    assert(ota_choose(slots, 3, 1) == 0);
    slots[0].attempted = 0;
    assert(ota_choose(slots, 3, 1) == 1);

    assert(ota_vectors_valid(OTA_APP_A, 512, 0x20010000u, OTA_APP_A + 65u));
    assert(!ota_vectors_valid(OTA_APP_A, 512, 0x20010000u, OTA_APP_B + 65u));
    assert(!ota_vectors_valid(OTA_APP_B, 512, 0x20010001u, OTA_APP_B + 65u));
    assert(!ota_vectors_valid(OTA_APP_B, 512, 0x20010000u, OTA_APP_B + 64u));
    {
        static const uint8_t bytes[] = {'?', 'H', 'G', '?', 'H', 'H', 'G', 'O', 'T'};
        unsigned matched = 0;
        size_t i;
        for (i = 0; i < sizeof(bytes); ++i) matched = ota_sync_push(OTA_REQUEST_MAGIC, matched, bytes[i]);
        assert(matched == 4);
    }
    puts("PASS: wire layout, CRC, trial boot, A/B rollback, and vector bounds");
}
