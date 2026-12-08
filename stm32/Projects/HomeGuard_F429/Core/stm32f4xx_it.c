/**
  ******************************************************************************
  * @file    Template/stm32f4xx_it.c 
  * @author  MCD Application Team
  * @version V1.0.0
  * @date    20-September-2013
  * @brief   Main Interrupt Service Routines.
  *          This file provides template for all exceptions handler and 
  *          peripherals interrupt service routine.
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; COPYRIGHT 2013 STMicroelectronics</center></h2>
  *
  * Licensed under MCD-ST Liberty SW License Agreement V2, (the "License");
  * You may not use this file except in compliance with the License.
  * You may obtain a copy of the License at:
  *
  *        http://www.st.com/software_license_agreement_liberty_v2
  *
  * Unless required by applicable law or agreed to in writing, software 
  * distributed under the License is distributed on an "AS IS" BASIS, 
  * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  * See the License for the specific language governing permissions and
  * limitations under the License.
  *
  ******************************************************************************
  */

#include "stm32f4xx_it.h"

static volatile uint32_t systemMilliseconds;

#ifndef HOMEGUARD_USE_FREERTOS
bool SystemTick_Init(void)
{
    SystemCoreClockUpdate();
    return SysTick_Config(SystemCoreClock / 1000U) == 0U;
}

#endif

uint32_t SystemTick_GetMilliseconds(void)
{
    return systemMilliseconds;
}

#ifdef HOMEGUARD_USE_FREERTOS
/* FreeRTOS 拥有 SysTick，沿用同一条 1 ms 时间基准供传感器和 LVGL 使用。 */
void vApplicationTickHook(void)
#else
void SysTick_Handler(void)
#endif
{
    ++systemMilliseconds;
}

/* 故障时停在对应的异常入口，便于调试。 */
void HardFault_Handler(void)
{
    while (1)
    {
    }
}

void MemManage_Handler(void)
{
    while (1)
    {
    }
}

void BusFault_Handler(void)
{
    while (1)
    {
    }
}

void UsageFault_Handler(void)
{
    while (1)
    {
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;

    while (1)
    {
    }
}
#endif
