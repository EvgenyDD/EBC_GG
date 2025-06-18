#include "bq34z100.h"
#include "i2c_common.h"
#include "platform.h"
#include "uart_common.h"
#include <stddef.h>
#include <string.h>

#define CFG_MF_DATE 11715
#define CFG_DESIGN_CAPACITY 10400 // mAh
#define CFG_DESIGN_ENERGY 41184	  // in mWh; /2: 411.84 Wh or 411840 *=> /10 41184 mWh

#define BQ34Z100_ADDR 0xAA
#define BQ34Z100_SEALED_TO_UNSEALED_KEY 0x36720414 // default key

#define SUBCLASS_CONFIG_DATA 0x30
#define SUBCLASS_CONFIG_REGS 0x40
#define SUBCLASS_GG_IT_CFG 0x50
#define SUBCLASS_GG_CUR_THRS 0x51
#define SUBCLASS_GG_STATE 0x52
#define SUBCLASS_CALIB_DATA 0x68

#define UPPER_BYTE(X) ((X) >> 8)
#define LOWER_BYTE(X) ((X) & 0xFF)
#define U16_MSB(x) UPPER_BYTE(x), LOWER_BYTE(x)
#define U16_LSB(x) LOWER_BYTE(x), UPPER_BYTE(x)

#define RRC(x, name)                                          \
	sts = bq34z100_get_ctrl(x, &v16);                         \
	if(sts) uart_print("Error reading %s: %d\n", #name, sts); \
	uart_print("%s: %d x%x\n", #name, v16, v16);

#define RR8(x, name)                                          \
	sts = bq34z100_get_u8(x, &v8);                            \
	if(sts) uart_print("Error reading %s: %d\n", #name, sts); \
	uart_print("%s: %d x%x\n", #name, v8, v8);

#define RR16(x, name)                                         \
	sts = bq34z100_get_u16(x, &v16);                          \
	if(sts) uart_print("Error reading %s: %d\n", #name, sts); \
	uart_print("%s: %d x%x\n", #name, v16, v16);

#define p_a_32(a)                    \
	for(uint32_t i = 0; i < 32; i++) \
		uart_print("%02x ", a[i]);   \
	uart_print("\n");

static uint8_t block_config_data[] = {
	0x0e, 0x10,										//
	U16_MSB(CFG_MF_DATE),							// Manufacture Date; Day + Mo*32 + (Yr - 1980) * 256
	U16_MSB(1),										// Serial Number; default: 1
	U16_MSB(0),										// Cycle Count; default: 0
	U16_MSB((uint16_t)(0.9 * CFG_DESIGN_CAPACITY)), // CC Threshold; mAh; default: 900
	100,											// Max Error Limit; %; default: 100
	U16_MSB(CFG_DESIGN_CAPACITY),					// Design Capacity; mAh; default: 1000
	U16_MSB(CFG_DESIGN_ENERGY),						// Design Energy; mWh; default: 5400
	0xFE, 0x70,										// SOH Load I; mA; default: -400 (xFE70)
	U16_MSB(3650),									// Cell Charge Voltage T1-T2; mV; default: 4200
	U16_MSB(3600),									// Cell Charge Voltage T2-T3; mV; default: 4200
	U16_MSB(3500),									// Cell Charge Voltage T3-T4; mV; default: 4100
	10,												// Charge Current T1-T2; %; default: 10
	50,												// Charge Current T2-T3; %; default: 50
	30,												// Charge Current T3-T4; %; default: 30
	0,												// JEITA T1; C; default: 0
	10,												// JEITA T2; C; default: 10
	45,												// JEITA T3; C; default: 45
	55,												// JEITA T4; C; default: 55
	10,												// Design Energy Scale
	0x0B,											// Device Name start; default: 0xb
};

static uint8_t block_config_registers[] = {
	U16_MSB(0x41d9), // Pack Configuration; default: 0x41d9
	0xaf,			 // Pack Configuration B; default: 0xaf
	0x37,			 // Pack Configuration C; default: 0x37
	0,				 // LED_Comm Configuration; default: 0
	U16_MSB(0),		 // Alert Configuration; default: 0
	24 / 2,			 // Num series cell; default: 1
	0, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static uint8_t block_gg_it_config_0[] = {
	0x01,									  // Load Select; default: 1
	0,										  // Load Mode; default: 0
	0x01, 0xf4, 0, 0x1e, 0, 0x3c, 0x0e, 0x10, //
	U16_MSB(10),							  // Res Current; mA; default: 10
	0x46, 0x05,								  //
	0x32,									  // Max Res Factor; default: 50
	0x01,									  // Min Res Factor; default: 1
	0x0F,									  //
	U16_MSB(500),							  // RA Filter; default: 500
	0, 0x64, 0x46, 0x50, 0x0a, 0x0e, 0xd8, 0x0e, 0x99, 0x01, 0x90, 0, 0x64};

static uint8_t block_gg_it_config_1[] = {
	0x19, 0, 0x01, 0, 0x14, 0, 0x01, 0, 0x14, 0x03, 0x23, 0x07, 0x08, 0x25, 0x5a,
	50,			   // Min PassedChg NiMH-LA 1st Qmax; %; default: 50
	0x0f,		   //
	100,		   // Maximum Qmax Change; %; default: 100
	0x60, 0, 0xa0, //
	U16_MSB(2900), // Cell Terminate Voltage; mV; default: 3000
	U16_MSB(200),  // Cell Term V Delta; mv; default: 200
	0x28,		   //
	U16_MSB(500),  // ResRelax Time; s; default: 500
	0, 0,		   //
	U16_MSB(0)	   // User Rate-mA; mA; default: 0
};

static uint8_t block_gg_it_config_2[] = {
	U16_MSB(0),				// User Rate-Pwr; mW/cW; default: 0
	U16_MSB(0),				// Reserve Cap-mAh; mAh; default: 0
	U16_MSB(0),				// Reserve Energy; mWh/cWh; default: 0
	0x43, 0x80,				//
	4,						// Max Scale Back Grid; default: 4
	U16_MSB(0),				// Cell Min DeltaV; mV; default: 0
	15,						// Ra Max Delta; %; default: 15
	U16_MSB(42),			// Design Resistance; mOhm; default: 42
	4,						// Reference Grid; default: 4
	10,						// Qmax Max Delta %, mAh; default: 10
	U16_MSB(32000),			// Max Res Scale; default: 32000
	U16_MSB(1),				// Min Res Scale; default: 1
	10,						// Fast Scale Start SOC; %; default: 10
	0xfe, 0x76, 0xe7, 0x54, //
	U16_MSB(40),			// Charge Hys V Shift; mV; default: 40
	U16_MSB(1000),			// Smooth Relax Time; s; default: 1000
	0, 0, 0};

static uint8_t block_gg_curr_thrs[] = {
	U16_MSB(60),  // Dsg Current Threshold; mA; default: 60
	U16_MSB(75),  // Chg Current Threshold; mA, default: 75
	U16_MSB(100), // Quit Current; mA; default: 40
	U16_MSB(60),  // Dsg Relax Time; s; default: 60
	60,			  // Chg Relax Time; s; default: 60
	U16_MSB(400), // Cell Max IR Correct; mV, default: 400
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static uint8_t block_gg_state[] = {
	U16_MSB(CFG_DESIGN_CAPACITY), // Qmax Cell 0; mAh; default: 1000
	U16_MSB(0),					  // Cycle Count; default: 0
	0,							  // Update Status; default: 0
	U16_MSB(3600),				  // Cell V at Chg Term; mV; default: 4200
	0xFE, 0xD5,					  // Avg I Last Run; mA; default: -299 (xFED5)
	0xFB, 0x95,					  // Avg P Last Run; mWh; default: -1131 (xFB95)
	U16_MSB(2),					  // Cell Delta Voltage; mV; default: 2
	U16_MSB(2),					  // T Rise; default: 20
	U16_MSB(1000),				  // T Time Constant; default: 1000
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static uint8_t block_calib_data[] = {
	0x7f, 0x71, 0x20, 0x5c, // CC Gain, 4 byte float; mOhm, default: 0.4768
	0x94, 0x08, 0x98, 0xc0, // CC Delta, 4 byte float; mOhm, default: 567744.56
	0xFB, 0x50,				// CC Offset; default: -1200 (xFB50)
	0,						// Board Offset; default: 0
	0,						// Int Temp Offset; 0.1C; default: 0
	0,						// Ext Temp Offset; 0.1C; default: 0
	0,						//
	U16_MSB(5000),			// Voltage Divider; default: 5000
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static int _unseal(void)
{
	uint16_t unseal_key1 = BQ34Z100_SEALED_TO_UNSEALED_KEY & 0xFFFF, unseal_key2 = BQ34Z100_SEALED_TO_UNSEALED_KEY >> 16U;
	uint8_t command_list0[3] = {BQ34Z100_CONTROL, U16_LSB(unseal_key1)}, command_list1[3] = {BQ34Z100_CONTROL, U16_LSB(unseal_key2)};
	int sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command_list0, 3);
	if(sts) return sts;
	return HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command_list1, 3);
}

static int _read_flash(uint8_t data_flash_subclass, uint8_t offset /* 0 - 31 */, uint8_t data[32])
{
	uint8_t command[2];
	command[0] = BQ34Z100_BLOCK_DATA_CONTROL; // enable block data flash control
	command[1] = 0;
	int sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;
	platform_watchdog_reset();
	delay_ms(40);

	command[0] = BQ34Z100_DATA_FLASH_CLASS; // specify data flash class
	command[1] = data_flash_subclass;
	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;
	platform_watchdog_reset();
	delay_ms(40);

	command[0] = BQ34Z100_DATA_FLASH_BLOCK; // specify data flash block
	command[1] = offset;
	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;
	platform_watchdog_reset();
	delay_ms(40);

	return HAL_I2C_Mem_Read(BQ34Z100_ADDR, BQ34Z100_BLOCK_DATA, false, data, 32); // read block
}

static int _write_flash(uint8_t data_flash_subclass, uint8_t data_flash_block, uint8_t value[32])
{
	uint8_t command[33];
	command[0] = BQ34Z100_BLOCK_DATA_CONTROL; // enable block data flash control
	command[1] = 0;
	int sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;

	command[0] = BQ34Z100_DATA_FLASH_CLASS; // specify data flash class
	command[1] = data_flash_subclass;
	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;

	command[0] = BQ34Z100_DATA_FLASH_BLOCK; // specify data flash block
	command[1] = data_flash_block;
	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;

	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, value, 32); // write block
	if(sts) return sts;
	platform_watchdog_reset();
	delay_ms(250);

	uint8_t temp = 0;
	for(uint8_t i = 0; i < 32; i++)
		temp += value[i];
	command[0] = BQ34Z100_BLOCK_DATA_CHECKSUM; // write checksum
	command[1] = 255 - temp;
	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command, 2);
	if(sts) return sts;
	platform_watchdog_reset();
	delay_ms(250);

	uint8_t command_list[3] = {BQ34Z100_CONTROL, U16_LSB(BQ34Z100_CONTROL_RESET)}; // reset the gauge
	sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command_list, 3);
	platform_watchdog_reset();
	delay_ms(250);
	return sts;
}

int bq34z100_flash(void)
{
	int sts = _unseal();
	if(sts) return sts;
	platform_watchdog_reset();
	delay_ms(100);

	sts = _write_flash(SUBCLASS_CONFIG_DATA, 0, block_config_data);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_CONFIG_REGS, 0, block_config_registers);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_GG_IT_CFG, 0, block_gg_it_config_0);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_GG_IT_CFG, 1, block_gg_it_config_1);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_GG_IT_CFG, 2, block_gg_it_config_2);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_GG_CUR_THRS, 0, block_gg_curr_thrs);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_GG_STATE, 0, block_gg_state);
	if(sts) return sts;

	sts = _write_flash(SUBCLASS_CALIB_DATA, 0, block_calib_data);
	if(sts) return sts;

	return 0;
}

