#include "CANopen.h"
#include "CO_driver_app.h"
#include "CO_driver_storage.h"
#include "OD.h"
#include "adc.h"
#include "bq34z100.h"
#include "can_driver.h"
#include "config_system.h"
#include "console.h"
#include "crc.h"
#include "debounce.h"
#include "flasher_sdo.h"
#include "fw_header.h"
#include "i2c_common.h"
#include "led_drv.h"
#include "lss_cb.h"
#include "ltc6811.h"
#include "platform.h"
#include "prof.h"
#include "ret_mem.h"
#include "spi_common.h"
#include "uart_common.h"

#define SYSTICK_IN_US (64000000 / 1000000)
#define SYSTICK_IN_MS (64000000 / 1000)

#define NMT_CONTROL                  \
	(CO_NMT_STARTUP_TO_OPERATIONAL | \
	 CO_NMT_ERR_ON_ERR_REG |         \
	 CO_NMT_ERR_ON_BUSOFF_HB |       \
	 CO_ERR_REG_GENERIC_ERR |        \
	 CO_ERR_REG_COMMUNICATION)

bool g_stay_in_boot = false;
uint32_t g_uid[3];
CO_t *CO = NULL;
uint32_t system_time_ms = 0;

uint8_t g_active_can_node_id = DEVICE_CAN_ID;		/* Copied from CO_pending_can_node_id in the communication reset section */
static uint8_t pending_can_node_id = DEVICE_CAN_ID; /* read from dip switches or nonvolatile memory, configurable by LSS slave */
static uint16_t pending_can_baud = 500;				/* read from dip switches or nonvolatile memory, configurable by LSS slave */

// CO_errorReport(CO->em, 0x05, CO_EMC_DEVICE_SPECIFIC, 0);
static int32_t prev_systick = 0;

static debounce_t btn;

config_entry_t g_device_config[] = {
	{"can_id", sizeof(pending_can_node_id), 0, &pending_can_node_id},
	{"can_baud", sizeof(pending_can_baud), 0, &pending_can_baud},
	{"hb_prod_ms", sizeof(OD_PERSIST_COMM.x1017_producerHeartbeatTime), 0, &OD_PERSIST_COMM.x1017_producerHeartbeatTime},
};
const uint32_t g_device_config_count = sizeof(g_device_config) / sizeof(g_device_config[0]);

void delay_us(volatile uint32_t delay_us)
{
	volatile uint32_t start = 0;
	int32_t mark_prev = 0;
	prof_mark(&mark_prev);
	const uint32_t time_limit = delay_us * SYSTICK_IN_US;
	for(;;)
	{
		start += (uint32_t)prof_mark(&mark_prev);
		if(start >= time_limit) return;
	}
}

void delay_ms(volatile uint32_t delay_ms)
{
	volatile uint32_t start = 0;
	int32_t mark_prev = 0;
	prof_mark(&mark_prev);
	const uint32_t time_limit = delay_ms * SYSTICK_IN_MS;
	for(;;)
	{
		start += (uint32_t)prof_mark(&mark_prev);
		if(start >= time_limit) return;
	}
}

