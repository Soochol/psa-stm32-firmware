#pragma once
#include <stdbool.h>
#include "stm32h7xx_hal.h"
#include "fw_image.h"

// boot_sd.c: SDMMC2, polled, 1-bit, for FatFs' disk_* functions.
bool b_BootSd_Init(void);

// boot_update.c: program STMFW.BIN into sectors 1..6. *pb_erased reports
// whether the application was touched, i.e. whether a failure left it broken.
fwimg_result_t e_Boot_Update(bool* pb_erased);