// BQ34Z100_CONTROL_STATUS
// BQ34Z100_DEVICE_TYPE
// BQ34Z100_FW_VERSION
// BQ34Z100_HW_VERSION
// BQ34Z100_RESET_DATA
// BQ34Z100_PREV_MACWRITE
// BQ34Z100_CHEM_ID
// BQ34Z100_DF_VERSION
int bq34z100_get_ctrl(uint16_t subcommand, uint16_t *val)
{
	uint8_t cmd[3] = {BQ34Z100_CONTROL, U16_LSB(subcommand)}, v[2];
	int sts = HAL_I2C_Master_Transmit(BQ34Z100_ADDR, cmd, 3);
	if(sts) return sts;
	sts = HAL_I2C_Mem_Read(BQ34Z100_ADDR, 0, false, v, 2);
	if(sts) return sts;
	*val = (v[1] << 8) | v[0];
	return 0;
}

// BQ34Z100_STATE_OF_CHARGE
// BQ34Z100_MAX_ERROR
// BQ34Z100_GRID_NUMBER
// BQ34Z100_LEARNED_STATUS
int bq34z100_get_u8(uint8_t command, uint8_t *v)
{
	return HAL_I2C_Mem_Read(BQ34Z100_ADDR, command, false, v, 1);
}

