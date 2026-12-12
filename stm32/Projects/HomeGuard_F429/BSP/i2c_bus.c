#include "i2c_bus.h"
#include "app_config.h"
#include "homeguard_rtos.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include "stm32f4xx_it.h"
#include "stm32f429i_discovery_ioe.h"

static StaticSemaphore_t busMemory;
static SemaphoreHandle_t bus;
static TaskHandle_t uiOwner;
static uint32_t acquiredAt;
static volatile uint32_t busTimeouts;

static void ConfigureController(void)
{
    I2C_InitTypeDef i2c;
    I2C_DeInit(IOE_I2C);
    I2C_StructInit(&i2c);
    i2c.I2C_ClockSpeed = I2C_SPEED;
    i2c.I2C_Ack = I2C_Ack_Enable;
    I2C_Init(IOE_I2C, &i2c);
    I2C_Cmd(IOE_I2C, ENABLE);
}

/* 在启动任务中显式建立 I2C3，IMU 不再依赖触摸芯片初始化成功。 */
void Bus_Init(void)
{
    GPIO_InitTypeDef pins;
    uiOwner = xTaskGetCurrentTaskHandle();
    bus = xSemaphoreCreateMutexStatic(&busMemory);
    configASSERT(bus);
    RCC_APB1PeriphClockCmd(IOE_I2C_CLK, ENABLE);
    RCC_AHB1PeriphClockCmd(IOE_I2C_SCL_GPIO_CLK | IOE_I2C_SDA_GPIO_CLK, ENABLE);
    GPIO_PinAFConfig(IOE_I2C_SCL_GPIO_PORT, IOE_I2C_SCL_SOURCE, IOE_I2C_SCL_AF);
    GPIO_PinAFConfig(IOE_I2C_SDA_GPIO_PORT, IOE_I2C_SDA_SOURCE, IOE_I2C_SDA_AF);
    GPIO_StructInit(&pins);
    pins.GPIO_Mode = GPIO_Mode_AF;
    pins.GPIO_OType = GPIO_OType_OD;
    pins.GPIO_Speed = GPIO_Speed_50MHz;
    pins.GPIO_PuPd = GPIO_PuPd_NOPULL;
    pins.GPIO_Pin = IOE_I2C_SCL_PIN;
    GPIO_Init(IOE_I2C_SCL_GPIO_PORT, &pins);
    pins.GPIO_Pin = IOE_I2C_SDA_PIN;
    GPIO_Init(IOE_I2C_SDA_GPIO_PORT, &pins);
    ConfigureController();
}

void Bus_Recover(void)
{
    I2C_GenerateSTOP(IOE_I2C, ENABLE);
    I2C_SoftwareResetCmd(IOE_I2C, ENABLE);
    I2C_SoftwareResetCmd(IOE_I2C, DISABLE);
    ConfigureController();
}

uint32_t Bus_TimeoutCount(void)
{
    return busTimeouts;
}

bool Bus_Take(void)
{
    const uint32_t start = SystemTick_GetMilliseconds();
    if (xSemaphoreTake(bus, pdMS_TO_TICKS(HG_BUS_WAIT_MS)) != pdTRUE)
    {
        ++busTimeouts;
        Diag_Record(3, HG_BUS_WAIT_MS, busTimeouts);
        return false;
    }
    acquiredAt = SystemTick_GetMilliseconds();
    if (acquiredAt != start) Diag_Record(2, acquiredAt - start, 0);
    return true;
}

void Bus_Give(void)
{
    const uint32_t elapsed = SystemTick_GetMilliseconds() - acquiredAt;
    if (elapsed >= 2U) Diag_Record(4, elapsed, xTaskGetCurrentTaskHandle() != uiOwner);
    xSemaphoreGive(bus);
}
