#ifndef HOMEGUARD_TOUCH_H
#define HOMEGUARD_TOUCH_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    bool pressed;
    bool hasCoordinate;
    uint16_t x;
    uint16_t y;
} TouchSample;

bool Touch_Init(void);
/* 已按下或正在等待松手时，即使 FIFO 为空也要读触摸状态。 */
bool Touch_Read(bool checkRelease, TouchSample *sample);

#endif
