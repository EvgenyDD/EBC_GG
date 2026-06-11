#ifndef LTC6811_H__
#define LTC6811_H__

#include "ltc681x.h"

#define LTC6811_COUNT 2

#define LTC6811_ARG LTC6811_COUNT, bms.ic

typedef struct
{
	cell_asic ic[LTC6811_COUNT];
	uint16_t u_cell[24];			   // cell voltages, 0.1mV
	uint32_t u_bat_10mv;			   // total u_bat
	uint16_t u_ic_10mv[LTC6811_COUNT]; // total u of one IC
	int16_t t_10mC[LTC6811_COUNT];
	uint16_t va_mv[LTC6811_COUNT];
	uint16_t vd_mv[LTC6811_COUNT];

	uint32_t last_adc_cv_ms;
	uint32_t last_adc_par_ms;
	uint32_t err_cnt;
} bms_t;

enum
{
	LTC6811_STS_ERR_TO = -2,
	LTC6811_STS_ERR_PEC = -1,
	LTC6811_STS_CONV_FIN = 0,
	LTC6811_STS_NOP,
	LTC6811_STS_BUSY,
};

int ltc6811_init(void);

void ltc6811_parse_cv(bms_t *b);
void ltc6811_parse_par(bms_t *b);

void ltc6811_req_cv(void);
void ltc6811_req_par(void);
int ltc6811_apply_cfg(void);
int ltc6811_poll(uint32_t diff_ms);

extern bms_t bms;

#endif // LTC6811_H__