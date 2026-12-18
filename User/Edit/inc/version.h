#ifndef __JH_VERSION_H
#define __JH_VERSION_H

// STM32 firmware version, reported verbatim in reqDeviceVersion(0x46). Bumped
// by hand at release only, and carries a -dev suffix in between: the response
// has no build-timestamp field, so without the marker two different in-progress
// builds are indistinguishable on the wire. Drop the suffix when releasing.
// See CLAUDE.md, Versioning.
//
// The wire field is 16 B ASCII with 0x00 padding, and all-zero is reserved by
// the spec for "unknown" -- so this string must never be empty.
#include "sensor_only.h"
#include "fast_sensors.h"
#include "psu.h"

#define STM_FW_BASE_VERSION	"1.0.1-dev"

// The sensor-only image is told apart on the wire by a -so suffix, matching
// the ESP32 sensor-only build (E:1.0.0-so). The fast sensing image carries -fs
// so the PC can tell ToF/IR update faster than the 10 Hz STAT stream. The PSU
// image (left IMU/FSR only) carries -psu so its all-zero right fields are not
// mistaken for a failed right board. PSU and fast sensing combine as -psu-fs:
// -fs stays last because the PC detects the fast build by the version ending.
#if PSA_SENSOR_ONLY && (PSA_FAST_SENSORS || PSA_PSU)
#error "PSA_SENSOR_ONLY excludes PSA_FAST_SENSORS and PSA_PSU"
#elif PSA_SENSOR_ONLY
#define STM_FW_VERSION		STM_FW_BASE_VERSION "-so"
#elif PSA_PSU && PSA_FAST_SENSORS
#define STM_FW_VERSION		STM_FW_BASE_VERSION "-psu-fs"
#elif PSA_FAST_SENSORS
#define STM_FW_VERSION		STM_FW_BASE_VERSION "-fs"
#elif PSA_PSU
#define STM_FW_VERSION		STM_FW_BASE_VERSION "-psu"
#else
#define STM_FW_VERSION		STM_FW_BASE_VERSION
#endif

// The wire field is 16 B; sizeof counts the terminating NUL the wire omits.
_Static_assert(sizeof(STM_FW_VERSION) <= 17, "STM_FW_VERSION exceeds the 16 B wire field");

#endif
