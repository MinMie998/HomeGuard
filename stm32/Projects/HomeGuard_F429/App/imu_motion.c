#include "imu_motion.h"
#include <math.h>
#include <string.h>

#define ACCEL_LSB_PER_G          16384.0f
#define GYRO_LSB_PER_DPS           131.0f
#define DEG_TO_RAD                  0.01745329252f
#define RAD_TO_DEG                 57.29577951f
#define CALIBRATION_SAMPLES        100U
#define MAX_SAMPLE_GAP_MS          100U
#define CALIBRATION_MAX_RATE        20.0f
#define CALIBRATION_RATE_CHANGE      0.75f
#define QUIET_GYRO_DPS              0.35f
#define QUIET_ACCEL_STEP_G          0.025f
#define QUIET_TIME_MS              600U
#define GRAVITY_TIME_CONSTANT_S      0.45f
#define ACCEL_MIN_G                 0.90f
#define ACCEL_MAX_G                 1.10f

typedef struct
{
    float x, y, z;
} Vector;

static ImuMotion motion;
static Vector gyroBias;
static Vector gyroMean;
static Vector accelMean;
static Vector up;
static Vector previousAccel;
static uint32_t previousMs;
static uint16_t calibrationSamples;
static uint16_t quietMs;
static bool havePrevious;
static float turnDegrees;

static Vector VectorOf(float x, float y, float z)
{
    Vector vector;

    vector.x = x;
    vector.y = y;
    vector.z = z;
    return vector;
}

