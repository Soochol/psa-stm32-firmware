# STM32 부트로더와 펌웨어 업데이트 (BLE OTA 계획 B, STM32 쪽)

PC → BLE → ESP32 → UART → STM32 → SD 카드 → 부트로더 → 내부 플래시. 이 문서는 STM32 쪽
전부(부트로더, 앱의 수신, UART 명령 사양)를 다룬다. ESP32 쪽(BLE로 받은 이미지를 UART로
넘기기)과 PC 앱은 아직 구현되지 않았다.

코드: `Bootloader/`, `Shared/fw_image.[ch]`, `Shared/sha256.[ch]`,
`User/Edit/src/fw_recv.c`(프로토콜 상태 기계, HAL 없음), `User/Edit/src/fw_update.c`(SD·명령 연결),
`build-tools/fw_pack.py`. 호스트 테스트: `python3 tests/test_fw_image.py`.

## 1. 플래시 배치 (STM32H723VG, 1 MB, 128 KB 섹터 8개)

| 섹터 | 주소 | 내용 | 빌드 |
|---|---|---|---|
| 0 | `0x08000000` | 부트로더 (128 KB 중 약 19 KB 사용) | `pio run -e stm32_bootloader` |
| 1~6 | `0x08020000` | 앱 (768 KB, release 기준 약 649 KB 사용) | 그 밖의 모든 env |
| 7 | `0x080E0000` | 설정 (`flash_cfg.c`, 변경 없음) | — |

앱의 벡터 테이블 주소(VTOR)는 `SystemInit`이 링크된 `g_pfnVectors` 주소로 설정한다. 부트로더와
앱이 같은 `system_stm32h7xx.c`를 쓰고, 주소 상수가 링커 스크립트와 어긋날 일이 없다.

## 2. 부팅 판단 (부트로더)

| 업데이트 요청 (BKP31) | 앱 벡터 테이블 | 동작 |
|---|---|---|
| 없음 | 정상 | **즉시 앱으로 점프.** HAL·클럭·인터럽트를 건드리지 않는다 (BKP29·31을 읽는 것뿐. RTC APB 클럭은 리셋 기본값이 켜짐이고 앱이 그것에 기대므로 끄지 않는다) |
| 있음 | — | SD에서 `STMFW.BIN` 굽기 (아래), 결과를 BKP30에 남기고 리셋 |
| 없음 | 비정상 | 앱이 없다 (부트로더만 구운 보드, 또는 중단된 업데이트). SD에 파일이 있으면 굽는다. 없으면 1초마다 재시도 |

"벡터 테이블 정상" = 초기 SP가 DTCM/AXI SRAM 안이고, 리셋 핸들러가 앱 영역 안의 Thumb 주소.
지워진 플래시(0xFFFFFFFF)는 통과하지 못한다.

지우기·굽기 중에 전원이 끊기면 반쯤 쓰인 플래시 워드가 ECC 오류를 내고, 그 주소를 읽으면 버스
폴트가 난다. 부트로더는 앱 영역을 읽는 동안(벡터 확인, `CURRENT` 해시) 생긴 폴트를 BKP29에
표시하고 리셋한다. 다음 부팅은 앱을 읽지 않고 "앱 없음"으로 보고 SD 경로로 간다. 표시는 한 번만
쓰이고 바로 지워지므로, ST-Link로 앱을 다시 구우면 그다음 부팅에 정상적으로 읽고 실행한다.

굽기 순서 (`Bootloader/Src/boot_update.c`):

1. SD 초기화 (SDMMC2 폴링, 1비트, 12 MHz. CPU는 리셋 클럭 HSI 64 MHz 그대로, PLL2만 SDMMC용으로 켠다)
2. 헤더 검사 → 파일 전체 SHA-256 검사. **여기까지 실패하면 플래시는 손대지 않는다.**
3. 앱 벡터 테이블이 정상이고 플래시 내용 SHA-256이 같으면 굽지 않는다 (`CURRENT`)
4. 플래시 오류 플래그 지우기(이전 읽기의 ECC 정정 표시가 남아 있으면 HAL 지우기가 거부한다) → 필요한
   섹터만 지우기 → 1 KB 이후 굽기 → 벡터 테이블 나머지 → **초기 SP·리셋 핸들러가 든 첫 32 B를 맨 마지막에**
5. 플래시 SHA-256 재검사 → `APPLIED` 또는 `VERIFY_FAIL`
6. 결과를 BKP30에 쓰고, 성공했거나 아무것도 안 지웠으면 요청(BKP31)을 지운다 → 리셋 → 앱

