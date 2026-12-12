/* 单独编译此文件，模拟 SPI 寄存器，验证单卡与手机选卡的状态转换。 */
#include <assert.h>
#include <stdio.h>
#include "../stm32/Projects/HomeGuard_F429/Experimental/FreeRTOS/reader.c"

static uint8_t fifo[48], length, cursor;
static bool fail;
static ReaderEvent result;
static uint32_t tick;

void RfidSpi_Init(void) {}
bool RfidSpi_Transfer(const uint8_t *tx, uint8_t *rx, size_t count)
{
    assert(count == 2);
    if (fail) return false;
    rx[1] = 0;
    if (tx[0] & 128) {
        switch ((tx[0] & 127) >> 1) {
        case VERSION: rx[1] = 0x92; break;
        case IRQ: rx[1] = length ? 0x20 : 0; break;
        case LEVEL: rx[1] = length; break;
        case FIFO: assert(cursor < length); rx[1] = fifo[cursor++]; break;
        }
    }
    return true;
}

static bool reply(const uint8_t *bytes, unsigned size, bool crc)
{
    memcpy(fifo, bytes, size);
    cursor = 0;
    length = size;
    if (crc) {
        uint16_t value = CrcA(bytes, size);
        fifo[length++] = value;
        fifo[length++] = value >> 8;
    }
    return Reader_Poll(tick += 10, &result);
}

static void select_card(uint8_t id)
{
    Reader_Init();
    tick = 1000;
    assert(!Reader_Poll(tick, &result) && Reader_Online());
    assert(!Reader_Poll(tick += 10, &result) && phase == ATQA);
    assert(!reply((uint8_t[]){4,0}, 2, false) && phase == SERIAL);
    assert(!reply((uint8_t[]){0xa1,0xb2,0xc3,id,0xd0^id}, 5, false) && phase == SELECTED);
}

int main(void)
{
    select_card(1);
    assert(reply((uint8_t[]){8}, 1, true) && result.allowed && result.source == 1);
    assert(!Reader_Poll(tick += 50, &result));
    assert(!Reader_Poll(tick += 10, &result));
    assert(!reply((uint8_t[]){4,0}, 2, false) && phase == FIELD_OFF);
    select_card(3);
    assert(reply((uint8_t[]){8}, 1, true) && !result.allowed);
    select_card(1);
    assert(!reply((uint8_t[]){8,0,0}, 3, false) && phase == FIELD_OFF);
    select_card(3);
    assert(!reply((uint8_t[]){0x20}, 1, true) && phase == ATS);
    assert(!reply((uint8_t[]){2,0}, 2, true) && phase == APDU);
    assert(!reply((uint8_t[]){0xf2,1}, 2, true) && phase == APDU);
    assert(reply((uint8_t[]){2,1,2,0xa1,0xb2,0xc3,2,0x90,0}, 9, true));
    assert(result.allowed && result.source == 2);
    select_card(1);
    fail = true;
    assert(!Reader_Poll(tick += 10, &result));
    assert(!Reader_Poll(tick += 10, &result) && !Reader_Online());
    puts("PASS: physical, held, denied, bad CRC, HCE, WTX and SPI fault");
    return 0;
}
