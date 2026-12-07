#pragma once
#include <stdbool.h>
#include "stm32h7xx_hal.h"
#include "fw_image.h"

// boot_sd.c: SDMMC2, polled, 1-bit, for FatFs' disk_* functions.
bool b_BootSd_Init(void);

// boot_main.c
void v_Boot_Bkp_Write(uint32_t idx, uint32_t val);
// True while the application area is being read. A half-programmed flash
// word (power cut mid-erase or mid-write) fails ECC and the read faults; the
// fault handler then records FWIMG_BKP_FAULT_MAGIC and resets, and the next
// boot treats the application as missing instead of faulting again.
extern volatile bool b_bootProbing;

// boot_update.c: program STMFW.BIN into sectors 1..6. Sets *pb_erased once
// the application has been touched, i.e. once a failure leaves it broken.
// b_app_ok: the vector table read back valid, so the flash may be hashed to
// skip an update that is already in place.
fwimg_result_t e_Boot_Update(bool b_app_ok, bool* pb_erased);
