//?????#include "hal.h"
#include <string.h>
#include <vl53l0x_platform.h>

#include "../../core/inc/vl53l0x_api.h"
#include "i2c.h"
#include "tim.h"
#include "perf_probe.h"
#include "fast_sensors.h"
#include "uart.h"
#include "lib_log.h"

#define I2C_TIME_OUT_BASE   10
#define I2C_TIME_OUT_BYTE   1
#define VL53L0X_OsDelay(...) HAL_Delay(2)

#define TOF_LOG_ENABLED	1

#ifndef HAL_I2C_MODULE_ENABLED
#warning "HAL I2C module must be enable "
#endif
//extern I2C_HandleTypeDef hi2c1;
//#define VL53L0X_pI2cHandle    (&hi2c1)

/* when not customized by application define dummy one */
#ifndef VL53L0X_GetI2cBus
/** This macro can be overloaded by user to enforce i2c sharing in RTOS context
 */
#   define VL53L0X_GetI2cBus(...) (void)0
#endif

#ifndef VL53L0X_PutI2cBus
/** This macro can be overloaded by user to enforce i2c sharing in RTOS context
 */
#   define VL53L0X_PutI2cBus(...) (void)0
#endif

#ifndef VL53L0X_OsDelay
#   define  VL53L0X_OsDelay(...) (void)0
#endif

#if 0

uint8_t _I2CBuffer[64];

static int _I2CWrite(VL53L0X_DEV Dev, uint8_t *pdata, uint32_t count) {
    int status;
    int i2c_time_out = I2C_TIME_OUT_BASE+ count* I2C_TIME_OUT_BYTE;

    status = HAL_I2C_Master_Transmit(Dev->I2cHandle, Dev->I2cDevAddr, pdata, count, i2c_time_out);
    if (status) {
        //VL6180x_ErrLog("I2C error 0x%x %d len", dev->I2cAddr, len);
        //XNUCLEO6180XA1_I2C1_Init(&hi2c1);
    }
    return status;
}

static int _I2CRead(VL53L0X_DEV Dev, uint8_t *pdata, uint32_t count) {
    int status;
    int i2c_time_out = I2C_TIME_OUT_BASE+ count* I2C_TIME_OUT_BYTE;

    status = HAL_I2C_Master_Receive(Dev->I2cHandle, Dev->I2cDevAddr|1, pdata, count, i2c_time_out);
    if (status) {
        //VL6180x_ErrLog("I2C error 0x%x %d len", dev->I2cAddr, len);
        //XNUCLEO6180XA1_I2C1_Init(&hi2c1);
    }
    return status;
}

// the ranging_sensor_comms.dll will take care of the page selection
VL53L0X_Error VL53L0X_WriteMulti(VL53L0X_DEV Dev, uint8_t index, uint8_t *pdata, uint32_t count) {
    int status_int;
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    if (count > sizeof(_I2CBuffer) - 1) {
        return VL53L0X_ERROR_INVALID_PARAMS;
    }
    _I2CBuffer[0] = index;
    memcpy(&_I2CBuffer[1], pdata, count);
    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, _I2CBuffer, count + 1);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }
    VL53L0X_PutI2cBus();
    return Status;
}

// the ranging_sensor_comms.dll will take care of the page selection
VL53L0X_Error VL53L0X_ReadMulti(VL53L0X_DEV Dev, uint8_t index, uint8_t *pdata, uint32_t count) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;
    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, &index, 1);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
        goto done;
    }
    status_int = _I2CRead(Dev, pdata, count);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }
done:
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_WrByte(VL53L0X_DEV Dev, uint8_t index, uint8_t data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    _I2CBuffer[0] = index;
    _I2CBuffer[1] = data;

    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, _I2CBuffer, 2);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_WrWord(VL53L0X_DEV Dev, uint8_t index, uint16_t data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    _I2CBuffer[0] = index;
    _I2CBuffer[1] = data >> 8;
    _I2CBuffer[2] = data & 0x00FF;

    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, _I2CBuffer, 3);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_WrDWord(VL53L0X_DEV Dev, uint8_t index, uint32_t data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;
    _I2CBuffer[0] = index;
    _I2CBuffer[1] = (data >> 24) & 0xFF;
    _I2CBuffer[2] = (data >> 16) & 0xFF;
    _I2CBuffer[3] = (data >> 8)  & 0xFF;
    _I2CBuffer[4] = (data >> 0 ) & 0xFF;
    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, _I2CBuffer, 5);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_UpdateByte(VL53L0X_DEV Dev, uint8_t index, uint8_t AndData, uint8_t OrData) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    uint8_t data;

    Status = VL53L0X_RdByte(Dev, index, &data);
    if (Status) {
        goto done;
    }
    data = (data & AndData) | OrData;
    Status = VL53L0X_WrByte(Dev, index, data);
done:
    return Status;
}

VL53L0X_Error VL53L0X_RdByte(VL53L0X_DEV Dev, uint8_t index, uint8_t *data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, &index, 1);
    if( status_int ){
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
        goto done;
    }
    status_int = _I2CRead(Dev, data, 1);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }
done:
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_RdWord(VL53L0X_DEV Dev, uint8_t index, uint16_t *data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, &index, 1);

    if( status_int ){
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
        goto done;
    }
    status_int = _I2CRead(Dev, _I2CBuffer, 2);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
        goto done;
    }

    *data = ((uint16_t)_I2CBuffer[0]<<8) + (uint16_t)_I2CBuffer[1];
done:
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_RdDWord(VL53L0X_DEV Dev, uint8_t index, uint32_t *data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    VL53L0X_GetI2cBus();
    status_int = _I2CWrite(Dev, &index, 1);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
        goto done;
    }
    status_int = _I2CRead(Dev, _I2CBuffer, 4);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
        goto done;
    }

    *data = ((uint32_t)_I2CBuffer[0]<<24) + ((uint32_t)_I2CBuffer[1]<<16) + ((uint32_t)_I2CBuffer[2]<<8) + (uint32_t)_I2CBuffer[3];

done:
    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_PollingDelay(VL53L0X_DEV Dev) {
    VL53L0X_Error status = VL53L0X_ERROR_NONE;

    // do nothing
    VL53L0X_OsDelay();
    return status;
}

//end of file
#endif


///////////////////////////////////////////////////////
extern I2C_HandleTypeDef hi2c1;
I2C_HandleTypeDef* p_i2c_tof1 = &hi2c1;

bool b_tof2_gpio;

uint8_t _I2CBuffer[64];
uint32_t i2c_tof2_ok, i2c_tof2_busy, i2c_tof2_err;

//DMA polling

void v_TOF2_GPIO_Callback(){
	b_tof2_gpio = true;
}




void v_TOF2_SHUT_High(){
	HAL_GPIO_WritePin(DO_TOF2_SHUT_GPIO_Port, DO_TOF2_SHUT_Pin, GPIO_PIN_SET);
}

void v_TOF2_SHUT_Low(){
	HAL_GPIO_WritePin(DO_TOF2_SHUT_GPIO_Port, DO_TOF2_SHUT_Pin, GPIO_PIN_RESET);
}

bool b_TOF1_GPIO(){
	return HAL_GPIO_ReadPin(DI_ACT_TOF1_GPIO_GPIO_Port, DI_ACT_TOF1_GPIO_Pin);
}

void v_TOF1_SHUT_High(){
	HAL_GPIO_WritePin(DO_ACT_TOF1_SHUT_GPIO_Port, DO_ACT_TOF1_SHUT_Pin, GPIO_PIN_SET);
}

void v_TOF1_SHUT_Low(){
	HAL_GPIO_WritePin(DO_ACT_TOF1_SHUT_GPIO_Port, DO_ACT_TOF1_SHUT_Pin, GPIO_PIN_RESET);
}

#define VL53L0X_FN_MEM	1

//	Function	//
#define TOF_I2C_TIMEOUT_MS	100

