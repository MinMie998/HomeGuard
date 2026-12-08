#include "rfid_spi.h"

#include "stm32f4xx.h"
#include "stm32f4xx_it.h"

#define RFID_CS_PIN    GPIO_Pin_4
#define RFID_RESET_PIN GPIO_Pin_3
#define RFID_IRQ_PIN   GPIO_Pin_6
#define SPI_TIMEOUT_MS 2U

static void ConfigureSpi(void)
{
    SPI_InitTypeDef spi;

    SPI_I2S_DeInit(SPI4);
    SPI_StructInit(&spi);
    spi.SPI_Mode = SPI_Mode_Master;
    spi.SPI_NSS = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_32;
    SPI_Init(SPI4, &spi);
    SPI_NSSInternalSoftwareConfig(SPI4, SPI_NSSInternalSoft_Set);
    SPI_Cmd(SPI4, ENABLE);
}

static bool WaitForSpiFlag(uint16_t flag, FlagStatus state)
{
    const uint32_t start = SystemTick_GetMilliseconds();

    while (SPI_I2S_GetFlagStatus(SPI4, flag) != state)
    {
        if (SystemTick_GetMilliseconds() - start >= SPI_TIMEOUT_MS)
        {
            return false;
        }
    }
    return true;
}

void RfidSpi_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE | RCC_AHB1Periph_GPIOF, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SPI4, ENABLE);

    /* PE4 片选和 PE3 复位均为低有效，先写入空闲电平。 */
    GPIO_SetBits(GPIOE, RFID_CS_PIN | RFID_RESET_PIN);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = RFID_CS_PIN | RFID_RESET_PIN;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_Speed = GPIO_Speed_25MHz;
    GPIO_Init(GPIOE, &gpio);

    /* SPI4 模式 0。PE2 为 SCK，PE5 为 MISO，PE6 为 MOSI。 */
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource2, GPIO_AF_SPI4);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource5, GPIO_AF_SPI4);
    GPIO_PinAFConfig(GPIOE, GPIO_PinSource6, GPIO_AF_SPI4);
    gpio.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_5 | GPIO_Pin_6;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    GPIO_Init(GPIOE, &gpio);

    /* PF6（P2-3）接开漏 IRQ，内部上拉也可防止单测未接线时输入浮空。 */
    gpio.GPIO_Pin = RFID_IRQ_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOF, &gpio);

    ConfigureSpi();
}

void RfidSpi_SetReset(bool asserted)
{
    GPIO_WriteBit(GPIOE, RFID_RESET_PIN, asserted ? Bit_RESET : Bit_SET);
}

bool RfidSpi_Transfer(const uint8_t *tx, uint8_t *rx, size_t length)
{
    size_t i;
    uint8_t received;
    bool done;

    if (tx == NULL || length == 0U)
    {
        return false;
    }

    GPIO_ResetBits(GPIOE, RFID_CS_PIN);
    for (i = 0U; i < length; ++i)
    {
        if (!WaitForSpiFlag(SPI_I2S_FLAG_TXE, SET))
        {
            break;
        }
        SPI_I2S_SendData(SPI4, tx[i]);
        if (!WaitForSpiFlag(SPI_I2S_FLAG_RXNE, SET))
        {
            break;
        }
        received = (uint8_t)SPI_I2S_ReceiveData(SPI4);
        if (rx != NULL)
        {
            rx[i] = received;
        }
    }
    done = i == length && WaitForSpiFlag(SPI_I2S_FLAG_BSY, RESET);
    GPIO_SetBits(GPIOE, RFID_CS_PIN);

    if (!done)
    {
        /* 恢复 SPI4，避免残留的接收数据影响下一次传输。 */
        ConfigureSpi();
    }
    return done;
}
