#include <assert.h>
#include <stdio.h>

#include "imu_motion.h"

int main(void)
{
    const Mpu6050Sample idle = {0, 0, 16384, 0, 0, 0};
    const ImuMotion *motion;
    uint32_t timestamp = UINT32_MAX - 10u;
    unsigned sample;

    ImuMotion_BeginReference();
    motion = ImuMotion_Update(&idle, timestamp);
    assert(motion->calibrationPercent == 1u);
    timestamp += 20u;
    motion = ImuMotion_Update(&idle, timestamp);
    assert(motion->calibrationPercent == 2u); /* 1 ms 时基回绕 */

    timestamp += 101u;
    motion = ImuMotion_Update(&idle, timestamp);
    assert(!motion->needsReference && !motion->ready && motion->calibrationPercent == 1u);
    for (sample = 1; sample < 100; ++sample) {
        timestamp += 20u;
        motion = ImuMotion_Update(&idle, timestamp);
    }
    assert(motion->ready && motion->stationary);
    timestamp += 101u;
    motion = ImuMotion_Update(&idle, timestamp);
    assert(motion->needsReference && !motion->ready);
    assert(ImuMotion_Update(&idle, timestamp + 20u)->needsReference);
    puts("PASS: IMU startup gap resumes calibration, post-reference gap invalidates, tick wraps");
}