// BQ34Z100_REMAINING_CAPACITY
// BQ34Z100_FULL_CHARGE_CAPACITY
// BQ34Z100_VOLTAGE
// BQ34Z100_AVERAGE_CURRENT
// BQ34Z100_TEMPERATURE
// BQ34Z100_FLAGS
// BQ34Z100_CURRENT
// BQ34Z100_FLAGSB
// BQ34Z100_AVERAGE_TIME_TO_EMPTY
// BQ34Z100_AVERAGE_TIME_TO_FULL
// BQ34Z100_PASSED_CHARGE
// BQ34Z100_DOD0_TIME
// BQ34Z100_AVAILABLE_ENERGY
// BQ34Z100_AVERAGE_POWER
// BQ34Z100_SERIAL_NUMBER
// BQ34Z100_INTERNAL_TEMP
// BQ34Z100_CYCLE_COUNT
// BQ34Z100_STATE_OF_HEALTH
// BQ34Z100_CHARGE_VOLTAGE
// BQ34Z100_CHARGE_CURRENT
// BQ34Z100_PACK_CONFIGURATION
// BQ34Z100_DESIGN_CAPACITY
// BQ34Z100_DOD_AT_EOC
// BQ34Z100_Q_START
// BQ34Z100_TRUE_RC
// BQ34Z100_TRUE_FCC
// BQ34Z100_STATE_TIME
// BQ34Z100_Q_MAX_PASSED_Q
// BQ34Z100_DOD0
// BQ34Z100_Q_MAX_DOD0
// BQ34Z100_Q_MAX_TIME
int bq34z100_get_u16(uint8_t command, uint16_t *val)
{
	uint8_t v[2];
	int sts = HAL_I2C_Mem_Read(BQ34Z100_ADDR, command, false, v, 2);
	if(sts) return sts;
	*val = (v[1] << 8) | v[0];
	return 0;
}

