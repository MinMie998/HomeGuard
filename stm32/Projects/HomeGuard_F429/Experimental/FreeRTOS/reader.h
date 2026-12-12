#ifndef HOMEGUARD_READER_H
#define HOMEGUARD_READER_H
#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint8_t source; /* 1 实体卡，2 手机 HCE */
    bool allowed;
} ReaderEvent;

void Reader_Init(void);
bool Reader_Online(void);
bool Reader_Poll(uint32_t now, ReaderEvent *event);
#endif
