#pragma once
// STM32 firmware update image: what the bootloader and the application agree on.
// Shared by Bootloader/ and the application, and compiled on the host by
// tests/test_fw_image.py. No HAL here.
//
// Flash (STM32H723VG, 1 MB, eight 128 KB sectors, single bank):
//   sector 0     0x08000000  bootloader
//   sectors 1-6  0x08020000  application (768 KB)
//   sector 7     0x080E0000  settings (flash_cfg.c)
//
// Update file STMFW.BIN in the SD card root = fw_image_hdr_t (80 B) + app.bin,
// produced by build-tools/fw_pack.py. The application receives it from the
// ESP32, verifies it and asks for the update (FWIMG_BKP_REQ); the bootloader
// programs it. See docs/STM32_Bootloader.md.
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define FWIMG_FLASH_BASE        0x08000000UL
#define FWIMG_SECTOR_SIZE       0x00020000UL          // 128 KB
#define FWIMG_BOOT_SIZE         FWIMG_SECTOR_SIZE     // sector 0
#define FWIMG_APP_BASE          (FWIMG_FLASH_BASE + FWIMG_BOOT_SIZE)
#define FWIMG_APP_FIRST_SECTOR  1U
#define FWIMG_APP_SECTORS       6U                    // sectors 1..6
#define FWIMG_APP_MAX           (FWIMG_APP_SECTORS * FWIMG_SECTOR_SIZE)
#define FWIMG_FLASH_WORD        32U                   // H7 programming unit
// Programmed last, so an interrupted update never leaves a bootable vector table.
#define FWIMG_VECTOR_SPAN       1024U

#define FWIMG_FILE_NAME         "STMFW.BIN"           // 8.3: the bootloader has no LFN
#define FWIMG_TMP_NAME          "STMFW.TMP"

#define FWIMG_MAGIC             0x57465350UL          // "PSFW" little endian
#define FWIMG_HDR_VERSION       1U
#define FWIMG_HW_ID             0x31415350UL          // "PSA1": PSA1.0 main board, STM32H723VG

typedef struct {
	uint32_t magic;        // FWIMG_MAGIC
	uint16_t hdr_version;  // FWIMG_HDR_VERSION
	uint16_t hdr_size;     // sizeof(fw_image_hdr_t)
	uint32_t hw_id;        // FWIMG_HW_ID
	uint32_t load_addr;    // FWIMG_APP_BASE
	uint32_t app_size;     // bytes of app.bin that follow the header
	uint32_t reserved0;
	uint8_t  sha256[32];   // of app.bin
	char     version[16];  // STM_FW_VERSION, NUL padded (informational)
	uint32_t reserved1;
	uint32_t hdr_crc32;    // CRC-32 (IEEE) of the bytes before this field
} fw_image_hdr_t;

_Static_assert(sizeof(fw_image_hdr_t) == 80, "fw_image_hdr_t layout changed");

// Header checks, in the order they are made.
typedef enum {
	FWIMG_HDR_OK = 0,
	FWIMG_HDR_BAD_MAGIC,
	FWIMG_HDR_BAD_VERSION,
	FWIMG_HDR_BAD_CRC,
	FWIMG_HDR_BAD_HW,
	FWIMG_HDR_BAD_ADDR,
	FWIMG_HDR_BAD_SIZE,
} fwimg_hdr_check_t;

fwimg_hdr_check_t e_FwImg_Check_Header(const fw_image_hdr_t* p_hdr, uint32_t u32_file_size);

uint32_t u32_FwImg_Crc32(uint32_t u32_crc, const void* p_data, size_t len);

// A vector table the bootloader may jump to: initial SP inside RAM, reset
// handler inside the application, Thumb bit set. Erased flash (0xFFFFFFFF)
// fails, which is what makes the vector-table-last order safe.
bool b_FwImg_Vectors_Valid(uint32_t u32_sp, uint32_t u32_reset);

// RTC backup registers (BKP0 is the application's warm-boot marker; keep away).
#define FWIMG_BKP_REQ_IDX       31U                   // application -> bootloader
#define FWIMG_BKP_REQ_MAGIC     0x55504454UL          // "TDPU": apply STMFW.BIN
#define FWIMG_BKP_RES_IDX       30U                   // bootloader -> application
#define FWIMG_BKP_RES_TAG       0xB0070000UL          // | fwimg_result_t; read once and cleared
#define FWIMG_BKP_FAULT_IDX     29U                   // bootloader -> itself, across one reset
#define FWIMG_BKP_FAULT_MAGIC   0x544C4146UL          // "FALT": reading the application faulted

// Outcome of the last update attempt, reported by the application (reqFwStatus).
typedef enum {
	FWIMG_RES_NONE = 0,       // no attempt since the application last looked
	FWIMG_RES_APPLIED,        // programmed and verified
	FWIMG_RES_CURRENT,        // flash already held this image; nothing written
	FWIMG_RES_NO_CARD,
	FWIMG_RES_NO_FILE,
	FWIMG_RES_BAD_HEADER,
	FWIMG_RES_BAD_FILE,       // file shorter than the header says, or SHA-256 mismatch
	FWIMG_RES_ERASE_FAIL,
	FWIMG_RES_PROGRAM_FAIL,
	FWIMG_RES_VERIFY_FAIL,    // flash read back differs from the image
} fwimg_result_t;
