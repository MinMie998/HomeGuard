#include "stm32f4xx.h"
#include "mpu6050.h"
#include "stm32f4xx_it.h"

#define MPU6050_ADDRESS      (0x68U << 1)
#define REG_WHO_AM_I         0x75U
#define REG_PWR_MGMT_1       0x6BU
#define REG_PWR_MGMT_2       0x6CU
#define REG_SMPLRT_DIV       0x19U
#define REG_CONFIG           0x1AU
#define REG_GYRO_CONFIG      0x1BU
#define REG_ACCEL_CONFIG     0x1CU
#define REG_ACCEL_XOUT_H     0x3BU
#define I2C_TIMEOUT_MS       3U
#define I2C_ERRORS_SR1       (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_AF | I2C_SR1_OVR)
#define I2C_ERROR_FLAGS      (I2C_FLAG_BERR | I2C_FLAG_ARLO | I2C_FLAG_AF | I2C_FLAG_OVR)

/* RTOS 通过公共总线模块管理 PA8 和 PC9，裸机沿用触摸 BSP。 */
#ifdef HOMEGUARD_USE_FREERTOS
#include "i2c_bus.h"
#endif
static bool WaitForFlag(uint32_t flag, FlagStatus expected)
{
    const uint32_t start = SystemTick_GetMilliseconds();

    while (I2C_GetFlagStatus(I2C3, flag) != expected)
    {
        if ((I2C3->SR1 & I2C_ERRORS_SR1) != 0U ||
            SystemTick_GetMilliseconds() - start >= I2C_TIMEOUT_MS)
        {
            return false;
        }
    }
    return (I2C3->SR1 & I2C_ERRORS_SR1) == 0U;
}

static void AbortTransfer(void)
{
    if ((I2C3->SR2 & I2C_SR2_MSL) != 0U)
    {
        I2C_GenerateSTOP(I2C3, ENABLE);
    }
    I2C_ClearFlag(I2C3, I2C_ERROR_FLAGS);
#ifdef HOMEGUARD_USE_FREERTOS
    /* 未接模块产生的普通 NACK 只结束事务，持续忙才复位控制器。 */
    if (!WaitForFlag(I2C_FLAG_BUSY, RESET)) Bus_Recover();
#endif
}

static bool SendAddress(uint8_t direction)
{
    I2C_GenerateSTART(I2C3, ENABLE);
    if (!WaitForFlag(I2C_FLAG_SB, SET))
    {
        return false;
    }
    I2C_Send7bitAddress(I2C3, MPU6050_ADDRESS, direction);
    return WaitForFlag(I2C_FLAG_ADDR, SET);
}

static bool SelectRegister(uint8_t reg)
{
    if (!WaitForFlag(I2C_FLAG_BUSY, RESET) || !SendAddress(I2C_Direction_Transmitter))
    {
        return false;
    }
    (void)I2C3->SR2; /* 读取 SR1 后再读 SR2，清除 ADDR 标志。 */
    I2C_SendData(I2C3, reg);
    return WaitForFlag(I2C_FLAG_BTF, SET);
}

static bool WriteRegister(uint8_t reg, uint8_t value)
{
    if (SelectRegister(reg))
    {
        I2C_SendData(I2C3, value);
        if (WaitForFlag(I2C_FLAG_BTF, SET))
        {
            I2C_GenerateSTOP(I2C3, ENABLE);
            return true;
        }
    }
    AbortTransfer();
    return false;
}

/* 读取 1 字节设备标识，或连续读取 14 字节原始采样。 */
static bool ReadRegisters(uint8_t reg, uint8_t *data, uint8_t count)
{
    const uint16_t savedAck = I2C3->CR1 & I2C_CR1_ACK;
    uint32_t primask;
    bool ok = false;

    if (SelectRegister(reg))
    {
        I2C_AcknowledgeConfig(I2C3, (count == 1U) ? DISABLE : ENABLE);
        if (SendAddress(I2C_Direction_Receiver))
        {
            if (count == 1U)
            {
                primask = __get_PRIMASK();
                __disable_irq();
                (void)I2C3->SR2;
                I2C_GenerateSTOP(I2C3, ENABLE);
                __set_PRIMASK(primask);
                ok = WaitForFlag(I2C_FLAG_RXNE, SET);
                if (ok)
                {
                    *data = I2C_ReceiveData(I2C3);
                }
            }
            else
            {
                (void)I2C3->SR2;
                while (count > 3U && WaitForFlag(I2C_FLAG_BTF, SET))
                {
                    *data++ = I2C_ReceiveData(I2C3);
                    --count;
                }
                if (count == 3U && WaitForFlag(I2C_FLAG_BTF, SET))
                {
                    I2C_AcknowledgeConfig(I2C3, DISABLE);
                    *data++ = I2C_ReceiveData(I2C3);
                    if (WaitForFlag(I2C_FLAG_BTF, SET))
                    {
                        I2C_GenerateSTOP(I2C3, ENABLE);
                        *data++ = I2C_ReceiveData(I2C3);
                        *data = I2C_ReceiveData(I2C3);
                        ok = true;
                    }
                }
            }
        }
    }
    if (!ok)
    {
        AbortTransfer();
    }
    I2C_AcknowledgeConfig(I2C3, (savedAck != 0U) ? ENABLE : DISABLE);
    return ok;
}

static int16_t DecodeAxis(const uint8_t *bytes)
{
    return (int16_t)((uint16_t)bytes[0] << 8 | bytes[1]);
}

bool Mpu6050_Init(void)
{
    uint8_t identity;

    return ReadRegisters(REG_WHO_AM_I, &identity, 1U) && identity == 0x68U &&
           WriteRegister(REG_PWR_MGMT_1, 0x01U) &&
           WriteRegister(REG_PWR_MGMT_2, 0x00U) &&
           WriteRegister(REG_GYRO_CONFIG, 0x00U) &&
           WriteRegister(REG_ACCEL_CONFIG, 0x00U) &&
           /* 低通滤波带宽为陀螺仪 20 Hz、加速度计 21 Hz。 */
           WriteRegister(REG_CONFIG, 0x04U) &&
           WriteRegister(REG_SMPLRT_DIV, 9U); /* 1 kHz / (1 + 9) = 100 Hz. */
}

bool Mpu6050_Read(Mpu6050Sample *sample)
{
    uint8_t data[14];

    if (!ReadRegisters(REG_ACCEL_XOUT_H, data, sizeof data))
    {
        return false;
    }
    sample->ax = DecodeAxis(&data[0]);
    sample->ay = DecodeAxis(&data[2]);
    sample->az = DecodeAxis(&data[4]);
    sample->gx = DecodeAxis(&data[8]);
    sample->gy = DecodeAxis(&data[10]);
    sample->gz = DecodeAxis(&data[12]);
    return true;
}
