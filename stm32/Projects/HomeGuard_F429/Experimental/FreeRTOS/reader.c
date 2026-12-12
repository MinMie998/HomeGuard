#include "reader.h"
#include "rfid_spi.h"
#include <string.h>

/* 单卡轮询。每轮仅推进一次收发，不在 SensorTask 内等待射频响应。 */
typedef enum { PROBE, REQUEST, ATQA, SERIAL, SELECTED, ATS, APDU, FIELD_OFF } Phase;
enum { COMMAND = 1, IRQ = 4, ERROR_REG = 6, FIFO = 9, LEVEL = 10,
       CONTROL = 12, FRAMING = 13, TX_CONTROL = 20, VERSION = 55 };
static Phase phase;
static uint32_t since;
static uint8_t level, serial[5], misses, extensions;
static bool online, held, ioError;
static const uint8_t cascade[] = {0x93, 0x95, 0x97};

/* 演示名单仅匹配 4 字节卡号，实体卡实测后可在此登记。 */
static bool Allowed(const uint8_t *uid)
{
    static const uint8_t list[][4] = {{0xA1,0xB2,0xC3,0x01}, {0xA1,0xB2,0xC3,0x02}};
    unsigned i;
    for (i = 0; i < sizeof list / sizeof list[0]; ++i)
    {
        if (memcmp(uid, list[i], 4) == 0) return true;
    }
    return false;
}

static uint8_t Exchange(uint8_t address, uint8_t value)
{
    uint8_t tx[2], rx[2];
    tx[0] = address;
    tx[1] = value;
    if (ioError || !RfidSpi_Transfer(tx, rx, 2))
    {
        ioError = true;
        return 0;
    }
    return rx[1];
}

static void Set(uint8_t reg, uint8_t value)
{
    Exchange(reg << 1, value);
}

static uint8_t Get(uint8_t reg)
{
    return Exchange(0x80U | (reg << 1), 0);
}

static uint16_t CrcA(const uint8_t *data, unsigned length)
{
    uint16_t crc = 0x6363U;
    unsigned i;
    while (length--)
    {
        crc ^= *data++;
        for (i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0x8408U : 0U);
    }
    return crc;
}

static void Send(Phase next, const uint8_t *data, uint8_t count, uint32_t now)
{
    uint8_t i;
    const uint8_t bits = next == ATQA ? 7 : 0;
    Set(COMMAND, 0);
    Set(IRQ, 0x7f);
    Set(LEVEL, 0x80);
    for (i = 0; i < count; ++i) Set(FIFO, data[i]);
    if (next != ATQA && next != SERIAL)
    {
        const uint16_t crc = CrcA(data, count);
        Set(FIFO, (uint8_t)crc);
        Set(FIFO, crc >> 8);
    }
    Set(FRAMING, bits);
    Set(COMMAND, 0x0c);
    Set(FRAMING, 0x80U | bits);
    phase = next;
    since = now;
}

static void Restart(uint32_t now)
{
    Set(COMMAND, 0);
    Set(TX_CONTROL, 0x80);
    phase = FIELD_OFF;
    since = now;
}

static void Anticollision(uint32_t now)
{
    uint8_t data[2];
    data[0] = cascade[level];
    data[1] = 0x20;
    Send(SERIAL, data, 2, now);
}

static bool Advance(uint8_t *data, uint8_t n, uint32_t now, ReaderEvent *event)
{
    static const uint8_t rats[] = {0xe0, 0x40};
    static const uint8_t selectAid[] = {0x02,0,0xa4,4,0,7,0xf0,0x48,0x47,0x44,0x4f,0x4f,0x52,0};
    uint8_t select[7];
    if (phase == ATQA && n == 2)
    {
        misses = 0;
        level = 0;
        if (held) Restart(now);
        else Anticollision(now);
        return false;
    }
    if (phase == SERIAL && n == 5 && (data[0]^data[1]^data[2]^data[3]) == data[4])
    {
        memcpy(serial, data, 5);
        select[0] = cascade[level];
        select[1] = 0x70;
        memcpy(select + 2, serial, 5);
        Send(SELECTED, select, 7, now);
        return false;
    }
    if (n < 3 || CrcA(data, n) != 0)
    {
        Restart(now);
        return false;
    }
    if (phase == SELECTED && n == 3)
    {
        if (data[0] & 4)
        {
            if (level < 2 && serial[0] == 0x88)
            {
                ++level;
                Anticollision(now);
            }
            else Restart(now);
            return false;
        }
        if (data[0] & 0x20)
        {
            Send(ATS, rats, sizeof rats, now);
            return false;
        }
        event->source = 1;
        event->allowed = level == 0 && Allowed(serial);
    }
    else if (phase == ATS && data[0] == n - 2)
    {
        extensions = 0;
        Send(APDU, selectAid, sizeof selectAid, now);
        return false;
    }
    else if (phase == APDU && n == 4 && data[0] == 0xf2 && data[1] > 0 && data[1] <= 59 && extensions < 3U)
    {
        ++extensions;
        Send(APDU, data, 2, now);
        return false;
    }
    else if (phase == APDU && data[0] == 2)
    {
        event->source = 2;
        event->allowed = n == 11 && data[1] == 1 && data[7] == 0x90 &&
                         data[8] == 0 && Allowed(data + 3);
    }
    else
    {
        Restart(now);
        return false;
    }
    held = true;
    Restart(now);
    return true;
}

void Reader_Init(void)
{
    RfidSpi_Init();
    online = held = ioError = false;
    misses = 0;
    phase = PROBE;
    since = 0;
}

bool Reader_Online(void)
{
    return online;
}

bool Reader_Poll(uint32_t now, ReaderEvent *event)
{
    const uint8_t wake = 0x52;
    uint8_t irq, n, i, response[48];
    if (ioError)
    {
        online = false;
        phase = PROBE;
        since = now;
        ioError = false;
    }
    if (phase == PROBE)
    {
        uint8_t version;
        if (now - since < 1000U) return false;
        since = now;
        version = Get(VERSION);
        if (version != 0x91 && version != 0x92 && version != 0x88) return false;
        Set(0x15, 0x40); /* 100% ASK */
        Set(0x11, 0x3d);
        Set(TX_CONTROL, 0x83);
        online = !ioError;
        phase = REQUEST;
        return false;
    }
    if (phase == FIELD_OFF)
    {
        if (now - since >= 50U)
        {
            Set(TX_CONTROL, 0x83);
            phase = REQUEST;
            since = now;
        }
        return false;
    }
    if (phase == REQUEST)
    {
        if (now - since >= 10U) Send(ATQA, &wake, 1, now);
        return false;
    }
    irq = Get(IRQ);
    if (irq == 0xffU) ioError = true;
    if ((irq & 0x20U) == 0)
    {
        if (now - since < (phase == APDU ? 500U : 30U)) return false;
        if (phase == ATQA && !ioError && ++misses >= 3U)
        {
            held = false;
            misses = 0;
            if (Get(VERSION) == 0U) ioError = true;
        }
        Restart(now);
        return false;
    }
    n = Get(LEVEL);
    if (n > sizeof response || (Get(ERROR_REG) & 0xdfU) || (Get(CONTROL) & 7U))
    {
        Restart(now);
        return false;
    }
    for (i = 0; i < n; ++i) response[i] = Get(FIFO);
    if (ioError) return false;
    return Advance(response, n, now, event);
}