// BQ34Z100_BOARD_OFFSET
// BQ34Z100_CC_OFFSET
// BQ34Z100_CC_OFFSET_SLAVE
// BQ34Z100_SET_FULLSLEEP
// BQ34Z100_STATIC_CHEM_CHKSUM
// BQ34Z100_SEALED
// BQ34Z100_IT_ENABLE
// BQ34Z100_CAL_ENABLE
// BQ34Z100_CONTROL_RESET
// BQ34Z100_EXIT_CAL
// BQ34Z100_ENTER_CAL
// BQ34Z100_OFFSET_CAL
int bq34z100_set(uint16_t subcommand)
{
	uint8_t command_list[3] = {BQ34Z100_CONTROL, U16_LSB(subcommand)};
	return HAL_I2C_Master_Transmit(BQ34Z100_ADDR, command_list, 3);
}

void bq34z100_print_vars(void)
{
	uint8_t v8;
	uint16_t v16;
	int sts;
	RRC(BQ34Z100_CONTROL_STATUS, CONTROL_STATUS);
	RRC(BQ34Z100_DEVICE_TYPE, DEVICE_TYPE);
	RRC(BQ34Z100_FW_VERSION, FW_VERSION);
	RRC(BQ34Z100_HW_VERSION, HW_VERSION);
	RRC(BQ34Z100_RESET_DATA, RESET_DATA);
	RRC(BQ34Z100_PREV_MACWRITE, PREV_MACWRITE);
	RRC(BQ34Z100_CHEM_ID, CHEM_ID);
	RRC(BQ34Z100_DF_VERSION, DF_VERSION);

	RR8(BQ34Z100_STATE_OF_CHARGE, STATE_OF_CHARGE);
	RR8(BQ34Z100_MAX_ERROR, MAX_ERROR);
	RR8(BQ34Z100_GRID_NUMBER, GRID_NUMBER);
	RR8(BQ34Z100_LEARNED_STATUS, LEARNED_STATUS);

	RR16(BQ34Z100_REMAINING_CAPACITY, REMAINING_CAPACITY);
	RR16(BQ34Z100_FULL_CHARGE_CAPACITY, FULL_CHARGE_CAPACITY);
	RR16(BQ34Z100_VOLTAGE, VOLTAGE);
	RR16(BQ34Z100_AVERAGE_CURRENT, AVERAGE_CURRENT);
	RR16(BQ34Z100_TEMPERATURE, TEMPERATURE);
	RR16(BQ34Z100_FLAGS, FLAGS);
	RR16(BQ34Z100_CURRENT, CURRENT);
	RR16(BQ34Z100_FLAGSB, FLAGSB);
	RR16(BQ34Z100_AVERAGE_TIME_TO_EMPTY, AVERAGE_TIME_TO_EMPTY);
	RR16(BQ34Z100_AVERAGE_TIME_TO_FULL, AVERAGE_TIME_TO_FULL);
	RR16(BQ34Z100_PASSED_CHARGE, PASSED_CHARGE);
	RR16(BQ34Z100_DOD0_TIME, DOD0_TIME);
	RR16(BQ34Z100_AVAILABLE_ENERGY, AVAILABLE_ENERGY);
	RR16(BQ34Z100_AVERAGE_POWER, AVERAGE_POWER);
	RR16(BQ34Z100_SERIAL_NUMBER, SERIAL_NUMBER);
	RR16(BQ34Z100_INTERNAL_TEMP, INTERNAL_TEMP);
	RR16(BQ34Z100_CYCLE_COUNT, CYCLE_COUNT);
	RR16(BQ34Z100_STATE_OF_HEALTH, STATE_OF_HEALTH);
	RR16(BQ34Z100_CHARGE_VOLTAGE, CHARGE_VOLTAGE);
	RR16(BQ34Z100_CHARGE_CURRENT, CHARGE_CURRENT);
	RR16(BQ34Z100_PACK_CONFIGURATION, PACK_CONFIGURATION);
	RR16(BQ34Z100_DESIGN_CAPACITY, CFG_DESIGN_CAPACITY);
	RR16(BQ34Z100_DOD_AT_EOC, DOD_AT_EOC);
	RR16(BQ34Z100_Q_START, Q_START);
	RR16(BQ34Z100_TRUE_RC, TRUE_RC);
	RR16(BQ34Z100_TRUE_FCC, TRUE_FCC);
	RR16(BQ34Z100_STATE_TIME, STATE_TIME);
	RR16(BQ34Z100_Q_MAX_PASSED_Q, Q_MAX_PASSED_Q);
	RR16(BQ34Z100_DOD0, DOD0);
	RR16(BQ34Z100_Q_MAX_DOD0, Q_MAX_DOD0);
	RR16(BQ34Z100_Q_MAX_TIME, Q_MAX_TIME);
}

