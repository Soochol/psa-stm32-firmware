// SD card for the bootloader: SDMMC2 in polling mode, 1-bit bus, 12 MHz.
// Slow and plain on purpose: the image is read twice (hash, then program),
// about 1.3 MB at ~1.5 MB/s, and no DMA or interrupt can misbehave.
#include <string.h>
#include "boot.h"
#include "ff.h"
#include "diskio.h"

#define SD_TIMEOUT_MS	1000U

static SD_HandleTypeDef hsd;
static bool b_ready;

// Same pins as the application's HAL_SD_MspInit (Core/Src/stm32h7xx_hal_msp.c).
void HAL_SD_MspInit(SD_HandleTypeDef* p){
	(void)p;
	GPIO_InitTypeDef io = {0};
	__HAL_RCC_SDMMC2_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();
	__HAL_RCC_GPIOD_CLK_ENABLE();
	io.Mode = GPIO_MODE_AF_PP;
	io.Pull = GPIO_NOPULL;
	io.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	io.Pin = GPIO_PIN_14 | GPIO_PIN_15 | GPIO_PIN_3 | GPIO_PIN_4;	// D0 D1 D2 D3
	io.Alternate = GPIO_AF9_SDMMC2;
	HAL_GPIO_Init(GPIOB, &io);
	io.Pin = GPIO_PIN_6 | GPIO_PIN_7;									// CK CMD
	io.Alternate = GPIO_AF11_SDMMC2;
	HAL_GPIO_Init(GPIOD, &io);
}

bool b_BootSd_Init(void){
	memset(&hsd, 0, sizeof(hsd));
	hsd.Instance = SDMMC2;
	hsd.Init.ClockEdge = SDMMC_CLOCK_EDGE_FALLING;	// as the application
	hsd.Init.ClockPowerSave = SDMMC_CLOCK_POWER_SAVE_DISABLE;
	hsd.Init.BusWide = SDMMC_BUS_WIDE_1B;
	hsd.Init.HardwareFlowControl = SDMMC_HARDWARE_FLOW_CONTROL_DISABLE;
	hsd.Init.ClockDiv = 4;		// 96 MHz / (2 * 4) = 12 MHz
	b_ready = HAL_SD_Init(&hsd) == HAL_OK;
	return b_ready;
}

static bool b_wait_transfer(void){
	uint32_t t0 = HAL_GetTick();
	while(HAL_SD_GetCardState(&hsd) != HAL_SD_CARD_TRANSFER){
		if(HAL_GetTick() - t0 > SD_TIMEOUT_MS) return false;
	}
	return true;
}

DSTATUS disk_initialize(BYTE pdrv){
	return (pdrv == 0 && b_ready) ? 0 : STA_NOINIT;
}

DSTATUS disk_status(BYTE pdrv){
	return (pdrv == 0 && b_ready) ? 0 : STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE* buff, DWORD sector, UINT count){
	if(pdrv != 0 || !b_ready) return RES_NOTRDY;
	if(HAL_SD_ReadBlocks(&hsd, buff, sector, count, SD_TIMEOUT_MS) != HAL_OK) return RES_ERROR;
	return b_wait_transfer() ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void* buff){
	if(pdrv != 0 || !b_ready) return RES_NOTRDY;
	HAL_SD_CardInfoTypeDef info;
	switch(cmd){
	case CTRL_SYNC:
		return RES_OK;
	case GET_SECTOR_COUNT:
		HAL_SD_GetCardInfo(&hsd, &info);
		*(DWORD*)buff = info.LogBlockNbr;
		return RES_OK;
	case GET_SECTOR_SIZE:
		*(WORD*)buff = 512;
		return RES_OK;
	case GET_BLOCK_SIZE:
		*(DWORD*)buff = 1;
		return RES_OK;
	default:
		return RES_PARERR;
	}
}