굽는 동안 히터·패드·팬 출력 핀(PA0~PA3, PC13 12V, PC14)은 LOW로 고정한다. 12V가 꺼져 있으므로
LED도 꺼진다 (부트로더에 LED 표시는 없다). 굽기는 수십 초 걸린다.

### 전원이 끊기거나 실패하면

| 시점 | 다음 부팅 |
|---|---|
| 파일 검사 중 / 카드 없음 / 파일 깨짐 | 요청을 지우고 기존 앱 실행. 앱이 `reqFwStatus`로 원인 보고 |
| 지우기 ~ 벡터 테이블 직전 | 요청이 남아 있고 벡터 테이블이 비어 있음 → 처음부터 다시 굽기 |
| 벡터 테이블 후 ~ 요청 지우기 전 | 다시 굽기 시도 → 3단계에서 `CURRENT` → 요청 지우고 앱 실행 |
| 반쯤 쓰인 워드를 읽다 폴트 | BKP29 표시 → 리셋 → 앱 없음으로 보고 SD에서 다시 굽기 |
| 굽기·검증 실패 (`ERASE/PROGRAM/VERIFY_FAIL`) | 요청이 남아 1초 간격으로 계속 재시도 |
| 앱도 깨지고 SD 파일도 못 읽음 | 부트로더가 1초마다 재시도하며 머문다 → **유선(ST-Link) 복구** |

`STMFW.BIN`은 업데이트 후에도 카드에 남긴다. 앱이 깨졌을 때 복구 원본이 된다.

## 3. 업데이트 파일 `STMFW.BIN`

`fw_image_hdr_t`(80 B) + 앱 `firmware.bin`. 앱을 빌드할 때마다 `.pio/build/<env>/STMFW.BIN`이
함께 생긴다 (`build-tools/platformio_fw_pack.py`). 직접 만들 때: `python3 build-tools/fw_pack.py pack firmware.bin STMFW.BIN --version 1.0.1`.

헤더 (리틀 엔디언, `Shared/fw_image.h`):

| 오프셋 | 크기 | 필드 | 값 |
|---|---|---|---|
| 0 | 4 | magic | `0x57465350` ("PSFW") |
| 4 | 2 | hdr_version | 1 |
| 6 | 2 | hdr_size | 80 |
| 8 | 4 | hw_id | `0x31415350` ("PSA1", PSA1.0 메인보드) |
| 12 | 4 | load_addr | `0x08020000` |
| 16 | 4 | app_size | 앱 바이트 수 (1024 ~ 786432) |
| 20 | 4 | reserved | 0 |
| 24 | 32 | sha256 | 앱 바이트의 SHA-256 |
| 56 | 16 | version | `STM_FW_VERSION`, 0 패딩 (참고용) |
| 72 | 4 | reserved | 0 |
| 76 | 4 | hdr_crc32 | 0~75 바이트의 CRC-32 (zlib `crc32`) |

`fw_pack.py`는 앱의 초기 SP·리셋 핸들러를 확인해, 옛 배치(0x08000000)로 링크된 바이너리는
거부한다.

## 4. UART 명령 (ESP32 → STM32)

기존 프레임 형식 그대로 (`STX LEN DIR CMD DATA CHK ETX`). 다중 바이트 정수는 기존 명령처럼
**빅 엔디언**. 단, `ctrlFwBegin`의 DATA는 파일 헤더 80 B를 그대로 담으므로 그 안은 리틀 엔디언이다.
수신 DATA 최대 길이를 32 B에서 132 B로, 수신 링을 128 B에서 512 B로 늘렸다.

| CMD | 이름 | DATA (요청) | ACK DATA |
|---|---|---|---|
| `0x47` | reqFwStatus | 없음 | 11 B: protoVer(1) state(1) bootResult(1) received(4) total(4) |
| `0x58` | ctrlFwBegin | 헤더 80 B (`STMFW.BIN`의 앞 80 B) | result(1) |
| `0x59` | ctrlFwData | offset(4) + 앱 바이트 1~128 B | result(1) next(4) |
| `0x5A` | ctrlFwEnd | 없음 | result(1) received(4) |
| `0x5B` | ctrlFwApply | 없음 | result(1). OK면 ACK 송신 후 약 20 ms 뒤 STM32 재시작 |
| `0x5C` | ctrlFwAbort | 없음 | result(1) |

