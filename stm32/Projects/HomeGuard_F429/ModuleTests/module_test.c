#include <stdio.h>

#include "stm32f429i_discovery.h"
#include "stm32f4xx_it.h"
#include "uart.h"

#if defined(HOMEGUARD_TEST_PIR) == defined(HOMEGUARD_TEST_RFID)
#error Select exactly one module test.
#endif

#define REPORT_INTERVAL_MS 1000U

#if defined(HOMEGUARD_TEST_PIR)

#include "pir.h"

static void Module_Init(void)
{
    Pir_Init();
    printf("HomeGuard PIR test: HC-SR501 OUT on PD7\r\n");
}

static void Module_Poll(uint32_t now)
{
    static uint32_t lastReport;
    static bool reported;
    static bool previousHigh;
    const bool high = Pir_IsMotionDetected();

    /* 电平变化立即记录，稳定时每秒输出一次，便于观察预热状态。 */
    if (!reported || high != previousHigh || now - lastReport >= REPORT_INTERVAL_MS)
    {
        lastReport = now;
        reported = true;
        previousHigh = high;
        if (high)
        {
            STM_EVAL_LEDOn(LED3);
        }
        else
        {
            STM_EVAL_LEDOff(LED3);
        }
        printf("PIR PD7: OUT=%u, time=%lu ms\r\n", high ? 1U : 0U, (unsigned long)now);
    }
}

#else

#include "rfid_spi.h"

#define MFRC522_VERSION_REG 0x37U
#define MFRC522_READ_BIT    0x80U
#define RESET_HOLD_MS          2U
#define RESET_SETTLE_MS       50U

static void DelayMs(uint32_t duration)
{
    const uint32_t start = SystemTick_GetMilliseconds();

    while (SystemTick_GetMilliseconds() - start < duration)
    {
        __WFI();
    }
}

static void Module_Init(void)
{
    RfidSpi_Init();
    RfidSpi_SetReset(true);
    DelayMs(RESET_HOLD_MS);
    RfidSpi_SetReset(false);
    DelayMs(RESET_SETTLE_MS);
    printf("HomeGuard RFID test: MFRC522 VersionReg on SPI4\r\n");
}

static void Module_Poll(uint32_t now)
{
    static uint32_t lastReport;
    static bool reported;
    /* 第一字节为读标志和寄存器地址，第二字节用于移入版本读数。 */
    const uint8_t command[] = {MFRC522_READ_BIT | (MFRC522_VERSION_REG << 1), 0U};
    uint8_t reply[sizeof command];

    if (reported && now - lastReport < REPORT_INTERVAL_MS)
    {
        return;
    }
    reported = true;
    lastReport = now;

    if (!RfidSpi_Transfer(command, reply, sizeof command))
    {
        STM_EVAL_LEDOff(LED3);
        printf("RFID SPI4: transfer timeout\r\n");
        return;
    }

    if (reply[1] == 0x91U || reply[1] == 0x92U)
    {
        STM_EVAL_LEDOn(LED3);
        printf("RFID SPI4: VersionReg=0x%02X (MFRC522)\r\n", (unsigned int)reply[1]);
    }
    else
    {
        STM_EVAL_LEDOff(LED3);
        printf("RFID SPI4: VersionReg=0x%02X (verify chip and wiring)\r\n", (unsigned int)reply[1]);
    }
}

#endif

int main(void)
{
    Uart_Init();
    STM_EVAL_LEDInit(LED3);
    STM_EVAL_LEDOff(LED3);

    if (!SystemTick_Init())
    {
        printf("SysTick initialization failed\r\n");
        while (1)
        {
            __WFI();
        }
    }

    Module_Init();
    while (1)
    {
        Module_Poll(SystemTick_GetMilliseconds());
        __WFI();
    }
}
