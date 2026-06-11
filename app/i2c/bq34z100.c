#include "bq34z100.h"
#include "i2c_common.h"
#include "platform.h"
#include "uart_common.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

gg_t gg = {0};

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
int bq34z100_get_i16(uint8_t command, int16_t *val)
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

static inline uint8_t i16_lo(int16_t v) { return (uint8_t)(v & 0xFF); }
static inline uint8_t i16_hi(int16_t v) { return (uint8_t)((v >> 8) & 0xFF); }

#define I16_LO(v) i16_lo((int16_t)(v))
#define I16_HI(v) i16_hi((int16_t)(v))

void bq34z100_print_vars(void)
{
	uint8_t v8;
	uint16_t v16;
	int sts;
	RRC(BQ34Z100_CONTROL_STATUS, CONTROL_STATUS);
	// RRC(BQ34Z100_DEVICE_TYPE, DEVICE_TYPE);
	// RRC(BQ34Z100_PREV_MACWRITE, PREV_MACWRITE);
	RRC(BQ34Z100_CHEM_ID, CHEM_ID);
	// RRC(BQ34Z100_DF_VERSION, DF_VERSION);

	RR8(BQ34Z100_STATE_OF_CHARGE, STATE_OF_CHARGE);
	RR8(BQ34Z100_MAX_ERROR, MAX_ERROR);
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

void bq34z100_print_vars0(void)
{
	uart_print("Sts x%x Flg x%x x%x Pack x%x\n", gg.ctrl_sts, gg.flags, gg.flags_b, gg.pack_cfg);
	uart_print("Time %d Temp %d int %d\n", gg.time, gg.temp, gg.temp_int);
	uart_print("V %d / %d I %d Avg %d\n", gg.volt / 12, gg.volt, gg.cur, gg.cur_avg);
	uart_print("SOC %d SOH %d Err max %d Learn sts %d Cycle %d\n", gg.soc, gg.soh, gg.max_err, gg.learn_sts, gg.cycle);
	uart_print("FCC %d / %d RC %d / %d\n", gg.fcc, gg.fcc_true, gg.rc, gg.rc_true);
	uart_print("Time empty %d full %d\n", gg.avg_time_empty, gg.avg_time_full);
	uart_print("DOD0: %d time %d eoc %d\n", gg.dod0, gg.dod0_time, gg.dod_eoc);
	uart_print("Q: start %d max pass q %d max dod %d max time %d\n", gg.q_start, gg.qmax_passed_q, gg.qmax_dod0, gg.qmax_time);
	uart_print("Pass chrg %d avail Nrg %d avg PWR %d\n", gg.passed_chrg, gg.energy_avail, gg.avg_pwr);

	uart_print("Chrg V %d I %d Des Cap %d\n", gg.chrg_volt, gg.chrg_cur, gg.desg_cap);
	uart_print("Comm err: %d\n", gg.err_rate);
}

void bq34z100_poll(uint32_t diff_ms)
{
	static uint32_t cnt = 0, cnt_slow = 0;
	cnt += diff_ms;
	cnt_slow += diff_ms;
	if(cnt > 250)
	{
		cnt = 0;
		gg.err_rate += abs(bq34z100_get_ctrl(BQ34Z100_CONTROL_STATUS, &gg.ctrl_sts));

		gg.err_rate += abs(bq34z100_get_u8(BQ34Z100_STATE_OF_CHARGE, &gg.soc));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_VOLTAGE, &gg.volt));
		gg.err_rate += abs(bq34z100_get_i16(BQ34Z100_CURRENT, &gg.cur));

		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_REMAINING_CAPACITY, &gg.rc));

		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_TEMPERATURE, &gg.temp));
	}

	if(cnt_slow > 10000)
	{
		cnt_slow = 0;
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_INTERNAL_TEMP, &gg.temp_int));

		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_FLAGS, &gg.flags));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_FLAGSB, &gg.flags_b));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_STATE_TIME, &gg.time));

		gg.err_rate += abs(bq34z100_get_u8(BQ34Z100_MAX_ERROR, &gg.max_err));
		gg.err_rate += abs(bq34z100_get_u8(BQ34Z100_LEARNED_STATUS, &gg.learn_sts));

		gg.err_rate += abs(bq34z100_get_i16(BQ34Z100_AVERAGE_CURRENT, &gg.cur_avg));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_FULL_CHARGE_CAPACITY, &gg.fcc));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_TRUE_RC, &gg.rc_true));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_TRUE_FCC, &gg.fcc_true));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_DOD0, &gg.dod0));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_DOD0_TIME, &gg.dod0_time));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_Q_START, &gg.q_start));

		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_CHARGE_VOLTAGE, &gg.chrg_volt));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_CHARGE_CURRENT, &gg.chrg_cur));

		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_AVERAGE_TIME_TO_EMPTY, &gg.avg_time_empty));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_AVERAGE_TIME_TO_FULL, &gg.avg_time_full));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_PASSED_CHARGE, &gg.passed_chrg));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_AVAILABLE_ENERGY, &gg.energy_avail));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_AVERAGE_POWER, &gg.avg_pwr));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_CYCLE_COUNT, &gg.cycle));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_STATE_OF_HEALTH, &gg.soh));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_PACK_CONFIGURATION, &gg.pack_cfg));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_DESIGN_CAPACITY, &gg.desg_cap));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_DOD_AT_EOC, &gg.dod_eoc));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_Q_MAX_PASSED_Q, &gg.qmax_passed_q));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_Q_MAX_DOD0, &gg.qmax_dod0));
		gg.err_rate += abs(bq34z100_get_u16(BQ34Z100_Q_MAX_TIME, &gg.qmax_time));
	}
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