- `protoVer` = 1. 이 기능이 없는 STM32 펌웨어는 `0x47`에 **DATA 없는 ACK**를 보낸다
  (카테고리 안의 미구현 명령은 동작 없이 ACK). ESP32는 이것으로 지원 여부를 판단한다.
- `state`: 0 대기, 1 수신 중, 2 준비 완료(검증·저장됨), 3 재시작 중.
- `bootResult`: 마지막 부트로더 결과 (부팅 후 한 번 읽고 BKP30은 지운다. RAM 값은 다음 재시작까지 유지).
  0 없음, 1 APPLIED, 2 CURRENT, 3 NO_CARD, 4 NO_FILE, 5 BAD_HEADER, 6 BAD_FILE, 7 ERASE_FAIL,
  8 PROGRAM_FAIL, 9 VERIFY_FAIL.
- `received`/`total`/`next`/offset은 헤더를 뺀 **앱 바이트** 기준이다.

result 코드 (`fwrx_res_t`):

| 값 | 이름 | 의미 |
|---|---|---|
| 0 | OK | |
| 1 | REFUSED | 지금은 안 됨: SD 미장착(Begin), 또는 Apply가 허용되지 않는 모드 |
| 2 | BAD_HEADER | 헤더 검사 실패 (magic, 버전, CRC, hw_id, 주소, 크기) |
| 3 | BAD_LEN | 프레임 길이 오류, 0 B 또는 128 B 초과, 이미지 끝을 넘는 데이터 |
| 4 | BAD_OFFSET | Data: 빈 구간. End: 아직 다 안 받음. 둘 다 `next`/`received`부터 다시 보내면 된다 |
| 5 | BAD_STATE | 순서 오류 (Begin 전 Data, End 전 Apply, 재시작 중 명령 등) |
| 6 | BAD_IMAGE | End: 받은 바이트의 SHA-256이 헤더와 다름. 전송 폐기, Begin부터 다시 |
| 7 | IO | SD 쓰기 실패. 전송 폐기, Begin부터 다시 |

### 규칙

- **Data offset**: `offset == received`면 이어 쓴다. `offset + len <= received`면 재전송으로 보고
  쓰지 않고 OK. 걸쳐 있으면 새 부분만 쓴다. `offset > received`면 BAD_OFFSET, `next`가 이어 쓸 위치다.
  그래서 ACK를 잃어버려 다시 보내도 안전하다.
- **Begin**은 진행 중인 전송을 버리고 새로 시작한다. 헤더를 즉시 검사하므로 다른 기기용 이미지나
  깨진 헤더는 데이터를 보내기 전에 거부된다.
- **End**가 OK면 `STMFW.TMP`가 `STMFW.BIN`으로 바뀌고 state = 2.
- **Apply**는 state = 2이고 STM32 모드가 WAITING, SLEEP, ERROR 중 하나일 때만 OK다. 액추에이터를
  가열·냉각 중(HEALING, FORCE_UP/ON/DOWN)이면 REFUSED. OK면 SD 로그를 닫고, 다시 켜졌을 때
  꺼진 상태가 아닌 부팅(BOOTING)으로 돌아오도록 BKP0 웜부트 표시를 남긴 뒤 재시작한다.
- 재시작 후 ESP32는 평소처럼 `evtInitResult(0x81)`을 받고, `reqDeviceVersion(0x46)`과
  `reqFwStatus(0x47)`의 `bootResult`로 결과를 확인한다.
- 전송 중에도 SD 로그는 계속 기록된다 (FatFs 파일 2개 동시 사용).

### ESP32 쪽 권장 순서

```
reqFwStatus            → protoVer == 1 확인 (DATA 없는 ACK면 미지원 펌웨어)
ctrlFwBegin(hdr 80 B)  → OK
loop: ctrlFwData(off, ≤128 B) → OK면 off = next. BAD_OFFSET이면 off = next. 그 밖은 중단
ctrlFwEnd              → OK (BAD_OFFSET이면 received부터 이어 보내기)
ctrlFwApply            → OK, STM32 재시작
evtInitResult 수신 → reqFwStatus.bootResult ∈ {APPLIED, CURRENT} 확인, reqDeviceVersion으로 버전 확인
```

115200 bps에서 프레임 하나(138 B)는 약 12 ms다. ACK를 기다렸다 보내면 650 KB에 약 2~3분이 걸린다.
수신 링은 최대 크기 프레임 3개를 담으므로, ACK를 기다리지 않고 한 프레임을 미리 보내도 된다.

