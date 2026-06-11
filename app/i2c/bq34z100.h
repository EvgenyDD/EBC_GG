#ifndef BQ34Z100_H__
#define BQ34Z100_H__

#include <stdint.h>

#define BQ34Z100_ADDR 0xAA

// standard
#define BQ34Z100_CONTROL 0x00
#define BQ34Z100_STATE_OF_CHARGE 0x02 // uint8_t
#define BQ34Z100_MAX_ERROR 0x03		  // uint8_t
#define BQ34Z100_REMAINING_CAPACITY 0x04
#define BQ34Z100_FULL_CHARGE_CAPACITY 0x06
#define BQ34Z100_VOLTAGE 0x08
#define BQ34Z100_AVERAGE_CURRENT 0x0A
#define BQ34Z100_TEMPERATURE 0x0C
#define BQ34Z100_FLAGS 0x0E
#define BQ34Z100_CURRENT 0x10
#define BQ34Z100_FLAGSB 0x12

// extended
#define BQ34Z100_AVERAGE_TIME_TO_EMPTY 0x18
#define BQ34Z100_AVERAGE_TIME_TO_FULL 0x1A
#define BQ34Z100_PASSED_CHARGE 0x1C
#define BQ34Z100_DOD0_TIME 0x1E
#define BQ34Z100_AVAILABLE_ENERGY 0x24
#define BQ34Z100_AVERAGE_POWER 0x26
#define BQ34Z100_SERIAL_NUMBER 0x28
#define BQ34Z100_INTERNAL_TEMP 0x2A
#define BQ34Z100_CYCLE_COUNT 0x2C
#define BQ34Z100_STATE_OF_HEALTH 0x2E
#define BQ34Z100_CHARGE_VOLTAGE 0x30
#define BQ34Z100_CHARGE_CURRENT 0x32
#define BQ34Z100_PACK_CONFIGURATION 0x3A
#define BQ34Z100_DESIGN_CAPACITY 0x3C
#define BQ34Z100_DATA_FLASH_CLASS 0x3E
#define BQ34Z100_DATA_FLASH_BLOCK 0x3F
#define BQ34Z100_BLOCK_DATA 0x40
#define BQ34Z100_BLOCK_DATA_CHECKSUM 0x60
#define BQ34Z100_BLOCK_DATA_CONTROL 0x61
#define BQ34Z100_LEARNED_STATUS 0x63 // uint8_t
#define BQ34Z100_DOD_AT_EOC 0x64
#define BQ34Z100_Q_START 0x66
#define BQ34Z100_TRUE_RC 0x68
#define BQ34Z100_TRUE_FCC 0x6A
#define BQ34Z100_STATE_TIME 0x6C
#define BQ34Z100_Q_MAX_PASSED_Q 0x6E
#define BQ34Z100_DOD0 0x70
#define BQ34Z100_Q_MAX_DOD0 0x72
#define BQ34Z100_Q_MAX_TIME 0x74

// get commands
#define BQ34Z100_CONTROL_STATUS 0x00
#define BQ34Z100_DEVICE_TYPE 0x01
#define BQ34Z100_RESET_DATA 0x05
#define BQ34Z100_PREV_MACWRITE 0x07
#define BQ34Z100_CHEM_ID 0x08
#define BQ34Z100_DF_VERSION 0x0C

// set commands
#define BQ34Z100_BOARD_OFFSET 0x09
#define BQ34Z100_CC_OFFSET 0x0A
#define BQ34Z100_CC_OFFSET_SLAVE 0x0B
#define BQ34Z100_SET_FULLSLEEP 0x10
#define BQ34Z100_STATIC_CHEM_CHKSUM 0x17
#define BQ34Z100_SEALED 0x20
#define BQ34Z100_IT_ENABLE 0x21
#define BQ34Z100_CAL_ENABLE 0x2D
#define BQ34Z100_CONTROL_RESET 0x41
#define BQ34Z100_EXIT_CAL 0x80
#define BQ34Z100_ENTER_CAL 0x81
#define BQ34Z100_OFFSET_CAL 0x82

#define UPPER_BYTE(X) ((X) >> 8)
#define LOWER_BYTE(X) ((X) & 0xFF)
#define U16_MSB(x) UPPER_BYTE(x), LOWER_BYTE(x)
#define U16_LSB(x) LOWER_BYTE(x), UPPER_BYTE(x)

typedef struct
{
	uint16_t ctrl_sts;
	uint16_t flags, flags_b;
	uint8_t soc; // state of charge
	uint8_t max_err;
	uint8_t learn_sts;
	uint16_t rc;	   // remain capacity
	uint16_t rc_true;  // remain capacity
	uint16_t fcc;	   // full charge capacity
	uint16_t fcc_true; // full charge capacity
	uint16_t volt;	   // mV
	int16_t cur;
	int16_t cur_avg;
	uint16_t dod0, dod0_time;
	uint16_t temp;
	uint16_t temp_int;
	uint16_t q_start;
	uint16_t time;

	uint16_t chrg_volt;
	uint16_t chrg_cur;

	uint16_t avg_time_empty;
	uint16_t avg_time_full;
	uint16_t passed_chrg;
	uint16_t energy_avail;
	uint16_t avg_pwr;
	uint16_t cycle;
	uint16_t soh;
	uint16_t pack_cfg;
	uint16_t desg_cap;
	uint16_t dod_eoc;
	uint16_t qmax_passed_q;
	uint16_t qmax_dod0;
	uint16_t qmax_time;

	uint16_t err_rate;
} gg_t;

int bq34z100_get_ctrl(uint16_t subcommand, uint16_t *val);
int bq34z100_get_u8(uint8_t command, uint8_t *v);
int bq34z100_get_u16(uint8_t command, uint16_t *val);
int bq34z100_get_i16(uint8_t command, int16_t *val);
int bq34z100_set(uint16_t subcommand);
int bq34z100_flash(void);

void bq34z100_print_vars(void);
void bq34z100_print_flash(void);

void bq34z100_print_vars0(void);
void bq34z100_poll(uint32_t diff_ms);

extern gg_t gg;

#endif // BQ34Z100_H__