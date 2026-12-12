#include "touch.h"

#include "stm32f429i_discovery_ioe.h"

#ifdef HOMEGUARD_USE_FREERTOS
#include "i2c_bus.h"
#endif
static uint32_t timeoutCount;

uint8_t IOE_TimeoutUserCallback(void)
{
#ifdef HOMEGUARD_USE_FREERTOS
    ++timeoutCount;
    Bus_Recover();
#else
    I2C_InitTypeDef i2c;

    ++timeoutCount;
    /* 恢复板载触摸和 MPU6050 共用的 I²C3。引脚复用已由 IOE_Config 设置。 */
    I2C_GenerateSTOP(IOE_I2C, ENABLE);
    I2C_SoftwareResetCmd(IOE_I2C, ENABLE);
    I2C_SoftwareResetCmd(IOE_I2C, DISABLE);
    I2C_DeInit(IOE_I2C);
    I2C_StructInit(&i2c);
    i2c.I2C_ClockSpeed = I2C_SPEED;
    i2c.I2C_Ack = I2C_Ack_Enable;
    I2C_Init(IOE_I2C, &i2c);
    I2C_Cmd(IOE_I2C, ENABLE);
#endif
    return 0U;
}

bool Touch_Init(void)
{
    const uint32_t before = timeoutCount;

    return IOE_Config() == IOE_OK &&
           (I2C_ReadDeviceRegister(IOE_REG_TP_CTRL) & 0x01U) != 0U &&
           timeoutCount == before;
}

bool Touch_Read(bool checkRelease, TouchSample *sample)
{
    const uint32_t before = timeoutCount;
    TouchSample current = {0};

    current.hasCoordinate = I2C_ReadDeviceRegister(IOE_REG_FIFO_SIZE) != 0U;
    if (timeoutCount != before)
    {
        return false;
    }
    if (current.hasCoordinate)
    {
        const TP_STATE *touch = IOE_TP_GetState();

        current.pressed = touch->TouchDetected != 0U;
        current.x = touch->X;
        current.y = touch->Y;
    }
    else if (checkRelease)
    {
        current.pressed = (I2C_ReadDeviceRegister(IOE_REG_TP_CTRL) & 0x80U) != 0U;
    }
    if (timeoutCount != before)
    {
        return false;
    }

    *sample = current;
    return true;
}
