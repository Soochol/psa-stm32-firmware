#include "fw_image.h"
#include <string.h>

uint32_t u32_FwImg_Crc32(uint32_t u32_crc, const void* p_data, size_t len){
	// Bitwise CRC-32/ISO-HDLC (zlib's crc32): only ever run over a header.
	const uint8_t* p = (const uint8_t*)p_data;
	u32_crc = ~u32_crc;
	while(len--){
		u32_crc ^= *p++;
		for(int i = 0; i < 8; i++){
			u32_crc = (u32_crc >> 1) ^ (0xEDB88320UL & (0UL - (u32_crc & 1UL)));
		}
	}
	return ~u32_crc;
}

fwimg_hdr_check_t e_FwImg_Check_Header(const fw_image_hdr_t* p_hdr, uint32_t u32_file_size){
	if(p_hdr->magic != FWIMG_MAGIC)                    return FWIMG_HDR_BAD_MAGIC;
	if(p_hdr->hdr_version != FWIMG_HDR_VERSION ||
	   p_hdr->hdr_size != sizeof(fw_image_hdr_t))      return FWIMG_HDR_BAD_VERSION;
	if(u32_FwImg_Crc32(0, p_hdr, offsetof(fw_image_hdr_t, hdr_crc32)) != p_hdr->hdr_crc32)
	                                                   return FWIMG_HDR_BAD_CRC;
	if(p_hdr->hw_id != FWIMG_HW_ID)                    return FWIMG_HDR_BAD_HW;
	if(p_hdr->load_addr != FWIMG_APP_BASE)             return FWIMG_HDR_BAD_ADDR;
	if(p_hdr->app_size < FWIMG_VECTOR_SPAN || p_hdr->app_size > FWIMG_APP_MAX ||
	   u32_file_size != sizeof(fw_image_hdr_t) + p_hdr->app_size)
	                                                   return FWIMG_HDR_BAD_SIZE;
	return FWIMG_HDR_OK;
}

bool b_FwImg_Vectors_Valid(uint32_t u32_sp, uint32_t u32_reset){
	// DTCM (0x20000000, 128 KB) or AXI SRAM (0x24000000, 320 KB): where the
	// application's linker script can put the stack.
	bool sp_ok = (u32_sp > 0x20000000UL && u32_sp <= 0x20020000UL) ||
	             (u32_sp > 0x24000000UL && u32_sp <= 0x24050000UL);
	bool pc_ok = (u32_reset & 1UL) &&
	             (u32_reset & ~1UL) >= FWIMG_APP_BASE &&
	             (u32_reset & ~1UL) <  FWIMG_APP_BASE + FWIMG_APP_MAX;
	return sp_ok && pc_ok;
}
