#include "stm32f4xx.h"

uint32_t SystemCoreClock = HSI_VALUE;

void SystemInit(void)
{
    /* 复位后保持 HSI，不依赖外部晶振即可用 UART5 恢复固件。 */
    SCB->VTOR = FLASH_BASE;
}
