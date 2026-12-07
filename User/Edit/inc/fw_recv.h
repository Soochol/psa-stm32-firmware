#pragma once
// Receiving an update image from the ESP32 into a file: the protocol state
// machine, with the storage behind fw_store_t so the host tests can run it
// (tests/test_fw_image.py). No HAL, no FatFs. Wire format: docs/STM32_Bootloader.md.
#include <stdint.h>
#include <stdbool.h>
#include "fw_image.h"
#include "sha256.h"

#define FWRX_CHUNK_MAX	128U		// image bytes per ctrlFwData frame

typedef struct {
	bool (*open)(void* ctx);								// create the temporary file, empty
	bool (*write)(void* ctx, const void* p, uint32_t n);	// append
	bool (*commit)(void* ctx);								// close; it becomes FWIMG_FILE_NAME
	void (*discard)(void* ctx);								// close if open; delete it
	void* ctx;
} fw_store_t;

typedef enum {
	FWRX_IDLE = 0,
	FWRX_RECEIVING,
	FWRX_READY,			// verified and committed; ctrlFwApply may reboot into it
} fwrx_state_t;

// Result byte of every ctrlFw* ACK.
typedef enum {
	FWRX_OK = 0,
	FWRX_REFUSED,		// not now: no card, or the device is in a mode that forbids it
	FWRX_BAD_HEADER,	// ctrlFwBegin header failed e_FwImg_Check_Header
	FWRX_BAD_LEN,		// frame length, or data past the end of the image
	FWRX_BAD_OFFSET,	// gap: the ACK's next offset says where to resume
	FWRX_BAD_STATE,		// command out of order (data before begin, apply before end, ...)
	FWRX_BAD_IMAGE,		// ctrlFwEnd: received bytes do not hash to the header's SHA-256
	FWRX_IO,			// the card refused a write; the transfer is dropped
} fwrx_res_t;

typedef struct {
	fwrx_state_t state;
	fw_image_hdr_t hdr;
	uint32_t received;		// image bytes on the card, contiguous from 0
	sha256_ctx_t sha;
	const fw_store_t* store;
} fw_recv_t;

void v_FwRecv_Init(fw_recv_t* p, const fw_store_t* p_store);

// DATA is the 80 B header from fw_pack.py. Restarts any transfer in progress.
fwrx_res_t e_FwRecv_Begin(fw_recv_t* p, const uint8_t* pu8_data, uint32_t u32_len);

// Offsets count image bytes, header excluded. A frame entirely below
// `received` is a retransmission and is acknowledged without writing; one
// that straddles it writes only the new part; one above it is a gap.
fwrx_res_t e_FwRecv_Data(fw_recv_t* p, uint32_t u32_offset, const uint8_t* pu8_data, uint32_t u32_len);

// All bytes in and hashed: commit. Short of that the transfer stays open and
// BAD_OFFSET reports where to resume; a hash mismatch drops it.
fwrx_res_t e_FwRecv_End(fw_recv_t* p);

void v_FwRecv_Abort(fw_recv_t* p);