static int _I2CWrite(VL53L0X_DEV Dev, uint8_t index, uint8_t *pdata, uint32_t count) {
	int status = i_I2C1_Write_Sync(Dev->I2cDevAddr, index, pdata, count, TOF_I2C_TIMEOUT_MS);
	if(status == 0)	{i2c_tof2_ok++;}
	else			{i2c_tof2_err++;}
	return status;
}

static int _I2CRead(VL53L0X_DEV Dev, uint8_t index, uint8_t *pdata, uint32_t count) {
	int status = i_I2C1_Read_Sync(Dev->I2cDevAddr, index, pdata, count, TOF_I2C_TIMEOUT_MS);
	if(status == 0)	{i2c_tof2_ok++;}
	else			{i2c_tof2_err++;}
	return status;
}

// the ranging_sensor_comms.dll will take care of the page selection
VL53L0X_Error VL53L0X_WriteMulti(VL53L0X_DEV Dev, uint8_t index, uint8_t *pdata, uint32_t count) {
    int status_int;
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    if (count > sizeof(_I2CBuffer) - 1) {
        return VL53L0X_ERROR_INVALID_PARAMS;
    }

    memcpy(_I2CBuffer, pdata, count);

    VL53L0X_GetI2cBus();

    status_int = _I2CWrite(Dev, index, _I2CBuffer, count);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    VL53L0X_PutI2cBus();
    return Status;
}

