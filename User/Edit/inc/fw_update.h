#pragma once
// Firmware update over the ESP32 link: ctrlFwBegin/Data/End/Apply/Abort and
// reqFwStatus. Receives into STMFW.BIN on the SD card, then hands over to the
// bootloader. Wire format: docs/STM32_Bootloader.md.
#include <stdint.h>

#define FWUP_PROTO_VERSION	1U
#define FWUP_STATUS_LEN		11U

// Reads (and clears) what the bootloader left after the last update attempt.
// After MX_RTC_Init.
void v_FwUpdate_Init(void);

// Each returns the ACK result byte (fwrx_res_t).
uint8_t u8_FwUpdate_Begin(const uint8_t* pu8_data, uint8_t u8_len);
uint8_t u8_FwUpdate_Data(const uint8_t* pu8_data, uint8_t u8_len, uint32_t* pu32_next);
uint8_t u8_FwUpdate_End(uint32_t* pu32_received);
uint8_t u8_FwUpdate_Apply(void);
uint8_t u8_FwUpdate_Abort(void);

// reqFwStatus payload, FWUP_STATUS_LEN bytes.
void v_FwUpdate_Status(uint8_t* pu8_out);

// Main loop: performs the reset ctrlFwApply asked for once its ACK has left.
void v_FwUpdate_Handler(void);