## 5. RTC 백업 레지스터

| 레지스터 | 쓰는 쪽 | 값 |
|---|---|---|
| BKP0 | 앱 | `0xA5A5` 웜부트 표시 (기존) |
| BKP29 | 부트로더 → 부트로더 | `0x544C4146` = 앱 영역 읽기에서 폴트. 다음 부팅이 한 번 보고 지운다 |
| BKP30 | 부트로더 → 앱 | `0xB0070000 \| result`. 앱이 부팅 때 읽고 지운다 |
| BKP31 | 앱 → 부트로더 | `0x55504454` = 업데이트 요청. 부트로더가 끝나면 지운다 |

이 보드에는 코인 셀이 없으므로 배터리를 빼면 백업 레지스터는 0이 된다 → 요청 없음 → 평상 부팅.

## 6. 처음 설치 (유선, 보드마다 한 번)

기존 보드는 앱이 0x08000000에 있고 부트로더가 없다. **이 브랜치 이후의 앱은 부트로더 없이는
시작하지 않는다.** 그래서 보드마다 처음 한 번은 부트로더와 앱을 함께 굽는다.

앱 env를 빌드할 때마다 `.pio/build/<env>/full_0x08000000.bin`(부트로더 + 앱)이 함께 생긴다.
부트로더는 이때 `stm32_bootloader` env로 따로 빌드된다 (바뀐 것이 없으면 1초 남짓).

| 하고 싶은 것 | VS Code (PlatformIO 사이드바) | 터미널 |
|---|---|---|
| 부트로더 + 앱 굽기 (처음, 또는 언제든) | `<env>` → Custom → **Upload Full** | `pio run -e stm32_debug -t upload_full` |
| 앱만 굽기 (부트로더가 이미 있을 때) | `<env>` → General → Upload | `pio run -e stm32_debug -t upload` |

Upload Full은 PlatformIO의 Upload와 같은 OpenOCD 설정으로 `full_0x08000000.bin`을 0x08000000에
굽는다. 섹터 0~5만 지우고 설정 섹터 7은 남긴다. 보드 없이 명령만 확인하려면
`PSA_UPLOAD_FULL_PRINT=1`을 설정하고 실행한다. 다른 도구(STM32CubeProgrammer 등)로 구울 때도 같은
파일을 0x08000000에 쓰면 된다 (Full chip erase는 설정까지 지우므로 쓰지 않는다).

업로드 로그 첫머리의 `pc:` 값은 업로드 직전 섹터 0에 무엇이 있었는지 보여 준다: 부트로더면
`0x08000c90` 근처, 그 밖(예: `0x08002da4`)이면 이전 앱이다 — 그때 앱만 올리면 부팅하지 않으므로 Upload Full을 쓴다.

이후 앱 업로드(`-t upload`)는 섹터 1~6만 지우므로 부트로더는 남는다. 반대로 이 브랜치 이전의
앱을 구우면 섹터 0을 덮어써서 부트로더가 지워진다 (그 앱은 0x08000000용이라 그대로 동작한다).

`build-tools/upload.bat`은 이제 `firmware.bin`을 0x08020000에 굽는다. STM32CubeIDE 프로젝트
파일(`.cproject`, `Debug/`)은 갱신하지 않았다 (빌드는 PlatformIO 기준).

## 7. 실기에서 확인할 것 (이 PR에서는 호스트 테스트와 빌드까지만 했다)

1. 부트로더 + 앱 유선 설치 → 평상 부팅, 기존 기능(센서, 히터, SD 로그, 음성) 정상
2. 부팅 시간 변화 없음 (부트로더 평상 경로는 명령어 수십 개)
3. `STMFW.BIN`을 SD에 직접 복사하고 디버거로 BKP31에 `0x55504454`를 쓴 뒤 리셋
   → 굽기 → 새 버전으로 부팅, `reqFwStatus.bootResult == 1`
4. 같은 파일로 한 번 더 → `bootResult == 2 (CURRENT)`, 굽지 않음
5. 굽는 중 전원 차단 (지우기 직후, 중간, 거의 끝) → 다시 켜면 처음부터 굽고 정상 부팅
6. SD 빼고 요청 → `bootResult == 3`, 기존 앱 정상 실행
7. 섹터 1만 지운 상태(앱 없음) + SD에 파일 → 부트로더가 스스로 복구
8. ESP32 구현 후: UART 전송 전체, 재전송·ACK 유실, 전송 중 SD 로그 정상 기록 여부
