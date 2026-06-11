#include "ltc6811.h"
#include "ltc681x.h"
#include <stdlib.h>

#define ADC_TO_MS 300

#define ADC_MODE_ADCOPT true
#define ADC_MODE LTC681x_MD_422HZ_1KHZ

bms_t bms = {0};

static enum {
	ADC_CONV_NONE = 0,
	ADC_CONV_CV,
	ADC_CONV_PAR
} adc_conv = ADC_CONV_NONE;

static uint32_t adc_to_ms = 0;

int ltc6811_init(void)
{
	ltc681x_init_cfg(LTC6811_ARG);
	ltc681x_reset_crc_count(LTC6811_ARG);
	ltc681x_wakeup_sleep(LTC6811_COUNT);
	for(uint32_t i = 0; i < LTC6811_COUNT; i++)
	{
		ltc681x_set_cfgr_adcopt(i, bms.ic, ADC_MODE_ADCOPT);
		// ltc681x_set_cfgr_dcto(i, bms.ic, 2);// fail because DTEN is 0
	}
	return ltc6811_apply_cfg();
}

void ltc6811_parse_cv(bms_t *b)
{
	for(uint32_t i = 0; i < 12; i++)
	{
		b->u_cell[i] = b->ic[0].cells.c_codes[i];
		b->u_cell[12 + i] = b->ic[1].cells.c_codes[i];
	}
}

void ltc6811_parse_par(bms_t *b)
{
	for(int i = 0; i < LTC6811_COUNT; i++)
	{
		b->u_ic_10mv[i] = b->ic[i].stat.stat_codes[LTC681x_STAT_CH_SOC - 1] / 5;
		b->t_10mC[i] = (int16_t)((int32_t)b->ic[i].stat.stat_codes[LTC681x_STAT_CH_ITEMP - 1] * 100 / 75 - 27300);
		b->va_mv[i] = b->ic[i].stat.stat_codes[LTC681x_STAT_CH_VREGA - 1] / 10;
		b->vd_mv[i] = b->ic[i].stat.stat_codes[LTC681x_STAT_CH_VREGD - 1] / 10;
	}
	b->u_bat_10mv = b->u_ic_10mv[0] + b->u_ic_10mv[1];
}

void ltc6811_req_cv(void)
{
	if(adc_conv) return;
	adc_conv = ADC_CONV_CV;
	ltc681x_wakeup_idle(LTC6811_COUNT);
	ltc681x_adcvsc(ADC_MODE, LTC681x_DCP_ENABLED);
	adc_to_ms = 0;
}

void ltc6811_req_par(void)
{
	if(adc_conv) return;
	adc_conv = ADC_CONV_PAR;
	ltc681x_wakeup_idle(LTC6811_COUNT);
	ltc681x_adstatd(ADC_MODE, LTC681x_STAT_CH_ALL);
	adc_to_ms = 0;
}

int ltc6811_poll(uint32_t diff_ms)
{
	int error = 0;
	if(adc_conv)
	{
		adc_to_ms += diff_ms;
		uint8_t adc_sts = ltc681x_pladc();
		if(adc_sts > 0)
		{
			if(adc_conv == ADC_CONV_CV)
			{
				bms.last_adc_cv_ms = adc_to_ms;
				ltc681x_wakeup_idle(LTC6811_COUNT);
				error = ltc681x_rdcv(0, LTC6811_ARG);
				ltc681x_wakeup_idle(LTC6811_COUNT);
				error += ltc681x_rdstat(0, LTC6811_ARG);
				if(error == 0) ltc6811_parse_cv(&bms);
			}
			else if(adc_conv == ADC_CONV_PAR)
			{
				bms.last_adc_par_ms = adc_to_ms;
				ltc681x_wakeup_idle(LTC6811_COUNT);
				error = ltc681x_rdstat(0, LTC6811_ARG);
				if(error == 0) ltc6811_parse_par(&bms);
			}
			adc_conv = ADC_CONV_NONE;
			bms.err_cnt += (uint32_t)abs(error);
			return error ? LTC6811_STS_ERR_PEC : LTC6811_STS_CONV_FIN;
		}
		else
		{
			if(adc_to_ms >= ADC_TO_MS)
			{
				bms.err_cnt += 20;
				adc_conv = ADC_CONV_NONE;
				return LTC6811_STS_ERR_TO;
			}
			return LTC6811_STS_BUSY;
		}
	}
	return LTC6811_STS_NOP;
}

