#ifndef HOMEGUARD_HC_SR04_H
#define HOMEGUARD_HC_SR04_H

#include <stdint.h>

typedef enum
{
    HC_SR04_PENDING,
    HC_SR04_VALID,
    HC_SR04_NO_ECHO,
    HC_SR04_OUT_OF_RANGE
} HcSr04Result;

void HcSr04_Init(void);
void HcSr04_Start(void);
HcSr04Result HcSr04_Read(uint32_t *distanceMm);

#endif