void main(void)
{
	RCC->CR |= (uint32_t)0x00000001;

	/* Enable Prefetch Buffer */
	FLASH->ACR |= FLASH_ACR_PRFTBE;

	/* Flash 2 wait state */
	FLASH->ACR &= (uint32_t)((uint32_t)~FLASH_ACR_LATENCY);
	FLASH->ACR |= (uint32_t)FLASH_ACR_LATENCY_2;

	/* HCLK = SYSCLK */
	RCC->CFGR |= (uint32_t)RCC_CFGR_HPRE_DIV1;

	/* PCLK2 = HCLK */
	RCC->CFGR |= (uint32_t)RCC_CFGR_PPRE2_DIV1;

	/* PCLK1 = HCLK */
	RCC->CFGR |= (uint32_t)RCC_CFGR_PPRE1_DIV2;

	/*  PLL configuration: PLLCLK = HSI/2 * 16 = 64 MHz */
	RCC->CFGR &= (uint32_t)((uint32_t)~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLXTPRE | RCC_CFGR_PLLMULL));
	RCC->CFGR |= (uint32_t)(RCC_CFGR_PLLSRC_HSI_Div2 | RCC_CFGR_PLLMULL16);

	/* Enable PLL */
	RCC->CR |= RCC_CR_PLLON;

	/* Wait till PLL is ready */
	while((RCC->CR & RCC_CR_PLLRDY) == 0)
	{
	}

	/* Select PLL as system clock source */
	RCC->CFGR &= (uint32_t)((uint32_t)~(RCC_CFGR_SW));
	RCC->CFGR |= (uint32_t)RCC_CFGR_SW_PLL;

	/* Wait till PLL is used as system clock source */
	while((RCC->CFGR & (uint32_t)RCC_CFGR_SWS) != (uint32_t)0x08)
	{
	}

	RCC->AHBENR |= RCC_AHBENR_CRCEN;

	platform_get_uid(g_uid);

	prof_init();
	platform_watchdog_init();

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOD, ENABLE);

	GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);

	GPIO_InitTypeDef GPIO_InitStruct = {0};
	GPIO_InitStruct.GPIO_Pin = GPIO_Pin_3 | GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7; // LED
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStruct);
	GPIOA->BSRR = (1 << 4) | (1 << 5) | (1 << 6) | (1 << 7); // led dflt

	GPIO_InitStruct.GPIO_Pin = GPIO_Pin_12; // EN_PWR
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &GPIO_InitStruct);

	platform_pwr_on();

	GPIO_InitStruct.GPIO_Pin = GPIO_Pin_13; // button
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &GPIO_InitStruct);

	debounce_init(&btn, 1500);

	fw_header_check_all();

	ret_mem_init();
	ret_mem_set_rst_cause_app(platform_handle_reset_cause());
	ret_mem_set_load_src(LOAD_SRC_APP); // let preboot know it was booted from bootloader

	spi_common_init();
	adc_init();
	i2c_common_init();

	can_drv_init(CAN1);

	CO = CO_new(NULL, (uint32_t[]){0});
	CO_driver_storage_init(OD_ENTRY_H1010_storeParameters, OD_ENTRY_H1011_restoreDefaultParameters);
	co_od_init_headers();
	flasher_sdo_init();

	OD_PERSIST_COMM.x1016_consumerHeartbeatTime[0] = (1 /* master ID */ << 16) | 5000;

	uart_common_init();

	ltc6811_init();

	for(;;)
	{
		LSS_cb_obj_t lss_obj = {.lss_br_set_delay_counter = 0, .co = CO};
		CO->CANmodule->CANptr = CAN1;
		CO_NMT_reset_cmd_t reset = CO_RESET_NOT;

		while(reset != CO_RESET_APP)
		{
			CO->CANmodule->CANnormal = false;

			CO_CANsetConfigurationMode(CO->CANmodule->CANptr);
			CO_CANmodule_disable(CO->CANmodule);
			if(CO_CANinit(CO, CO->CANmodule->CANptr, pending_can_baud) != CO_ERROR_NO) return;

			CO_LSS_address_t lssAddress = {.identity = {.vendorID = OD_PERSIST_COMM.x1018_identity.serialNumber,
														.productCode = OD_PERSIST_COMM.x1018_identity.UID0,
														.revisionNumber = OD_PERSIST_COMM.x1018_identity.UID1,
														.serialNumber = OD_PERSIST_COMM.x1018_identity.UID2}};

			if(CO_LSSinit(CO, &lssAddress, &pending_can_node_id, &pending_can_baud) != CO_ERROR_NO) return;
			lss_cb_init(&lss_obj);

			g_active_can_node_id = pending_can_node_id;
			uint32_t errInfo = 0;
			CO_ReturnError_t err = CO_CANopenInit(CO,		   /* CANopen object */
												  NULL,		   /* alternate NMT */
												  NULL,		   /* alternate em */
												  OD,		   /* Object dictionary */
												  NULL,		   /* Optional OD_statusBits */
												  NMT_CONTROL, /* CO_NMT_control_t */
												  500,		   /* firstHBTime_ms */
												  1000,		   /* SDOserverTimeoutTime_ms */
												  500,		   /* SDOclientTimeoutTime_ms */
												  false,	   /* SDOclientBlockTransfer */
												  g_active_can_node_id,
												  &errInfo);

			CO->em->errorStatusBits = OD_RAM.x2000_errorBits;
			if(err != CO_ERROR_NO && err != CO_ERROR_NODE_ID_UNCONFIGURED_LSS) return;

			err = CO_CANopenInitPDO(CO, CO->em, OD, g_active_can_node_id, &errInfo);
			if(err != CO_ERROR_NO && err != CO_ERROR_NODE_ID_UNCONFIGURED_LSS) return;

			CO->TIME->t = &CO->term;
			co_term_init(&CO->term, CO->CANmodule);

			CO_CANsetNormalMode(CO->CANmodule);
			CO_driver_storage_error_report(CO->em);

			reset = CO_RESET_NOT;

			prof_mark(&prev_systick);

			while(reset == CO_RESET_NOT)
			{
				// time diff
				uint32_t time_diff_systick = (uint32_t)prof_mark(&prev_systick);

				static uint32_t remain_systick_us_prev = 0, remain_systick_ms_prev = 0;
				uint32_t diff_us = (time_diff_systick + remain_systick_us_prev) / (SYSTICK_IN_US);
				remain_systick_us_prev = (time_diff_systick + remain_systick_us_prev) % SYSTICK_IN_US;

				uint32_t diff_ms = (time_diff_systick + remain_systick_ms_prev) / (SYSTICK_IN_MS);
				remain_systick_ms_prev = (time_diff_systick + remain_systick_ms_prev) % SYSTICK_IN_MS;

				system_time_ms += diff_ms;
				platform_watchdog_reset();

				if(led_startup_sample())
				{
					static bool start = true;
					if(start) led_drv_set_led(LED_0, LED_MODE_STROB_1HZ);
					start = false;
				}

				debounce_update(&btn, GPIOB->IDR & (1 << 13), diff_ms);

				static uint32_t last_msg_counter = 0;
				static uint32_t disp_cntr = 0, off_cntr = 0;
				static bool was_long_press = false;
				if(btn.state == BTN_PRESS_SHOT) // 9
				{
					last_msg_counter = 0;
					disp_cntr = 2000;
					for(uint32_t i = 0; i < LED_COUNT; i++)
						led_drv_set_led(i, LED_MODE_FLASH_10HZ);
				}
				else if(btn.state == BTN_PRESS_LONG_SHOT) // 10
				{
					last_msg_counter = 0;
					was_long_press = true;
					for(uint32_t i = 0; i < LED_COUNT; i++)
						led_drv_set_led(i, LED_MODE_ON);
				}
				else if(btn.state == BTN_UNPRESS_SHOT) // 4
				{
					if(was_long_press)
					{
						was_long_press = false;
						off_cntr = 500;
					}
				}

				if(off_cntr)
				{
					off_cntr = off_cntr >= diff_ms ? off_cntr - diff_ms : 0;
					if(!off_cntr) platform_pwr_off();
				}

				if(disp_cntr)
				{
					disp_cntr = disp_cntr >= diff_ms ? disp_cntr - diff_ms : 0;
					if(!disp_cntr && !was_long_press)
					{
						for(uint32_t i = LED_1; i < LED_COUNT; i++)
							led_drv_set_led(i, LED_MODE_OFF);
						led_drv_set_led(LED_0, LED_MODE_STROB_1HZ);
					}
				}

				if(can_drv_is_rx_pending(CO->CANmodule->CANptr)) last_msg_counter = 0; // before CO_CANinterrupt!
				CO_CANinterrupt(CO->CANmodule);
				reset = CO_process(CO, false, diff_us, NULL);
				lss_cb_poll(&lss_obj, diff_us);
				co_term_poll(&CO->term);

				adc_track();
				led_drv_poll(diff_ms);
				last_msg_counter += diff_ms;
				if(last_msg_counter > 25000)
				{
					for(uint32_t i = 0; i < LED_COUNT; i++)
						led_drv_set_led(i, LED_MODE_SFLASH_2_5HZ);
				}
				if(last_msg_counter > 30000) platform_pwr_off(); // turn off if bus off

				static uint32_t adc_req = 0, adc_cntr = 0;
				int sts = ltc6811_poll(diff_ms);
				if(sts == LTC6811_STS_NOP)
				{
					adc_cntr += diff_ms;
					if(adc_cntr >= 100)
					{
						adc_cntr = 0;
						if((++adc_req % 5) == 0)
							ltc6811_req_par();
						else
							ltc6811_req_cv();
					}
				}
				else if(sts < 0)
				{
					uart_print("bms error %d %ld\n", sts, bms.err_cnt);
				}

#if 0
						{
							if(p >= 200)
							{
								p = 0;
								static uint32_t vx = 0;
								vx++;
								ltc681x_set_discharge(0, vx & 2, 0, bms.ic);
								ltc681x_set_discharge(1, vx & 2, 0, bms.ic);
								ltc681x_set_discharge(8, vx & 2, 0, bms.ic);
								ltc681x_set_discharge(9, vx & 2, 0, bms.ic);
								ltc681x_set_discharge(11, vx & 2, 0, bms.ic);

								ltc681x_set_discharge(0, vx & 1, 1, bms.ic);
								ltc681x_set_discharge(1, vx & 1, 1, bms.ic);
								ltc681x_set_discharge(8, vx & 1, 1, bms.ic);
								ltc681x_set_discharge(9, vx & 1, 1, bms.ic);
								ltc681x_set_discharge(11, vx & 1, 1, bms.ic);
								int vvv = ltc6811_apply_cfg();
								uart_print("%d\n", vvv);
							}
						}
#endif
				// uart_print("bms fin conv %ld %ld\n", bms.last_adc_cv_ms, bms.last_adc_par_ms);
			}
		}

	PLATFORM_RESET:
		CO_CANsetConfigurationMode(CO->CANmodule->CANptr);
		CO_delete(CO);

		platform_reset();
	}
}

void co_term_process_rx_req(CO_term_t *t, const uint8_t *data, uint32_t len)
{
	console_cb((const char *)data, len);
}

// void assert_failed(uint8_t *file, uint32_t line)
// {
// 	while(1)
// 		;
// }
