#ifndef __JH_PSU_H
#define __JH_PSU_H

// PSU image: only the left IMU/FSR board is fitted. The right IMU (0x69) and
// right FSR (0x49) on I2C2 are never probed, configured or read, and their
// fields go to ESP32 as 0 in the unchanged sensing frame. Selected by
// platformio.ini env stm32_psu; every other build keeps both boards.
#ifndef PSA_PSU
#define PSA_PSU 0
#endif

#if PSA_PSU != 0 && PSA_PSU != 1
#error "PSA_PSU must be 0 or 1"
#endif

#endif
