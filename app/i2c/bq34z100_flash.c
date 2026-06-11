#include "bq34z100.h"
#include "i2c_common.h"
#include "platform.h"
#include "uart_common.h"
#include <stddef.h>
#include <string.h>

#define CFG_MF_DATE 11715
#define CFG_DESIGN_CAPACITY 10400 // mAh
#define CFG_DESIGN_ENERGY 17160	  // in mWh, /2

#define BQ34Z100_SEALED_TO_UNSEALED_KEY 0x36720414 // default key

#define SUBCLASS_CONFIG_DATA 0x30
#define SUBCLASS_CONFIG_REGS 0x40
#define SUBCLASS_GG_IT_CFG 0x50
#define SUBCLASS_GG_CUR_THRS 0x51
#define SUBCLASS_GG_STATE 0x52
#define SUBCLASS_CALIB_DATA 0x68

#define p_a_32(a)                    \
	for(uint32_t i = 0; i < 32; i++) \
		uart_print("%02x ", a[i]);   \
	uart_print("\n");

static uint8_t block_config_data[] = {
	0x0e,
	0x10,											//
	U16_MSB(CFG_MF_DATE),							// Manufacture Date; Day + Mo*32 + (Yr - 1980) * 256
	U16_MSB(1),										// Serial Number; default: 1
	U16_MSB(0),										// Cycle Count; default: 0
	U16_MSB((uint16_t)(0.9 * CFG_DESIGN_CAPACITY)), // CC Threshold; mAh; default: 900
	100,											// Max Error Limit; %; default: 100
	U16_MSB(CFG_DESIGN_CAPACITY),					// Design Capacity; mAh; default: 1000
	U16_MSB(CFG_DESIGN_ENERGY),						// Design Energy; mWh; default: 5400
	0xFE,
	0x70,		   // SOH Load I; mA; default: -400 (xFE70)
	U16_MSB(3650), // Cell Charge Voltage T1-T2; mV; default: 4200
	U16_MSB(3600), // Cell Charge Voltage T2-T3; mV; default: 4200
	U16_MSB(3500), // Cell Charge Voltage T3-T4; mV; default: 4100
	10,			   // Charge Current T1-T2; %; default: 10
	50,			   // Charge Current T2-T3; %; default: 50
	30,			   // Charge Current T3-T4; %; default: 30
	0,			   // JEITA T1; C; default: 0
	10,			   // JEITA T2; C; default: 10
	45,			   // JEITA T3; C; default: 45
	55,			   // JEITA T4; C; default: 55
	2,			   // Design Energy Scale
	0x0B,		   // Device Name start; default: 0xb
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
	U16_MSB(43800),			// Voltage Divider; default: 5000, 87.6V/2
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