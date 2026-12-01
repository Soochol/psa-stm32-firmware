#ifndef __JH_PERF_PROBE_H
#define __JH_PERF_PROBE_H

// Performance-test probe (STAT perf block + evtPerf 0x86). Contract: PERF probe
// contract v1, sections 1 and 2. Selected by platformio.ini env stm32_perf; every
// other build compiles all of this away and keeps its wire output unchanged.
// See docs/perf-probe.md.
#ifndef PSA_PERF_PROBE
#define PSA_PERF_PROBE 0
#endif

#if PSA_PERF_PROBE != 0 && PSA_PERF_PROBE != 1
#error "PSA_PERF_PROBE must be 0 or 1"
#endif

#if PSA_PERF_PROBE

#include <stdint.h>
#include "tim.h"

// evtPerf(0x86) types.
#define PERF_EVT_HEATER_ON			(0x01)
#define PERF_EVT_FU_TARGET_REACHED	(0x02)
#define PERF_EVT_FU_TIMEOUT			(0x03)

// Last-update ticks (HAL tick, ms). 0 = never updated. Defined in comm_esp.c.
extern volatile uint32_t u32_perf_imuCycleStartTick;
extern volatile uint32_t u32_perf_imuUpdateTick;
extern volatile uint32_t u32_perf_tofUpdateTick;
extern volatile uint32_t u32_perf_irUpdateTick;

#define PERF_TICK_NOW()			(u32_Tim_1msGet())
#define PERF_STMT(stmt)			do{ stmt; }while(0)

#else

#define PERF_STMT(stmt)			((void)0)

#endif

#endif
