#include "homeguard_rtos.h"
#include "stm32f4xx_it.h"
#include "FreeRTOS.h"
#include "task.h"

#ifdef HOMEGUARD_ENABLE_RTT
/* OpenOCD RTT 上行通道 0。控制块放在可由 SWD 访问的普通 SRAM。 */
#define CAPACITY 4096U
typedef struct
{
    const char *name;
    uint8_t *buffer;
    uint32_t capacity;
    volatile uint32_t write, read;
    uint32_t flags;
} UpChannel;

static uint8_t storage[CAPACITY];
static volatile struct
{
    char id[16];
    uint32_t upCount, downCount;
    UpChannel up;
} control = {"SEGGER RTT", 1, 0, {"HomeGuard", storage, CAPACITY, 0, 0, 0}};

static uint32_t sequence;
volatile uint32_t diagDropped;

/* 每条记录 20 字节。满时整条跳过，序号保留缺口。 */
void Diag_Record(uint8_t type, uint32_t a, uint32_t b)
{
    uint32_t record[5];
    uint32_t i, head;
    taskENTER_CRITICAL();
    head = control.up.write;
    record[0] = 0x01004748U | ((uint32_t)type << 16);
    record[1] = sequence++;
    record[2] = SystemTick_GetMilliseconds();
    record[3] = a;
    record[4] = b;
    if (((control.up.read - head - 1U) & (CAPACITY - 1U)) >= sizeof record)
    {
        for (i = 0; i < sizeof record; ++i)
        {
            storage[head] = ((uint8_t *)record)[i];
            head = (head + 1U) & (CAPACITY - 1U);
        }
        __DMB();
        control.up.write = head;
    }
    else
    {
        ++diagDropped;
    }
    taskEXIT_CRITICAL();
}
#else
void Diag_Record(uint8_t type, uint32_t a, uint32_t b)
{
    (void)type;
    (void)a;
    (void)b;
}
#endif
