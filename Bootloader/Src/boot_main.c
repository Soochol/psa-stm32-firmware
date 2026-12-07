// PSA1.0 STM32 bootloader. Sector 0; the application starts at FWIMG_APP_BASE.
//
// Ordinary boot touches nothing but the RTC backup register that carries the
// update request: no clocks, no HAL, no interrupts, so the application starts
// from the same state it would have had without a bootloader. Only when the
// application asked for an update (or is missing) does this bring up the SD
// card and program flash, and then it resets rather than jumping, so the
// application again starts from reset state.
//
// See docs/STM32_Bootloader.md.
#include "boot.h"

static uint32_t u32_bkp_read(uint32_t idx){
	return (&RTC->BKP0R)[idx];
}

static void v_bkp_write(uint32_t idx, uint32_t val){
	SET_BIT(PWR->CR1, PWR_CR1_DBP);
	while(!READ_BIT(PWR->CR1, PWR_CR1_DBP)){}
	(&RTC->BKP0R)[idx] = val;
	CLEAR_BIT(PWR->CR1, PWR_CR1_DBP);
}

static void __attribute__((noreturn)) v_jump(uint32_t sp, uint32_t pc){
	SCB->VTOR = FWIMG_APP_BASE;
	__DSB();
	__ISB();
	__asm volatile("msr msp, %0\n\tbx %1" :: "r"(sp), "r"(pc) : "memory");
	__builtin_unreachable();
}

// The heater, pad and fans stay off while flash is being rewritten: the same
// levels MX_GPIO_Init in the application starts from, instead of the floating
// inputs reset leaves them as for the tens of seconds an update takes.
static void v_safe_outputs(void){
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();
	GPIO_InitTypeDef io = {0};
	io.Mode = GPIO_MODE_OUTPUT_PP;
	io.Pull = GPIO_NOPULL;
	io.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13 | GPIO_PIN_14, GPIO_PIN_RESET);	// DO_12VA_EN, DO_PAD_EN
	io.Pin = GPIO_PIN_13 | GPIO_PIN_14;
	HAL_GPIO_Init(GPIOC, &io);
	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3, GPIO_PIN_RESET);	// TIM2 CH1..4
	io.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
	HAL_GPIO_Init(GPIOA, &io);
}

// CPU stays on HSI (64 MHz, the reset clock). PLL2 is started from HSI only to
// clock SDMMC: 64 / 8 * 24 = 192 MHz VCO, R / 2 = 96 MHz kernel clock.
static bool b_clocks(void){
	RCC_PeriphCLKInitTypeDef clk = {0};
	clk.PeriphClockSelection = RCC_PERIPHCLK_SDMMC;
	clk.PLL2.PLL2M = 8;
	clk.PLL2.PLL2N = 24;
	clk.PLL2.PLL2P = 2;
	clk.PLL2.PLL2Q = 2;
	clk.PLL2.PLL2R = 2;
	clk.PLL2.PLL2RGE = RCC_PLL2VCIRANGE_3;
	clk.PLL2.PLL2VCOSEL = RCC_PLL2VCOWIDE;
	clk.PLL2.PLL2FRACN = 0;
	clk.SdmmcClockSelection = RCC_SDMMCCLKSOURCE_PLL2;
	return HAL_RCCEx_PeriphCLKConfig(&clk) == HAL_OK;
}

int main(void){
	SET_BIT(RCC->APB4ENR, RCC_APB4ENR_RTCAPBEN);
	(void)READ_BIT(RCC->APB4ENR, RCC_APB4ENR_RTCAPBEN);

	const volatile uint32_t* app = (const volatile uint32_t*)FWIMG_APP_BASE;
	uint32_t sp = app[0], pc = app[1];
	bool requested = u32_bkp_read(FWIMG_BKP_REQ_IDX) == FWIMG_BKP_REQ_MAGIC;
	bool app_ok = b_FwImg_Vectors_Valid(sp, pc);

	if(!requested && app_ok){
		CLEAR_BIT(RCC->APB4ENR, RCC_APB4ENR_RTCAPBEN);
		v_jump(sp, pc);
	}

	// Asked to update, or there is nothing to run: an application that never
	// arrived (bootloader flashed on its own) or one an interrupted update
	// left without its vector table. Either way the card is the only way on.
	HAL_Init();
	v_safe_outputs();
	bool erased = false;
	fwimg_result_t res = b_clocks() ? e_Boot_Update(&erased) : FWIMG_RES_NO_CARD;
	bool done = res == FWIMG_RES_APPLIED || res == FWIMG_RES_CURRENT;

	v_bkp_write(FWIMG_BKP_RES_IDX, FWIMG_BKP_RES_TAG | (uint32_t)res);
	// The request stays only while the application is half written, so the
	// next reset finishes the job instead of jumping into it. A failure that
	// erased nothing (no card, bad file) is reported and the old application
	// runs as before.
	if(done || !erased){
		v_bkp_write(FWIMG_BKP_REQ_IDX, 0);
	}
	if(!done && (erased || !app_ok)){
		HAL_Delay(1000);	// nothing to run: retry at a walking pace, not a spin
	}
	NVIC_SystemReset();
}

void SysTick_Handler(void){
	HAL_IncTick();
}

// A fault here would otherwise park in Default_Handler with the heater pins
// already low but nothing else happening; a reset retries from the top.
void HardFault_Handler(void){
	NVIC_SystemReset();
}