// the ranging_sensor_comms.dll will take care of the page selection
VL53L0X_Error VL53L0X_ReadMulti(VL53L0X_DEV Dev, uint8_t index, uint8_t *pdata, uint32_t count) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;
    VL53L0X_GetI2cBus();

    status_int = _I2CRead(Dev, index, pdata, count);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_WrByte(VL53L0X_DEV Dev, uint8_t index, uint8_t data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    _I2CBuffer[0] = data;

    VL53L0X_GetI2cBus();

    status_int = _I2CWrite(Dev, index, _I2CBuffer, 1);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_WrWord(VL53L0X_DEV Dev, uint8_t index, uint16_t data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    _I2CBuffer[0] = data >> 8;
    _I2CBuffer[1] = data & 0x00FF;

    VL53L0X_GetI2cBus();

    status_int = _I2CWrite(Dev, index, _I2CBuffer, 2);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_WrDWord(VL53L0X_DEV Dev, uint8_t index, uint32_t data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    _I2CBuffer[0] = (data >> 24) & 0xFF;
    _I2CBuffer[1] = (data >> 16) & 0xFF;
    _I2CBuffer[2] = (data >> 8)  & 0xFF;
    _I2CBuffer[3] = (data >> 0 ) & 0xFF;

    VL53L0X_GetI2cBus();

    status_int = _I2CWrite(Dev, index, _I2CBuffer, 4);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_UpdateByte(VL53L0X_DEV Dev, uint8_t index, uint8_t AndData, uint8_t OrData) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    uint8_t data;

    Status = VL53L0X_RdByte(Dev, index, &data);
    if (Status) {
        goto done;
    }
    data = (data & AndData) | OrData;
    Status = VL53L0X_WrByte(Dev, index, data);
done:
    return Status;
}

VL53L0X_Error VL53L0X_RdByte(VL53L0X_DEV Dev, uint8_t index, uint8_t *data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    VL53L0X_GetI2cBus();

    status_int = _I2CRead(Dev, index, data, 1);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_RdWord(VL53L0X_DEV Dev, uint8_t index, uint16_t *data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    VL53L0X_GetI2cBus();

    status_int = _I2CRead(Dev, index, _I2CBuffer, 2);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    *data = ((uint16_t)_I2CBuffer[0]<<8) + (uint16_t)_I2CBuffer[1];

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_RdDWord(VL53L0X_DEV Dev, uint8_t index, uint32_t *data) {
    VL53L0X_Error Status = VL53L0X_ERROR_NONE;
    int32_t status_int;

    VL53L0X_GetI2cBus();

    status_int = _I2CRead(Dev, index, _I2CBuffer, 4);
    if (status_int != 0) {
        Status = VL53L0X_ERROR_CONTROL_INTERFACE;
    }

    *data = ((uint32_t)_I2CBuffer[0]<<24) + ((uint32_t)_I2CBuffer[1]<<16) + ((uint32_t)_I2CBuffer[2]<<8) + (uint32_t)_I2CBuffer[3];

    VL53L0X_PutI2cBus();
    return Status;
}

VL53L0X_Error VL53L0X_PollingDelay(VL53L0X_DEV Dev) {
    VL53L0X_Error status = VL53L0X_ERROR_NONE;

    // do nothing
    VL53L0X_OsDelay();
    return status;
}




//	user	//
VL53L0X_Dev_t tof1;
VL53L0X_Dev_t tof2;


VL53L0X_DEV p_dev1 = &tof1;
VL53L0X_DEV p_dev2 = &tof2;
VL53L0X_Version_t tof_ver1, tof_ver2;
VL53L0X_DeviceInfo_t tof_info1, tof_info2;


uint32_t tof_err;

#if PSA_FAST_SENSORS
// Back-to-back ranging at the minimum budget, polled every 5 ms: a new distance
// every ~22 ms. Poll counts no longer match the ranging rate, so the stuck and
// not-ready faults are time based and keep their 5 s windows.
#define TOF_TIMING_BUDGET_US     20000  // VL53L0X minimum (ST "high speed")
#define TOF_POLL_ITV_MS          5
#define TOF_STUCK_MS             5000   // same valid reading (or 0 mm) this long
#define TOF_NOT_READY_MS         5000   // no new measurement this long
#else
#define TOF_POLL_ITV_MS          100
#define TOF_STUCK_THRESHOLD      50  // 50 x 100ms = 5s
#define TOF_NOT_READY_THRESHOLD  50  // 50 x 100ms = 5s
#endif

static uint32_t u32_tof_prev_val;   // prev measurement (mm<<8 | frac)
static uint8_t  u8_tof_stuck_cnt;   // consecutive same-value counter
static uint8_t  u8_tof_stuck;       // stuck detected flag
static uint8_t  u8_tof_not_ready_cnt; // consecutive data-not-ready counter
#if PSA_FAST_SENSORS
static uint32_t u32_tof_stuck_since;  // tick the repeating reading began (valid while stuck_cnt > 0)
static uint32_t u32_tof_last_ready;   // tick of the last new measurement
#endif


int i_TOF_Init(VL53L0X_DEV dev, VL53L0X_Version_t* ver, VL53L0X_DeviceInfo_t* info){
	VL53L0X_Error status;
	status = VL53L0X_GetVersion(ver);
	if(status != VL53L0X_ERROR_NONE){
#if TOF_LOG_ENABLED
		LOG_ERROR("VL53L0X", "GetVersion fail");
#endif
		return -1;
	}

	status = VL53L0X_DataInit(dev);
	if(status != VL53L0X_ERROR_NONE){
#if TOF_LOG_ENABLED
		LOG_ERROR("VL53L0X", "DataInit fail");
#endif
		return -1;
	}

	status = VL53L0X_GetDeviceInfo(dev, info);
	if(status != VL53L0X_ERROR_NONE){
#if TOF_LOG_ENABLED
		LOG_ERROR("VL53L0X", "GetDeviceInfo fail");
#endif
		return -1;
	}
	return 0;
}


uint8_t VhvSettings;
uint32_t refSpadCount;
uint8_t isAperture;
uint8_t phaseCal;

VL53L0X_RangingMeasurementData_t singleMeas[16];
FixPoint1616_t LimitCheckCurrent[16];

#define TOF_RAING_DELAY_ADD	0

void v_TOF_RangingTest(VL53L0X_DEV dev){
	VL53L0X_Error status;


	//VL53L0X_STATE_WAIT_STATICINIT to VL53L0X_STATE_IDLE.
	status = VL53L0X_StaticInit(dev);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif
	status = VL53L0X_PerformRefCalibration(dev, &VhvSettings, &phaseCal);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif
	status = VL53L0X_PerformRefSpadManagement(dev, &refSpadCount, &isAperture);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif
	status = VL53L0X_SetDeviceMode(dev, VL53L0X_DEVICEMODE_SINGLE_RANGING);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif
	//Enable/Disable Sigma and Signal cheeck
	status = VL53L0X_SetLimitCheckEnable(dev, VL53L0X_CHECKENABLE_SIGMA_FINAL_RANGE, 1);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif
	status = VL53L0X_SetLimitCheckEnable(dev, VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, 1);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif

	//RANGE_IGNORE_THRESHOLD
	status = VL53L0X_SetLimitCheckEnable(dev, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, 1);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif
	status = VL53L0X_SetLimitCheckValue(dev, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, (FixPoint1616_t)(1.5*0.023*65536));
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
#if TOF_RAING_DELAY_ADD
	HAL_Delay(2);
#endif

#if 0
	for(int i=0; i<10; i++){
		status = VL53L0X_PerformSingleRangingMeasurement(p_dev1, &singleMeas[i]);
		VL53L0X_GetLimitCheckCurrent(p_dev1, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, &LimitCheckCurrent[i]);
	}
#endif

}

int i_TOF_RangingTest_Cont(VL53L0X_DEV dev){
	//VL53L0X_STATE_WAIT_STATICINIT to VL53L0X_STATE_IDLE.
	if(VL53L0X_StaticInit(dev) != VL53L0X_ERROR_NONE){return -1;}
	if(VL53L0X_PerformRefCalibration(dev, &VhvSettings, &phaseCal) != VL53L0X_ERROR_NONE){return -1;}
	if(VL53L0X_PerformRefSpadManagement(dev, &refSpadCount, &isAperture) != VL53L0X_ERROR_NONE){return -1;}
#if PSA_FAST_SENSORS
	if(VL53L0X_SetMeasurementTimingBudgetMicroSeconds(dev, TOF_TIMING_BUDGET_US) != VL53L0X_ERROR_NONE){return -1;}
	if(VL53L0X_SetDeviceMode(dev, VL53L0X_DEVICEMODE_CONTINUOUS_RANGING) != VL53L0X_ERROR_NONE){return -1;}
#else
	if(VL53L0X_SetDeviceMode(dev, VL53L0X_DEVICEMODE_CONTINUOUS_TIMED_RANGING) != VL53L0X_ERROR_NONE){return -1;}
	if(VL53L0X_SetInterMeasurementPeriodMilliSeconds(dev, 100) != VL53L0X_ERROR_NONE){return -1;}
#endif
	if(VL53L0X_StartMeasurement(dev) != VL53L0X_ERROR_NONE){return -1;}
	return 0;
}



uint32_t tof2_measure;
VL53L0X_RangingMeasurementData_t tof2_m;

uint32_t tof_retry;

uint8_t prodMajor1, prodMinor1;
uint8_t prodMajor2, prodMinor2;

#define TOF_TOGGLE_TEST	1


uint8_t rdBuf[16];


void v_TOF_CommCheck(){
	static uint32_t timRef;
	static bool config;
#if TOF_TOGGLE_TEST
	static uint16_t toggle;
#endif
	if(_b_Tim_Is_OVR(u32_Tim_1msGet(), timRef, 500)){
		timRef = u32_Tim_1msGet();

		if(config == false){
			tof1.I2cDevAddr = ADDR_TOF1;
			tof1.I2cHandle = p_i2c_tof1;

			v_TOF1_SHUT_High();
			HAL_Delay(200);
			config = true;
			toggle = 0;
		}
		else{
			VL53L0X_Error status;
			//status = VL53L0X_GetDeviceInfo(p_dev2, &tof_info);
#if TOF_TOGGLE_TEST
			if(toggle & 1){
				//TOF2
				//status = VL53L0X_GetProductRevision(p_dev2, &prodMajor2, &prodMinor2);
				status = _I2CRead(p_dev2, 0xC0, rdBuf, 1);
				if(status != VL53L0X_ERROR_NONE){
					tof_err++;
					LOG_ERROR("VL53L0X", "TOF2 GetDeviceInfo fail");
				}
				else{
					LOG_INFO("VL53L0X", "TOF2 GetDeviceInfo succ : %2X", rdBuf[0]);
				}
			}
			else{
				//TOF1
				//status = VL53L0X_GetProductRevision(p_dev1, &prodMajor1, &prodMinor1);
				status = _I2CRead(p_dev1, 0xC0, rdBuf, 1);
				if(status != VL53L0X_ERROR_NONE){
					tof_err++;
					LOG_ERROR("VL53L0X", "TOF1 GetDeviceInfo fail");
				}
				else{
					LOG_INFO("VL53L0X", "TOF1 GetDeviceInfo succ : %2X", rdBuf[0]);
				}
			}
			toggle++;
#else
			status = VL53L0X_GetProductRevision(p_dev1, &prodMajor1, &prodMinor1);
			if(status != VL53L0X_ERROR_NONE){
				tof_err++;
				LOG_ERROR("VL53L0X", "GetDeviceInfo fail");
			}
			else{
				LOG_INFO("VL53L0X", "GetDeviceInfo succ");
			}
#endif
		}
	}
}

#include "mode.h"
#define TOF_SINGLE	0
#define TOF2_ACTIVE	0


VL53L0X_RangingMeasurementData_t tof1_meas, tof2_meas;
FixPoint1616_t lmtCurrent1, lmtCurrent2;
/*
 * tBOOT	: XSHUT HIGH stable time	: 1.2 ms (maximum)
 *
 *
 */



e_COMM_STAT_t e_tof_config;

void v_TOF_Deinit(){
	if(e_tof_config == COMM_STAT_DONE){
		VL53L0X_StopMeasurement(p_dev1);  // graceful stop before XSHUT LOW
		uint32_t stopStatus = 0;
		for(int i = 0; i < 100; i++){
			VL53L0X_GetStopCompletedStatus(p_dev1, &stopStatus);
			if(stopStatus) break;
			HAL_Delay(2);
		}
		VL53L0X_ClearInterruptMask(p_dev1, 0);
	}
	e_tof_config = COMM_STAT_READY;
}

void v_TOF_Deinit_NoI2C(){
	// Hardware kill only — no I2C writes (for stuck recovery)
	v_TOF1_SHUT_Low();
	HAL_Delay(10);
	e_tof_config = COMM_STAT_READY;
}

e_COMM_STAT_t e_TOF_Ready(){
	if(e_tof_config == COMM_STAT_READY){
		p_dev1->I2cDevAddr = ADDR_TOF1;
		p_dev1->I2cHandle = p_i2c_tof1;

		v_TOF1_SHUT_Low();
		HAL_Delay(10);
		v_TOF1_SHUT_High();
		HAL_Delay(2);  // tBOOT max = 1.2ms

		// Poll MODEL_ID to confirm firmware boot complete
		{
			uint8_t modelId = 0;
			for(int i = 0; i < 100; i++){
				VL53L0X_RdByte(p_dev1, 0xC0, &modelId);
				if(modelId == 0xEE) break;
				HAL_Delay(1);
			}
			if(modelId != 0xEE){
				LOG_ERROR("TOF", "Boot fail, modelId=0x%02X", modelId);
				return e_tof_config = COMM_STAT_ERR;
			}
		}

		LOG_INFO("TOF", "Init addr=0x%02X", ADDR_TOF1);

		if(i_TOF_Init(p_dev1, &tof_ver1, &tof_info1) != 0){
			LOG_ERROR("TOF", "Init FAIL");
			return e_tof_config = COMM_STAT_ERR;
		}
		LOG_INFO("TOF", "Init OK, ranging...");

#if TOF_SINGLE
		v_TOF_RangingTest(p_dev1);
		v_TOF_RangingTest(p_dev2);
#else
		if(i_TOF_RangingTest_Cont(p_dev1) != 0){
			LOG_ERROR("TOF", "Ranging start FAIL");
			return e_tof_config = COMM_STAT_ERR;
		}
#endif
		LOG_INFO("TOF", "Ranging OK - READY");
#if PSA_PERF_PROBE
		{
			uint32_t budgetUs = 0;
			VL53L0X_Error budgetSt = VL53L0X_GetMeasurementTimingBudgetMicroSeconds(p_dev1, &budgetUs);
			LOG_INFO("TOF", "timing budget=%lu us (st=%d)", (unsigned long)budgetUs, (int)budgetSt);
		}
#endif
		e_tof_config = COMM_STAT_DONE;
	}
	return e_tof_config;
}


uint8_t tof_ready1;

void v_TOF_Handler(){
	static uint32_t timRef;
	static uint32_t logRef;
	if(e_tof_config != COMM_STAT_DONE){return;}
	if(!_b_Tim_Is_OVR(u32_Tim_1msGet(), timRef, TOF_POLL_ITV_MS)){return;}
	timRef = u32_Tim_1msGet();
#if PSA_FAST_SENSORS
	if(u32_tof_last_ready == 0){u32_tof_last_ready = timRef;}
#endif

	int status;
#if TOF_SINGLE
	status = VL53L0X_PerformSingleRangingMeasurement(p_dev1, &tof1_meas);
	VL53L0X_GetLimitCheckCurrent(p_dev1, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, &lmtCurrent1);

	status = VL53L0X_PerformSingleRangingMeasurement(p_dev2, &tof2_meas);
	VL53L0X_GetLimitCheckCurrent(p_dev1, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, &lmtCurrent2);
#else
	status = VL53L0X_GetMeasurementDataReady(p_dev1, &tof_ready1);
	if(status != VL53L0X_ERROR_NONE){tof_err++;}
	if(tof_ready1 == 1){
		u8_tof_not_ready_cnt = 0;
#if PSA_FAST_SENSORS
		u32_tof_last_ready = u32_Tim_1msGet();
#endif
		status = VL53L0X_GetRangingMeasurementData(p_dev1, &tof1_meas);
		if(status != VL53L0X_ERROR_NONE){tof_err++;}
		VL53L0X_ClearInterruptMask(p_dev1, 0);
		PERF_STMT(u32_perf_tofUpdateTick = u32_Tim_1msGet());	// poll time, not conversion-complete time

		// === Stuck detection (with RangeStatus validation) ===
		{
			uint16_t mm   = tof1_meas.RangeMilliMeter;
			uint8_t  frac = tof1_meas.RangeFractionalPart;
			uint8_t  rs   = tof1_meas.RangeStatus;
			uint32_t val  = ((uint32_t)mm << 8) | frac;

			if(rs == 0 && mm == 0){
				// 0mm with "valid" status = sensor fault
#if PSA_FAST_SENSORS
				if(u8_tof_stuck_cnt == 0) u32_tof_stuck_since = u32_tof_last_ready;
#endif
				if(u8_tof_stuck_cnt < 255) u8_tof_stuck_cnt++;
			} else if(rs == 0 && val == u32_tof_prev_val){
				// Same valid reading repeating
#if PSA_FAST_SENSORS
				if(u8_tof_stuck_cnt == 0) u32_tof_stuck_since = u32_tof_last_ready;
#endif
				if(u8_tof_stuck_cnt < 255) u8_tof_stuck_cnt++;
			} else if(rs != 0){
				// Measurement error (no target, sigma fail, etc.) — not stuck
				u8_tof_stuck_cnt = 0;
			} else {
				u8_tof_stuck_cnt = 0;
			}
			u32_tof_prev_val = val;

#if PSA_FAST_SENSORS
			if(u8_tof_stuck_cnt && (uint32_t)(u32_tof_last_ready - u32_tof_stuck_since) >= TOF_STUCK_MS){
				u8_tof_stuck = 1;
			}
#else
			if(u8_tof_stuck_cnt >= TOF_STUCK_THRESHOLD){
				u8_tof_stuck = 1;
			}
#endif
		}
	} else {
		// data-not-ready timeout: sensor dead / I2C hung
		if(u8_tof_not_ready_cnt < 255) u8_tof_not_ready_cnt++;
#if PSA_FAST_SENSORS
		if((uint32_t)(u32_Tim_1msGet() - u32_tof_last_ready) >= TOF_NOT_READY_MS){
			u8_tof_stuck = 1;
		}
#else
		if(u8_tof_not_ready_cnt >= TOF_NOT_READY_THRESHOLD){
			u8_tof_stuck = 1;
		}
#endif
	}
#endif

	// 1s periodic distance log for RTT debug
	if(_b_Tim_Is_OVR(u32_Tim_1msGet(), logRef, 1000)){
		logRef = u32_Tim_1msGet();
		LOG_INFO("TOF", "d=%u rs=%u e=%u sc=%u nr=%u",
			(unsigned)tof1_meas.RangeMilliMeter,
			(unsigned)tof1_meas.RangeStatus,
			(unsigned)tof_err,
			(unsigned)u8_tof_stuck_cnt,
			(unsigned)u8_tof_not_ready_cnt);
	}
}


uint16_t u16_TOF_Get_1(){
	return tof1_meas.RangeMilliMeter;
}

uint8_t u8_TOF_Get_Frac_1(){
	return tof1_meas.RangeFractionalPart;
}

uint16_t u16_TOF_Get_2(){
	return tof2_meas.RangeMilliMeter;
}

uint8_t u8_TOF_Is_Stuck(void){ return u8_tof_stuck; }

void v_TOF_Clear_Stuck(void){
	u8_tof_stuck = 0;
	u8_tof_stuck_cnt = 0;
	u32_tof_prev_val = 0;
	u8_tof_not_ready_cnt = 0;
#if PSA_FAST_SENSORS
	u32_tof_stuck_since = 0;
	u32_tof_last_ready = 0;
#endif
	tof_err = 0;
}


#if 0

void v_TOF_Handler(){
	static uint32_t timRef;
	if(!_b_Tim_Is_OVR(u32_Tim_1msGet(), timRef, 100)){return;}
	timRef = u32_Tim_1msGet();
	static bool config;
	//static uint32_t timRef;
	if(config == false){
		config = true;
		p_dev1->I2cDevAddr = ADDR_TOF1;
		p_dev1->I2cHandle = p_i2c_tof1;

		p_dev2->I2cDevAddr = ADDR_TOF2;
		p_dev2->I2cHandle = p_i2c_tof2;

		v_TOF2_SHUT_High();
		v_TOF1_SHUT_High();

		HAL_Delay(100);

		v_TOF_Init(p_dev1, &tof_ver1, &tof_info1);
		v_TOF_Init(p_dev2, &tof_ver2, &tof_info2);
#if TOF_SINGLE
		v_TOF_RangingTest(p_dev1);
		v_TOF_RangingTest(p_dev2);
#else
		i_TOF_RangingTest_Cont(p_dev1);
		i_TOF_RangingTest_Cont(p_dev2);
#endif
	}
	else{
		int status;
#if TOF_SINGLE
		status = VL53L0X_PerformSingleRangingMeasurement(p_dev1, &tof1_meas);
		VL53L0X_GetLimitCheckCurrent(p_dev1, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, &lmtCurrent1);

		status = VL53L0X_PerformSingleRangingMeasurement(p_dev2, &tof2_meas);
		VL53L0X_GetLimitCheckCurrent(p_dev1, VL53L0X_CHECKENABLE_RANGE_IGNORE_THRESHOLD, &lmtCurrent2);
#else
		status = VL53L0X_GetRangingMeasurementData(p_dev1, &tof1_meas);
		if(status != VL53L0X_ERROR_NONE){tof_err++;}
		VL53L0X_ClearInterruptMask(p_dev1, 0);

		status = VL53L0X_GetRangingMeasurementData(p_dev2, &tof2_meas);
		if(status != VL53L0X_ERROR_NONE){tof_err++;}
		VL53L0X_ClearInterruptMask(p_dev2, 0);
#endif
	}
}

#endif

