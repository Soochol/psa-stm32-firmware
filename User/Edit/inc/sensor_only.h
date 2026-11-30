#ifndef __JH_SENSOR_ONLY_H
#define __JH_SENSOR_ONLY_H

// Sensor-only image: only the IMU and FSR are fitted. ToF, IR (MLX90640),
// both AS6221 temperature sensors and GPS are absent, so boot must not wait
// for them or raise their init errors (GPS already skips gracefully). With no
// IR feedback the heater must never be driven and FORCE_UP/ON/DOWN must never
// be entered. The ES8388 audio codec is still required at boot. Pairs with the
// ESP32 esp32_sensor_only build. Selected by platformio.ini env
// stm32_sensor_only; every other build keeps the normal behaviour.
#ifndef PSA_SENSOR_ONLY
#define PSA_SENSOR_ONLY 0
#endif

#if PSA_SENSOR_ONLY != 0 && PSA_SENSOR_ONLY != 1
#error "PSA_SENSOR_ONLY must be 0 or 1"
#endif

#endif
