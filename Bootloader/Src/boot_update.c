// Program STMFW.BIN from the SD card into the application sectors.
//
// Order is what makes a power cut at any point recoverable:
//  1. the whole file is hashed and must match its header before anything is
//     erased, so a bad card or a bad file never costs the running application;
//  2. the application is erased and programmed from byte FWIMG_VECTOR_SPAN on;
//  3. the vector table goes in last, and within it the flash word holding the
//     initial SP and reset handler. Until then those read as erased flash,
//     which b_FwImg_Vectors_Valid() refuses, and the request in the RTC backup
//     register is still set, so the next reset starts over;
//  4. the flash is hashed and compared with the header.
#include <string.h>
#include "boot.h"
#include "ff.h"
#include "sha256.h"

#define IO_CHUNK	4096U

static FATFS fs;
static FIL file;
static uint8_t buf[IO_CHUNK] __attribute__((aligned(32)));

static bool b_file_sha(uint32_t u32_size, uint8_t out[32]){
	sha256_ctx_t c;
	v_Sha256_Init(&c);
	while(u32_size){
		UINT n = u32_size > IO_CHUNK ? IO_CHUNK : u32_size;
		UINT got = 0;
		if(f_read(&file, buf, n, &got) != FR_OK || got != n) return false;
		v_Sha256_Update(&c, buf, n);
		u32_size -= n;
	}
	v_Sha256_Final(&c, out);
	return true;
}

static void v_flash_sha(uint32_t u32_size, uint8_t out[32]){
	sha256_ctx_t c;
	v_Sha256_Init(&c);
	b_bootProbing = true;
	v_Sha256_Update(&c, (const void*)FWIMG_APP_BASE, u32_size);
	b_bootProbing = false;
	v_Sha256_Final(&c, out);
}

static bool b_erase(uint32_t u32_size){
	FLASH_EraseInitTypeDef er = {0};
	uint32_t bad = 0;
	er.TypeErase = FLASH_TYPEERASE_SECTORS;
	er.Banks = FLASH_BANK_1;
	er.Sector = FWIMG_APP_FIRST_SECTOR;
	er.NbSectors = (u32_size + FWIMG_SECTOR_SIZE - 1U) / FWIMG_SECTOR_SIZE;
	er.VoltageRange = FLASH_VOLTAGE_RANGE_3;
	return HAL_FLASHEx_Erase(&er, &bad) == HAL_OK;
}

// Copy [from, to) of the image (offsets into app.bin) from the file to flash.
static bool b_program(uint32_t u32_from, uint32_t u32_to){
	if(f_lseek(&file, sizeof(fw_image_hdr_t) + u32_from) != FR_OK) return false;
	uint32_t addr = FWIMG_APP_BASE + u32_from;
	while(u32_from < u32_to){
		UINT n = (u32_to - u32_from) > IO_CHUNK ? IO_CHUNK : (u32_to - u32_from);
		UINT got = 0;
		if(f_read(&file, buf, n, &got) != FR_OK || got != n) return false;
		// The tail of the last flash word keeps the erased value.
		UINT padded = (n + FWIMG_FLASH_WORD - 1U) & ~(FWIMG_FLASH_WORD - 1U);
		memset(&buf[n], 0xFF, padded - n);
		for(UINT i = 0; i < padded; i += FWIMG_FLASH_WORD){
			if(HAL_FLASH_Program(FLASH_TYPEPROGRAM_FLASHWORD, addr, (uint32_t)&buf[i]) != HAL_OK) return false;
			addr += FWIMG_FLASH_WORD;
		}
		u32_from += n;
	}
	return true;
}

fwimg_result_t e_Boot_Update(bool b_app_ok, bool* pb_erased){
	static fw_image_hdr_t hdr;
	uint8_t sha[32];
	*pb_erased = false;

	if(!b_BootSd_Init() || f_mount(&fs, "", 1) != FR_OK) return FWIMG_RES_NO_CARD;
	if(f_open(&file, FWIMG_FILE_NAME, FA_READ) != FR_OK) return FWIMG_RES_NO_FILE;

	UINT got = 0;
	if(f_read(&file, &hdr, sizeof(hdr), &got) != FR_OK || got != sizeof(hdr) ||
	   e_FwImg_Check_Header(&hdr, (uint32_t)f_size(&file)) != FWIMG_HDR_OK){
		return FWIMG_RES_BAD_HEADER;
	}
	if(!b_file_sha(hdr.app_size, sha) || memcmp(sha, hdr.sha256, 32) != 0) return FWIMG_RES_BAD_FILE;

	// Already there: a power cut between the last flash word and clearing the
	// request lands here. Only hashed when the vector table is in place, since
	// that is written last and so marks a fully programmed application.
	if(b_app_ok){
		v_flash_sha(hdr.app_size, sha);
		if(memcmp(sha, hdr.sha256, 32) == 0) return FWIMG_RES_CURRENT;
	}

	fwimg_result_t res;
	HAL_FLASH_Unlock();
	// A corrected ECC error from reading a half-written word (SNECCERR) is in
	// FLASH_FLAG_ALL_ERRORS_BANK1, and HAL_FLASHEx_Erase refuses to start while
	// any of those is set.
	__HAL_FLASH_CLEAR_FLAG_BANK1(FLASH_FLAG_ALL_ERRORS_BANK1);
	*pb_erased = true;
	if(!b_erase(hdr.app_size)){
		res = FWIMG_RES_ERASE_FAIL;
	}
	else if(!b_program(FWIMG_VECTOR_SPAN, hdr.app_size) ||
	        !b_program(FWIMG_FLASH_WORD, FWIMG_VECTOR_SPAN) ||
	        !b_program(0, FWIMG_FLASH_WORD)){		// initial SP and reset handler: last
		res = FWIMG_RES_PROGRAM_FAIL;
	}
	else{
		v_flash_sha(hdr.app_size, sha);
		res = memcmp(sha, hdr.sha256, 32) == 0 ? FWIMG_RES_APPLIED : FWIMG_RES_VERIFY_FAIL;
	}
	HAL_FLASH_Lock();
	return res;
}
