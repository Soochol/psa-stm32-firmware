#include <string.h>
#include "fw_recv.h"

void v_FwRecv_Init(fw_recv_t* p, const fw_store_t* p_store){
	memset(p, 0, sizeof(*p));
	p->store = p_store;
	p->state = FWRX_IDLE;
}

static void v_drop(fw_recv_t* p){
	if(p->state == FWRX_RECEIVING) p->store->discard(p->store->ctx);
	p->state = FWRX_IDLE;
	p->received = 0;
}

fwrx_res_t e_FwRecv_Begin(fw_recv_t* p, const uint8_t* pu8_data, uint32_t u32_len){
	if(u32_len != sizeof(fw_image_hdr_t)) return FWRX_BAD_LEN;
	fw_image_hdr_t hdr;
	memcpy(&hdr, pu8_data, sizeof(hdr));
	// The file will be exactly header + image, so only the header's own
	// consistency (and that the image fits sectors 1..6) is checked here.
	if(e_FwImg_Check_Header(&hdr, sizeof(hdr) + hdr.app_size) != FWIMG_HDR_OK) return FWRX_BAD_HEADER;

	v_drop(p);
	if(!p->store->open(p->store->ctx)) return FWRX_IO;
	p->state = FWRX_RECEIVING;
	if(!p->store->write(p->store->ctx, &hdr, sizeof(hdr))){
		v_drop(p);
		return FWRX_IO;
	}
	p->hdr = hdr;
	p->received = 0;
	v_Sha256_Init(&p->sha);
	return FWRX_OK;
}

fwrx_res_t e_FwRecv_Data(fw_recv_t* p, uint32_t u32_offset, const uint8_t* pu8_data, uint32_t u32_len){
	if(p->state != FWRX_RECEIVING) return FWRX_BAD_STATE;
	if(u32_len == 0 || u32_len > FWRX_CHUNK_MAX ||
	   u32_offset > p->hdr.app_size || u32_len > p->hdr.app_size - u32_offset) return FWRX_BAD_LEN;
	if(u32_offset > p->received) return FWRX_BAD_OFFSET;
	uint32_t skip = p->received - u32_offset;
	if(skip >= u32_len) return FWRX_OK;				// already have all of it
	if(!p->store->write(p->store->ctx, pu8_data + skip, u32_len - skip)){
		v_drop(p);
		return FWRX_IO;
	}
	v_Sha256_Update(&p->sha, pu8_data + skip, u32_len - skip);
	p->received += u32_len - skip;
	return FWRX_OK;
}

fwrx_res_t e_FwRecv_End(fw_recv_t* p){
	if(p->state != FWRX_RECEIVING) return FWRX_BAD_STATE;
	if(p->received != p->hdr.app_size) return FWRX_BAD_OFFSET;
	uint8_t sha[32];
	v_Sha256_Final(&p->sha, sha);
	if(memcmp(sha, p->hdr.sha256, sizeof(sha)) != 0){
		v_drop(p);
		return FWRX_BAD_IMAGE;
	}
	if(!p->store->commit(p->store->ctx)){
		v_drop(p);
		return FWRX_IO;
	}
	p->state = FWRX_READY;
	return FWRX_OK;
}

void v_FwRecv_Abort(fw_recv_t* p){
	v_drop(p);
}