int ltc6811_apply_cfg(void)
{
	for(uint32_t i = 0; i < 100; i++)
	{
		ltc681x_wakeup_idle(LTC6811_COUNT);
		ltc681x_wrcfg(LTC6811_ARG);
		ltc681x_wakeup_idle(LTC6811_COUNT);
		int sts = ltc681x_rdcfg(LTC6811_ARG);
		if(sts) continue;
		bool c = false;
		for(uint32_t j = 0; j < LTC6811_COUNT; j++)
		{
			if(bms.ic[j].config.tx_data[4] != bms.ic[j].config.rx_data[4]) c = true;
			if(bms.ic[j].config.tx_data[5] != bms.ic[j].config.rx_data[5]) c = true;
		}
		if(c) continue;
		return (int)i;
	}
	return -1;
}

#if 0
void ltc6811_read_data(uint32_t diff_ms)
{
	static uint32_t v = 0;
	v += diff_ms;
	if(v > 100)
	{
		v = 0;
		static uint32_t total = 0;
		ltc681x_wakeup_idle(LTC6811_COUNT);
		// ltc681x_adcv(LTC681x_MD_7KHZ_3KHZ, LTC681x_DCP_ENABLED, LTC681x_CELL_CH_ALL);
		// ltc681x_adcvax(LTC681x_MD_26HZ_2KHZ /*MD_7KHZ_3KHZ*/, LTC681x_DCP_ENABLED);
		// ltc681x_adcvax(LTC681x_MD_7KHZ_3KHZ, LTC681x_DCP_ENABLED);
		ltc681x_adcvsc(LTC681x_MD_7KHZ_3KHZ, LTC681x_DCP_ENABLED);
		uint32_t c = ltc681x_pollAdc();

		// uart_print("C %ld\n\n", c);
		// return;

		int retry = 0, error;
		for(retry = 0; retry < 5; retry++)
		{
			ltc681x_wakeup_idle(LTC6811_COUNT);
			error = ltc681x_rdcv(0, LTC6811_ARG);
			ltc681x_wakeup_idle(LTC6811_COUNT);
			error += ltc681x_rdstat(0, LTC6811_ARG);
			if(error != 0)
			{
				uart_print("A PEC error was detected while reading LTC6811 cell uage register +\n\n");
			}
			else
				break;
		}
		// uart_print("C %ld %d\n", c, retry);
		if(error) return;

		ltc6811_parse_cv(&bms);
		ltc6811_parse_par(&bms);

		static uint32_t r = 0;
		if(++r > 8)
		{
			r = 0;
			uart_print("C %ld ", c);
			for(uint8_t j = 0; j < 24; j++)
			{
				uart_print("%d ", bms.u_cell[j]);
				if(j && (j % 4) == 3) uart_print("# ");
			}
			uart_print("| %d %d => %d | %d %d | %d %d || %d %d\n", bms.u_ic_10mv[0], bms.u_ic_10mv[1], bms.u_bat_10mv,
					   bms.t_10mC[0], bms.t_10mC[1], bms.va_mv[0], bms.va_mv[1], bms.vd_mv[0], bms.vd_mv[1]);

			static uint32_t y = 0;
			if(++y >= 5)
			{
				y = 0;
				ltc681x_clrstat();
				ltc681x_adstatd(LTC681x_MD_7KHZ_3KHZ, LTC681x_STAT_CH_ALL);
				ltc681x_pollAdc();
				// ltc681x_wakeup_idle(LTC6811_COUNT);
				// ltc681x_rdstat(0, LTC6811_ARG);
				// ltc6811_parse_aux(&bms);
			}

			if(0)
			{
				static bool disch_set = false;
				if(disch_set == false)
				{
					disch_set = true;
					uart_print("====== set discharge ======\n");

					// ltc681x_wakeup_sleep(LTC6811_COUNT);
					uint8_t ic = 1;
					ltc681x_set_discharge(0, true, ic, bms.ic);
					ltc681x_set_pwm(7, 0, ic, bms.ic);

					ltc681x_wrcfg(LTC6811_ARG);
					// ltc681x_wakeup_idle(LTC6811_COUNT);
					int error0 = ltc681x_rdcfg(LTC6811_ARG);

					uart_print("sts: %d\n", error0);
				}
			}

			static bool test_set0 = true;
			if(test_set0 == false)
			{
				test_set0 = true;
				ltc681x_get_openwire_pu_pd(LTC6811_ARG);
				for(uint32_t icc = 0; icc < LTC6811_COUNT; icc++)
				{
					for(uint32_t icc2 = 0; icc2 < 12; icc2++)
						uart_print("%d - %d\n", bms.ic[icc].adc_pd[icc2], bms.ic[icc].adc_pu[icc2]);
				}
			}

			// static uint32_t vx = 0;
			// vx++;
			// ltc681x_set_discharge(0, vx & 1, 0, bms_ic);
			// ltc681x_wrcfg(LTC6811_ARG);
		}
	}
}
#endif