static float Dot(Vector a, Vector b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vector Subtract(Vector a, Vector b)
{
    return VectorOf(a.x - b.x, a.y - b.y, a.z - b.z);
}

static float DistanceSquared(Vector a, Vector b)
{
    const Vector difference = Subtract(a, b);
    return Dot(difference, difference);
}

static Vector Blend(Vector previous, Vector sample, float weight)
{
    return VectorOf(previous.x + (sample.x - previous.x) * weight,
                    previous.y + (sample.y - previous.y) * weight,
                    previous.z + (sample.z - previous.z) * weight);
}

static Vector Normalize(Vector a)
{
    const float inverseLength = 1.0f / sqrtf(Dot(a, a));
    return VectorOf(a.x * inverseLength, a.y * inverseLength, a.z * inverseLength);
}

static int32_t RoundSigned(float value)
{
    return (int32_t)(value + ((value < 0.0f) ? -0.5f : 0.5f));
}

static void UpdateReading(void)
{
    motion.rollTenths = RoundSigned(atan2f(up.y, up.z) * RAD_TO_DEG * 10.0f);
    motion.pitchTenths = RoundSigned(atan2f(-up.x, sqrtf(up.y * up.y + up.z * up.z)) *
                                     RAD_TO_DEG * 10.0f);
    motion.turnTenths = RoundSigned(turnDegrees * 10.0f);
    motion.biasXMilliDps = RoundSigned(gyroBias.x * 1000.0f);
    motion.biasYMilliDps = RoundSigned(gyroBias.y * 1000.0f);
    motion.biasZMilliDps = RoundSigned(gyroBias.z * 1000.0f);
}

void ImuMotion_BeginReference(void)
{
    memset(&motion, 0, sizeof motion);
    calibrationSamples = 0U;
    quietMs = 0U;
    turnDegrees = 0.0f;
    havePrevious = false;
}

void ImuMotion_InvalidateReference(void)
{
    ImuMotion_BeginReference();
    motion.needsReference = true;
}

static void Calibrate(Vector gyro, Vector accel, bool accelSteady)
{
    float weight;

    if (!accelSteady || Dot(gyro, gyro) > CALIBRATION_MAX_RATE * CALIBRATION_MAX_RATE)
    {
        calibrationSamples = 0U;
        motion.calibrationPercent = 0U;
        return;
    }
    if (calibrationSamples != 0U &&
        (DistanceSquared(gyro, gyroMean) > CALIBRATION_RATE_CHANGE * CALIBRATION_RATE_CHANGE ||
         DistanceSquared(accel, accelMean) > QUIET_ACCEL_STEP_G * QUIET_ACCEL_STEP_G))
    {
        calibrationSamples = 0U;
    }

    ++calibrationSamples;
    weight = 1.0f / calibrationSamples;
    gyroMean = Blend(gyroMean, gyro, weight);
    accelMean = Blend(accelMean, accel, weight);
    motion.calibrationPercent = (uint8_t)(100U * calibrationSamples / CALIBRATION_SAMPLES);
    if (calibrationSamples == CALIBRATION_SAMPLES)
    {
        gyroBias = gyroMean;
        up = Normalize(accelMean);
        quietMs = QUIET_TIME_MS;
        motion.ready = true;
        motion.stationary = true;
        UpdateReading();
    }
}

const ImuMotion *ImuMotion_Update(const Mpu6050Sample *sample, uint32_t timestampMs)
{
    const Vector accel = VectorOf(sample->ax / ACCEL_LSB_PER_G,
                                 sample->ay / ACCEL_LSB_PER_G,
                                 sample->az / ACCEL_LSB_PER_G);
    const Vector gyro = VectorOf(sample->gx / GYRO_LSB_PER_DPS,
                                sample->gy / GYRO_LSB_PER_DPS,
                                sample->gz / GYRO_LSB_PER_DPS);
    const float accelSquared = Dot(accel, accel);
    const bool accelUsable = accelSquared >= ACCEL_MIN_G * ACCEL_MIN_G &&
                             accelSquared <= ACCEL_MAX_G * ACCEL_MAX_G;
    uint32_t elapsedMs = havePrevious ? timestampMs - previousMs : 0U;
    bool accelSteady;
    float dt;
    Vector rate;
    Vector predictedUp;

    if (elapsedMs > MAX_SAMPLE_GAP_MS)
    {
        if (motion.ready)
        {
            ImuMotion_InvalidateReference();
        }
        else
        {
            /* 尚未开始积分。重新累计校准样本，避免上电卡顿中止自动归零。 */
            ImuMotion_BeginReference();
        }
        elapsedMs = 0U;
    }
    if (motion.needsReference || (havePrevious && elapsedMs == 0U))
    {
        return &motion;
    }
    accelSteady = accelUsable && (!havePrevious || DistanceSquared(accel, previousAccel) <=
                                 QUIET_ACCEL_STEP_G * QUIET_ACCEL_STEP_G);
    dt = elapsedMs * 0.001f;

    previousAccel = accel;
    previousMs = timestampMs;
    havePrevious = true;

    if (!motion.ready)
    {
        Calibrate(gyro, accel, accelSteady);
        return &motion;
    }

    rate = Subtract(gyro, gyroBias);
    /* 静止判断只用于显示。低速转动仍参与积分，零偏在关门归零时测定。 */
    if (accelSteady && Dot(rate, rate) <= QUIET_GYRO_DPS * QUIET_GYRO_DPS)
    {
        if (quietMs < QUIET_TIME_MS)
        {
            quietMs = (uint16_t)(quietMs + elapsedMs);
        }
    }
    else
    {
        quietMs = 0U;
    }
    motion.stationary = quietMs >= QUIET_TIME_MS;
    /* 将角速度投影到竖直方向，再积分计算相对转角。 */
    turnDegrees += Dot(rate, up) * dt;
    if (turnDegrees > 180.0f)
    {
        turnDegrees -= 360.0f;
    }
    else if (turnDegrees < -180.0f)
    {
        turnDegrees += 360.0f;
    }

    /* 在传感器坐标系内，重力向量的旋转方向与传感器相反。 */
    predictedUp.x = up.x + (up.y * rate.z - up.z * rate.y) * DEG_TO_RAD * dt;
    predictedUp.y = up.y + (up.z * rate.x - up.x * rate.z) * DEG_TO_RAD * dt;
    predictedUp.z = up.z + (up.x * rate.y - up.y * rate.x) * DEG_TO_RAD * dt;
    if (accelSteady)
    {
        predictedUp = Blend(predictedUp, Normalize(accel), dt / (GRAVITY_TIME_CONSTANT_S + dt));
    }
    up = Normalize(predictedUp);
    UpdateReading();
    return &motion;
}
