#ifndef __JH_FAST_SENSORS_H
#define __JH_FAST_SENSORS_H

// Fast sensing image: ToF ranges back-to-back at the VL53L0X minimum 20 ms
// timing budget and is polled every 5 ms (new distance every ~22 ms instead
// of 100 ms), and the MLX90640 runs at 32 Hz (temperature every ~62 ms
// instead of ~125 ms). Aimed at the RD-W4 sensing response (<= 50 ms).
// Selected by platformio.ini envs stm32_fast / stm32_fast_perf; every other
// build keeps the normal 100 ms ToF and 16 Hz IR behaviour unchanged.
#ifndef PSA_FAST_SENSORS
#define PSA_FAST_SENSORS 0
#endif

#if PSA_FAST_SENSORS != 0 && PSA_FAST_SENSORS != 1
#error "PSA_FAST_SENSORS must be 0 or 1"
#endif

#endif
