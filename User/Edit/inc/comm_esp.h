#ifndef __JH_COMM_ESP_H
#define __JH_COMM_ESP_H

#include "uart.h"
#include "quaternion_mahony.h"
#include "perf_probe.h"

/*******************************************/
//	ESP COMMUNICATION CONSTANTS
/*******************************************/
// Buffer sizes
#define ESP_RX_DATA_BUF_SIZE		132		// Receive data buffer size: ctrlFwData offset(4) + 128 B
#define ESP_SENSING_DATA_BUF_SIZE	96		// Sensing data buffer size
#define ESP_TX_FMT_BUF_SIZE			96		// Transmission format buffer size
#define ESP_TX_TO_RX_BUF_SIZE		64		// Transmit to RX buffer size

// Communication timing
#define ESP_COMM_TIMEOUT			1000	// Communication timeout (ms)
#define ESP_CMD_TEST_ITV			5000	// Command test interval (ms)

// Temperature conversion
#define ESP_TEMP_DECIMAL_LIMIT		10		// Temperature decimal digit limit
#define ESP_TEMP_DECIMAL_DIV		10		// Temperature conversion divisor
#define ESP_TEMP_TO_INT_MULT		100		// Temperature to integer multiplier

// Protocol mode codes. Distinct numbering from the internal e_modeID_t — the two
// must always be converted, never assigned across (internal modeWAITING is 2,
// which is FORCE_UP here). See SD logging spec v1.3 section 7.1.
//
// 7-10 were added for the SD log deviceMode field. Only 0-5 and 7 can ever
// appear in a record: the rest are modes where sampling is stopped, so they show
// up in reqLogStatus(0x43) responses only.
typedef enum {
	ESP_EVT_MODE_SLEEP=0,
	ESP_EVT_MODE_WAITING,
	ESP_EVT_MODE_FORCE_UP,
	ESP_EVT_MODE_FORCE_ON,
	ESP_EVT_MODE_FORCE_DOWN,
	ESP_EVT_MODE_TEST,
	ESP_EVT_MODE_ERROR,
	ESP_EVT_MODE_HEALING,
	ESP_EVT_MODE_BOOTING,
	ESP_EVT_MODE_WAKE_UP,
	ESP_EVT_MODE_OFF,
} e_ESP_EVT_MODE_t;

typedef enum {
	ESP_WARN_BATTERY_LOW=0,
} e_ESP_WARN_t;

// ctrlSpkPlay(0x54) ACK result byte.
typedef enum {
	ESP_SPK_PLAY_STARTED=0,		// the track is playing now
	ESP_SPK_PLAY_BUSY=1,		// another prompt is playing; not queued, ask again
	ESP_SPK_PLAY_INVALID=2,		// no such track, or the player failed to start it
} e_ESP_SPK_PLAY_t;

void v_ESP_Recive(uint8_t u8_rx);

void v_ESP_Handler();

// UART-only power handshake (evtPower 0x85). Result: 0 pending, 1 ACK,
// -1 timeout/refusal. Both images must implement this extension.
void v_ESP_PowerBegin(bool sleep);
int i_ESP_PowerResult(void);


// Receive-path health. u32_ESP_Get_RxOverflow() counts bytes the RX ring
// overwrote while full (it drops the OLDEST byte, so an overflow costs the
// frame that arrived first); u32_ESP_Get_RxResync() counts bytes discarded to
// re-find a frame boundary. Both should stay at zero on a healthy link.
uint32_t u32_ESP_Get_RxOverflow(void);
uint32_t u32_ESP_Get_RxResync(void);

void v_ESP_Send_InitStart();
void v_ESP_Send_InitEnd();
void v_ESP_Send_EvtModeChange(uint8_t u8_mode);
#if PSA_PERF_PROBE
void v_ESP_Send_EvtPerf(uint8_t u8_type, float f_irTemp);
#endif
void v_ESP_Send_Sensing(int16_t* pi16_imu_left, int16_t* pi16_imu_right,\
						uint16_t u16_fsr_left, uint16_t u16_fsr_right,\
						float f_tempOut, float f_tempIn, float f_tempIR,\
						uint16_t u16_tof1, uint16_t u16_tof2, float f_bat,\
						uint8_t u8_imu_left_evt, uint8_t u8_imu_right_evt,\
						_x_XYZ_t angle_left, _x_XYZ_t angle_right);

void v_ESP_Tout_Handler();
void v_ESP_Send_Error(uint16_t u16_error);

// Drains a pending SD logging fault into evtLogError(0x84). Called from
// v_ESP_Handler, so it goes out within one main loop pass of the fault.
void v_ESP_LogError_Handler();

// Streams statLogChunk(0x71) while a backfill request is running. Also called
// from v_ESP_Handler.
void v_ESP_Backfill_Handler();
void v_ESP_Send_Warning(uint8_t u8_warn_type);

#endif