void bq34z100_print_flash(void)
{
	int sts = _unseal();
	platform_watchdog_reset();
	delay_ms(100);
	if(sts) return;

	uint8_t a[32];
	sts = _read_flash(SUBCLASS_CONFIG_DATA, 0, a);
	uart_print("data %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_CONFIG_REGS, 0, a);
	uart_print("reg %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_GG_IT_CFG, 0, a);
	uart_print("it0 %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_GG_IT_CFG, 1, a);
	uart_print("it1 %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_GG_IT_CFG, 2, a);
	uart_print("it2 %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_GG_CUR_THRS, 0, a);
	uart_print("c thrs %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_GG_STATE, 0, a);
	uart_print("state %d\n", sts);
	p_a_32(a);
	sts = _read_flash(SUBCLASS_CALIB_DATA, 0, a);
	uart_print("cal %d\n", sts);
	p_a_32(a);
}

// When the LFPrelax bit is enabled, the algorithm forces an OCV to be taken at FC. The voltage for (Lithium Ferrous phosphate) chemistry can
// 		relax back down to a flat region voltage, so enable this bit if battery is LFP.
// Try with the delay at  > 35 ms for reads, >100 ms for writes, > 250 ms for checksums.

// 1) Issue the Reset (41) command.
// 2) Issue the IT Enable (21) command.
// 3) Charge the pack until the FC bit is set.
// 4) Remove the charger and let the pack rest until the OCVTAKEN flag gets set.
// 5) Discharge the pack at a C/8 rate to the 3500mV and remove the load.
// 6) Let the pack rest until the OCVTAKEN flag gets set. OMax should update and Update Status should increment to 05.
// 7) Go back to Step 3) and continue though Step 6)
// I am using this method as the battery discharge/charge cycle takes quite a long time and I would like to verify the FC bit can be set
//		before discharging the battery fully.

// It looks like the FC bit may not have set, because the charge current was not present for two Current Taper Windows after reaching
//		the Taper Current. Can you send a discharge log and I can check a few other things.
/*
data 0
0e 10 00 00 00 01 00 00 03 84 64 03 e8 15 18 fe 70 10 68 10 68 10 04 0a 32 1e 00 0a 2d 37 01 0b
reg 0
41 d9 af 37 00 00 00 01 00 14 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
it0 0
01 00 01 f4 00 1e 00 3c 0e 10 00 0a 46 05 32 01 0f 01 f4 00 64 46 50 0a 0e d8 0e 99 01 90 00 64
it1 0
19 00 01 00 14 00 01 00 14 03 23 07 08 25 5a 32 0f 64 60 00 a0 0b b8 00 c8 28 01 f4 00 00 00 00
it2 0
00 00 00 00 00 00 43 80 04 00 00 0f 00 2a 04 0a 7d 00 00 01 0a fe 76 e7 54 00 28 03 e8 00 00 00
c thrs 0
00 3c 00 4b 00 28 00 3c 3c 01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
state 0
03 e8 00 00 00 10 68 fe d5 fb 95 00 02 00 14 03 e8 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
cal 0
7f 71 20 5c 94 08 98 c0 fa 32 00 00 00 00 13 88 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
*/

/*
*This table shows minimal and maximal voltages defining "flat" interval where open-circuit voltage readings for Qmax update will not be taken.	-1	-1	-1	-1	-1	NaN	NaN	NaN	NaN	NaN
*It is not necessary to make Qmax update every cycle (usualy one update in 20 cycles is sufficient) therefore it is not a matter of concern	-1	-1	-1	-1	-1	NaN	NaN	NaN	NaN	NaN
*if reading are not taken during some particular cycle. It is only necessary to assure that device is not operating under condition where it will	-1	-1	-1	-1	-1	NaN	NaN	NaN	NaN	NaN
*always be in the below defined region during either beginning or end of discharge.	-1	-1	-1	-1	-1	NaN	NaN	NaN	NaN	NaN
*State of charge (SOC) that corresponds to these voltages under no-load conditions is given as a guide. It will not exactly correspond to	-1	-1	-1	-1	-1	NaN	NaN	NaN	NaN	NaN

*Description	
                Chemical ID	
                    Vqdis_min	
                            Vqdis_max	
                                    SOC_min, %	
                                        SOC_max, %	
                                            Rhf,mOhm	
                                                Rhf_lo	
                                                    Rhf_hi	
                                                        Qmax	Ra0_charge
LiFePO4/carbon	400	3287	3354	36	91	NaN	NaN	NaN	2395	NaN
LiFePO4/carbon	401	3192	3339	9	95	NaN	NaN	NaN	2587	NaN
LiFePO4/carbon	402	3185	3332	8	95	NaN	NaN	NaN	3233	NaN
LiFePO4/carbon	403	3189	3339	6	95	NaN	NaN	NaN	0	    NaN
LiFePO4/carbon	404	3274	3351	34	93	NaN	NaN	NaN	1047	NaN
LiFePO4/carbon	405	3266	3337	30	94	NaN	NaN	NaN	1535	NaN
LiFePO4/carbon	406	3265	3326	27	95	NaN	NaN	NaN	1535	NaN
LiFePO4/carbon	407	3274	3337	25	96	NaN	NaN	NaN	1544	NaN
LiFePO4/carbon  408	3118	3290	5	41	NaN	NaN	NaN	2186	NaN
LiFePO4/carbon	409	3193	3329	12	92	NaN	NaN	NaN	1007	NaN
LiFePO4/carbon	410	3239	3330	34	97	NaN	NaN	NaN	10395	NaN
LiFePO4/carbon	411	3238	3337	20	95	NaN	NaN	NaN	3331	NaN
LiFePO4/carbon	412	3237	3331	22	95	NaN	NaN	NaN	13322	NaN
LiFePO4/carbon	413	3266	3335	21	90	NaN	NaN	NaN	1627	NaN
LiFePO4/carbon	414	3237	3334	26	94	NaN	NaN	NaN	10724	NaN
LiFePO4/carbon	415	3247	3331	24	94	NaN	NaN	NaN	9246	NaN
LiFePO4/carbon	416	3233	3333	24	97	NaN	NaN	NaN	6748	NaN
LiFePO4/carbon	417	3239	3331	26	95	NaN	NaN	NaN	3104	NaN
LiFePO4/carbon	418	3264	3340	24	95	NaN	NaN	NaN	5233	NaN
LiFePO4/carbon	419	3244	3338	20	95	NaN	NaN	NaN	1423	NaN
LiFePO4/carbon	420	3201	3337	13	94	NaN	NaN	NaN	2469	NaN
LiFePO4/carbon	421	3229	3338	18	96	NaN	NaN	NaN	73009	NaN
LiFePO4/carbon	422	3232	3332	19	94	NaN	NaN	NaN	52222	NaN
LiFePO4/carbon	423	3237	3331	20	96	NaN	NaN	NaN	3216	NaN
LiFePO4/carbon	424	3237	3336	23	95	NaN	NaN	NaN	3390	NaN
LiFePO4/carbon	425	3233	3336	20	98	NaN	NaN	NaN	13806	NaN
LiFePO4/carbon	426	3224	3337	17	95	NaN	NaN	NaN	1479	NaN
LiFePO4/carbon	427	3230	3339	20	95	NaN	NaN	NaN	1144	NaN
LiFePO4/carbon	428	3234	3338	18	95	NaN	NaN	NaN	1546	NaN
LiFePO4/carbon	429	3223	3339	19	95	NaN	NaN	NaN	1235	NaN
LiFePO4/carbon	430	3241	3342	22	95	NaN	NaN	NaN	1066	NaN
LiFePO4/carbon	431	3233	3340	19	96	NaN	NaN	NaN	21501	NaN
LiFePO4/carbon	432	3273	3328	38	94	NaN	NaN	NaN	12465	NaN
LiFePO4/carbon	433	3280	3331	40	95	NaN	NaN	NaN	8020	NaN
LiFePO4/carbon	434	3281	3333	39	96	2	0	0	131132	NaN
LiFePO4/carbon	435	3278	3332	40	95	2	-106	0	72341	NaN
LiFePO4/carbon	436	3272	3331	38	91	2	-182	0	49372	NaN
LiFePO4/carbon	437	3276	3332	36	94	1	-363	0	44054	NaN
LiFePO4/carbon	438	3271	3330	33	95	14	-130	-19	4028	NaN
LiFePO4/carbon	439	3279	3341	32	95	102	-98	-39	1392	NaN
LiFePO4/carbon	440	3279	3335	37	94	66	-40	-53	2612	NaN
LiFePO4/carbon	441	3256	3331	21	84	1	-182	0	49106	NaN
LiFePO4/carbon	442	3273	3329	29	96	-1	-572	-75	3401	NaN
LiFePO4/carbon	443	3275	3330	34	96	30	-123	-18	3415	NaN
LiFePO4/carbon	444	3278	3331	35	88	30	-123	-18	3415	NaN
LiFePO4/carbon	445	3274	3328	31	95	7	-35	0	17462	NaN
LiFePO4/carbon	446	3272	3332	28	92	5	-88	-58	11498	NaN
LiFePO4/carbon	447	3275	3332	33	95	67	-97	-8	1659	NaN
LiFePO4/carbon	448	3276	3331	41	95	2	-240	-182	19084	NaN
LiFePO4/carbon	449	3285	3332	44	92	5	-336	88	9427	NaN
LiFePO4/carbon	450	3276	3333	32	95	-1	NaN	NaN	3419	NaN
LiFePO4/carbon	451	3292	3337	36	97	28	-130	-19	3204	NaN
LiFePO4/carbon	452	3636	3636	50	50	14	-745	225	8452	NaN
LiFePO4/carbon	453	3278	3335	33	94	78	-124	-40	2460	NaN
LiFePO4/carbon	454	3272	3333	37	94	51	-105	-51	1294	NaN
LiFePO4/carbon	455	3739	3786	26	49	304	130	-143	2568	NaN
LiFePO4/carbon	456	3274	3338	31	95	NaN	NaN	NaN	21529	0
LiFePO4/carbon	457	3277	3330	34	96	8	-31	31	80523	50
LiFePO4/carbon	458	2331	2369	13	64	40	-64	-43	1330	3164
LiFePO4/carbon	459	3278	3336	32	95	3	-75	-288	25451	228
LiFePO4/carbon	460	3277	3338	31	94	15	-123	-58	5210	896
LiFePO4/carbon	461	3275	3338	29	94	19	-160	-62	5636	842
LiFePO4/carbon	462	3275	3329	38	95	11	-44	0	21014	164
LiFePO4/carbon	463	3278	3332	33	95	37	-105	-38	3335	987
LiFePO4/carbon	464	3275	3329	38	95	11	-63	0	21014	148
LiFePO4/carbon	465	3273	3333	35	94	15	-134	-18	2559	1589
LiFePO4/carbon	466	3270	3338	31	94	3	-363	-106	3236	1157
LiFePO4/carbon	467	3756	3818	26	50	1	-363	0	16120	0
LiFePO4/carbon	468	3721	3811	18	47	8	-299	-182	3302	0
LiFePO4/carbon	469	3723	3818	18	50	6	-316	-288	3293	33
LiFePO4/carbon  471	3277	3333	34	95	58	-203	-104	1261	4211
LiFePO4/carbon	474	3271	3330	30	95	NaN	NaN	NaN	3266	2365
LiFePO4/carbon	478	3263	3324	19	94	NaN	NaN	NaN	6613	-32312
*/