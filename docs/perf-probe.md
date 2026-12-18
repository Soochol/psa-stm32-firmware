# Performance probe (`PSA_PERF_PROBE=1`)

Measurement-only build for the performance tests (RD-W3, RD-W4, MS-03, PB-04). Contract:
"PERF probe contract v1", sections 1 (STAT perf block) and 2 (evtPerf 0x86). Section 3
(BLE 0xE3) is ESP32-side. All times are HAL ticks (`u32_Tim_1msGet()`, ms), big-endian
on the wire.

Build: `pio run -e stm32_perf` (extends `stm32_debug`, adds `-DPSA_PERF_PROBE=1`). PSU: `pio run -e stm32_psu_perf` (`stm32_psu` + perf, pairs with ESP32 `esp32_psu_perf`), or `stm32_psu_fast_perf` for fast ToF/IR sensing (reports `-psu-fs`).
`PSA_PERF_PROBE` defaults to 0 in `User/Edit/inc/perf_probe.h`; with 0 every probe line
compiles away (`stm32_debug` firmware.bin is byte-identical to before the change).

## 1. STAT perf block

`v_ESP_Send_Sensing` (comm_esp.c) appends 20 B after the seq: payload 68 -> 88 B
(frame 94 B, within `ESP_TX_FMT_BUF_SIZE` 96 and `ESP_SENSING_DATA_BUF_SIZE` 96). The SD
record still takes only the first 64 B (`u16_sampleLen` is taken before seq).

| offset | field | where it is stamped |
|---|---|---|
| 68 | statTickMs | `v_ESP_Send_Sensing`, right after the seq is appended, i.e. when the frame is assembled (the sensor values were read by the caller just before) |
| 72 | imuCycleStartTickMs | `v_IMU_Handler` (icm42670p_platform.c): `timRef`, the tick at which the read cycle began (`mask` 0 -> 0x80). Copied when the cycle completes |
| 76 | imuUpdateTickMs | same place, the `mask == 0x83` branch: tick right after the right-IMU decode, so left and right raw values are both refreshed |
| 80 | tofUpdateTickMs | `v_TOF_Handler` (vl53l0x_platform.c), after `GetRangingMeasurementData` + `ClearInterruptMask` succeed on a data-ready poll |
| 84 | irUpdateTickMs | `v_Temp_IR_Data_Handler` (mlx90640_platform.c) case 5, next to `f_ir_temp_maxTemp = max_temp` |

0 = not yet updated. The four ticks are stored in globals defined in comm_esp.c
(`u32_perf_*Tick`).

## 2. evtPerf (0x86)

`v_ESP_Send_EvtPerf(type, irTemp)` (comm_esp.c): `b_ESP_Transmit(ESP_DIR_REQ, 0x86, 7 B)`,
payload `type u8 | tickMs u32 | irTempCenti i16`. Sent exactly like evtMode: one enqueue,
no ACK wait, no retry (the ESP32's ACK is dropped by `v_ESP_RxAck`). If the TX ring is
full the event is lost silently. The tick is taken inside the function, at send time.

| type | where (mode.c) |
|---|---|
| 0x01 HEATER_ON | `f_Mode_Heater_PID_Handler`, right after `v_TIM2_Ch1_Out`, when `(uint16_t)output > 0`. Armed (`b_perf_heaterOnPending`) on every FORCE_UP entry, disarmed after the first send and on FORCE_UP exit. irTemp = the temperature the PID used |
| 0x02 FU_TARGET_REACHED | `v_Mode_ForceUp`, `temp > 0` branch, before `v_Mode_Heater_Off()` / `SetNext(FORCE_ON)`. irTemp = `f_IR_Temp_Get()` |
| 0x03 FU_TIMEOUT | `v_Mode_ForceUp`, timeout branch, before `SetNext(FORCE_ON)` |

TARGET_REACHED and TIMEOUT are mutually exclusive per FORCE_UP (`b_perf_fuExitSent`, reset
on entry): if both conditions hit in the same pass only the timeout is reported.

## Limits

- `tofUpdateTickMs` is the poll time (the handler polls every 100 ms and reads when
  data-ready), not the instant the conversion finished. Add the timing budget
  (logged once at init, see below) and up to one poll period of quantisation.
- `irUpdateTickMs` is when the max-pixel temperature was computed, after the frame read
  and the To calculation; it is not the sensor's exposure time.
- `imuUpdateTickMs - imuCycleStartTickMs` includes I2C retries and the 5 ms back-off
  (`timItv += 5`) when a read is not ready.
- HEATER_ON is the tick the first non-zero PWM is written, i.e. the real start of heating.
  Because the PID only writes PWM on its 100 ms boundary (`MODE_HEATER_PID_UPDATE_ITV`,
  `timRef` is not reset on FORCE_UP entry), heating itself starts up to 100 ms after
  FORCE_UP entry. That wait is real control latency and is counted in RD-W3, not a
  measurement error. If the IR temperature is already at/above target on entry no PWM is
  written and no HEATER_ON is sent.
- The 88 B STAT frame is 24 B larger than the normal one; TX-ring headroom was not
  re-tuned (`ESP_BF_TX_RESERVE` 256 still covers a largest frame + STAT + ACKs).
- ToF timing budget: this driver never calls `SetMeasurementTimingBudget...`, so the
  device's power-on sequence defaults apply and the value is not in the source. The perf
  build logs it once after init: `TOF timing budget=<n> us`. The measurement period is
  continuous-timed 100 ms (`SetInterMeasurementPeriodMilliSeconds(100)`).

## Tilt step response

`python3 tests/test_tilt_step.py` compiles the production `v_IMU_AccelTilt_Update` on the
host and feeds a 100 Hz, 1 g accel vector stepped 0 -> 45 deg; it prints the time until
the output (tilt - ref, as sent to the ESP32) first exceeds 35 deg. Filter latency only; the
sensor cycle and UART are not included.
