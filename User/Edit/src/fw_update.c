#include "fw_update.h"
#include "fw_recv.h"
#include "main.h"
#include "ff.h"
#include "sd.h"
#include "uart.h"
#include "tim.h"
#include "mode.h"
#include "lib_log.h"

#define FWUP_TMP_PATH		FWIMG_TMP_NAME		// card root, 8.3: the bootloader has no LFN
#define FWUP_BIN_PATH		FWIMG_FILE_NAME
#define FWUP_RESET_GAP_MS	(20U)				// after the ACK has left the UART

// Card storage for fw_recv. One file, created at ctrlFwBegin; the SD log keeps
// its own file open alongside (_FS_LOCK allows 4) and keeps logging.
static FIL fwFile;
static bool b_fwOpen;

static bool b_store_open(void* ctx){
	(void)ctx;
	if(!b_IsMountSD()) return false;
	b_fwOpen = f_open(&fwFile, FWUP_TMP_PATH, FA_CREATE_ALWAYS | FA_WRITE) == FR_OK;
	return b_fwOpen;
}

static bool b_store_write(void* ctx, const void* p, uint32_t n){
	(void)ctx;
	UINT bw = 0;
	return f_write(&fwFile, p, n, &bw) == FR_OK && bw == n;
}

static bool b_store_commit(void* ctx){
	(void)ctx;
	FRESULT r = f_close(&fwFile);
	b_fwOpen = false;
	if(r != FR_OK) return false;
	f_unlink(FWUP_BIN_PATH);			// FR_NO_FILE the first time
	return f_rename(FWUP_TMP_PATH, FWUP_BIN_PATH) == FR_OK;
}

static void v_store_discard(void* ctx){
	(void)ctx;
	if(b_fwOpen) f_close(&fwFile);
	b_fwOpen = false;
	f_unlink(FWUP_TMP_PATH);
}

static const fw_store_t x_store = {
	b_store_open, b_store_write, b_store_commit, v_store_discard, NULL,
};

static fw_recv_t x_rx;
static uint8_t u8_bootResult;			// fwimg_result_t from the bootloader
static bool b_applying;
static uint32_t u32_applyTxIdle;

void v_FwUpdate_Init(void){
	v_FwRecv_Init(&x_rx, &x_store);
	uint32_t res = u32_RTC_Read_BKUP_Idx(FWIMG_BKP_RES_IDX);
	if((res & 0xFFFF0000UL) == FWIMG_BKP_RES_TAG){
		u8_bootResult = (uint8_t)(res & 0xFFU);
		v_RTC_Write_BKUP_Idx(FWIMG_BKP_RES_IDX, 0);
		LOG_INFO("FWUP", "bootloader result %u", u8_bootResult);
	}
}

static uint32_t u32_be(const uint8_t* p){
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void v_put_be(uint8_t* p, uint32_t v){
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

uint8_t u8_FwUpdate_Begin(const uint8_t* pu8_data, uint8_t u8_len){
	if(b_applying) return FWRX_BAD_STATE;
	if(!b_IsMountSD()) return FWRX_REFUSED;
	fwrx_res_t r = e_FwRecv_Begin(&x_rx, pu8_data, u8_len);
	LOG_INFO("FWUP", "begin -> %u, image %u B", r, r == FWRX_OK ? (unsigned)x_rx.hdr.app_size : 0U);
	return r;
}

uint8_t u8_FwUpdate_Data(const uint8_t* pu8_data, uint8_t u8_len, uint32_t* pu32_next){
	fwrx_res_t r = FWRX_BAD_LEN;
	if(u8_len > 4){
		r = e_FwRecv_Data(&x_rx, u32_be(pu8_data), pu8_data + 4, u8_len - 4U);
	}
	*pu32_next = x_rx.received;
	if(r != FWRX_OK && r != FWRX_BAD_OFFSET){
		LOG_WARN("FWUP", "data len=%u -> %u", u8_len, r);
	}
	return r;
}

uint8_t u8_FwUpdate_End(uint32_t* pu32_received){
	*pu32_received = x_rx.received;
	fwrx_res_t r = e_FwRecv_End(&x_rx);
	LOG_INFO("FWUP", "end received=%u -> %u", (unsigned)*pu32_received, r);
	return r;
}

// Only where a reboot interrupts nothing the user is relying on: not while
// the actuator is being heated or cooled.
static bool b_apply_allowed(void){
	e_modeID_t m = e_Mode_Get_CurrID();
	return m == modeWAITING || m == modeSLEEP || m == modeERROR;
}

uint8_t u8_FwUpdate_Apply(void){
	if(x_rx.state != FWRX_READY) return FWRX_BAD_STATE;
	if(!b_apply_allowed()) return FWRX_REFUSED;
	b_applying = true;
	u32_applyTxIdle = 0;
	LOG_INFO("FWUP", "apply: rebooting into the bootloader");
	return FWRX_OK;
}

uint8_t u8_FwUpdate_Abort(void){
	if(b_applying) return FWRX_BAD_STATE;
	v_FwRecv_Abort(&x_rx);
	return FWRX_OK;
}

void v_FwUpdate_Status(uint8_t* p){
	p[0] = FWUP_PROTO_VERSION;
	p[1] = b_applying ? 3U : (uint8_t)x_rx.state;
	p[2] = u8_bootResult;
	v_put_be(&p[3], x_rx.received);
	v_put_be(&p[7], x_rx.state == FWRX_IDLE ? 0U : x_rx.hdr.app_size);
}

void v_FwUpdate_Handler(void){
	if(!b_applying) return;
	if(!b_Uart_ESP_TxIdle()){
		u32_applyTxIdle = 0;
		return;
	}
	uint32_t now = u32_Tim_1msGet();
	if(u32_applyTxIdle == 0){
		u32_applyTxIdle = now | 1U;
		return;
	}
	if((uint32_t)(now - u32_applyTxIdle) < FWUP_RESET_GAP_MS) return;

	v_SD_Log_Close();
	// Come back up as a warm boot (BOOTING, not OFF): the update was asked for
	// while the device was on, and the ESP32 waits for evtInitResult.
	v_RTC_Write_BKUP(0xA5A5);
	v_RTC_Write_BKUP_Idx(FWIMG_BKP_RES_IDX, 0);
	v_RTC_Write_BKUP_Idx(FWIMG_BKP_REQ_IDX, FWIMG_BKP_REQ_MAGIC);
	NVIC_SystemReset();
}
