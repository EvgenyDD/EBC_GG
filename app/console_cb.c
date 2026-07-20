#include "adc.h"
#include "bq34z100.h"
#include "config_system.h"
#include "console.h"
#include "fw_header.h"
#include "ltc6811.h"
#include "platform.h"
#include "uart_common.h"

extern bool g_bal_act;
extern int g_init_sts;

static void info_cb(const char *req, int len, int *ret)
{
	for(uint32_t i = 0; i < FW_COUNT; i++)
	{
		uart_print("====== FW %s (%d) =====\n", ((const char *[]){"PREBOOT", "BOOT", "APP"})[i], g_fw_info[i].locked);
		if(g_fw_info[i].locked) break;
		uart_print("\tAddr: x%x | Size: %ld\n", g_fw_info[i].addr, g_fw_info[i].size);
		uart_print("\tVer: %ld.%ld.%ld\n", g_fw_info[i].ver_major, g_fw_info[i].ver_minor, g_fw_info[i].ver_patch);
		if(g_fw_info[i].field_product_ptr) uart_print("\tProd: %s\n", g_fw_info[i].field_product_ptr);
		if(g_fw_info[i].field_product_name_ptr) uart_print("\tName: %s\n", g_fw_info[i].field_product_name_ptr);
		const char *s = fw_fields_find_by_key_helper(&g_fw_info[i], "build_ts");
		if(s) uart_print("\tBuild: %s\n", s);
	}
	uart_print("UID: x%08lx.x%08lx.x%08lx\n", g_uid[0], g_uid[1], g_uid[2]);
	uart_print("Tmcu: %d.%d *C\n", adc_val.t_mcu / 10, adc_val.t_mcu % 10);
	uart_print("g init sts: %d\n", g_init_sts);
	adc_val.t_mcu = 0;
}

static void bq_cb(const char *req, int len, int *ret)
{
	uart_print("----- BQ -----\n");
	bq34z100_print_vars0();
}
static void bq2_cb(const char *req, int len, int *ret)
{
	uart_print("-----BQ_REG_MAP-----\n");
	bq34z100_print_vars();
}

static void bq_damp_cb(const char *req, int len, int *ret)
{
	uart_print("-----BQ_DAMP-----\n");
	bq34z100_print_flash();
}

// static void bq_flash_cb(const char *req, int len, int *ret)
// {
// 	uart_print("-----BQ_FLASH-----\n");
// 	int sts = bq34z100_flash();
// 	uart_print("flash_sts: %d\n", sts);
// }

static void bms_cb(const char *req, int len, int *ret)
{
	uart_print("-----BMS-----\n");
	for(uint8_t j = 0; j < 24; j++)
	{
		uart_print("%d.%04d ", bms.u_cell[j] / 10000, bms.u_cell[j] % 10000);
		if(j && (j % 4) == 3 && j != 23) uart_print("# ");
	}
	uart_print("\n");
	uart_print(" %d.%02d %d.%02d => %ld.%02ld | %d.%d %d.%d | %d.%03d %d.%03d || %d.%03d %d.%03d\n",
			   bms.u_ic_10mv[0] / 100, bms.u_ic_10mv[0] % 100, bms.u_ic_10mv[1] / 100, bms.u_ic_10mv[1] % 100,
			   bms.u_bat_10mv / 100, bms.u_bat_10mv % 100,
			   bms.t_10mC[0] / 100, (bms.t_10mC[0] % 100) / 10,
			   bms.t_10mC[1] / 100, (bms.t_10mC[1] % 100) / 10,
			   bms.va_mv[0] / 1000, bms.va_mv[0] % 1000,
			   bms.va_mv[1] / 1000, bms.va_mv[1] % 1000,
			   bms.vd_mv[0] / 1000, bms.vd_mv[0] % 1000,
			   bms.vd_mv[1] / 1000, bms.vd_mv[1] % 1000);
	uint8_t cmin = 0, cmax = 0;
	for(uint8_t i = 1; i < 24; i++)
	{
		if(bms.u_cell[cmin] > bms.u_cell[i]) cmin = i;
		if(bms.u_cell[cmax] < bms.u_cell[i]) cmax = i;
	}
	uart_print("min %d @%d | max %d @%d\n", bms.u_cell[cmin], cmin, bms.u_cell[cmax], cmax);
}

static void save_cb(const char *req, int len, int *ret)
{
	int sts = config_write_storage();
	uart_print("saved: %d\n", sts);
}

static void bal_on_cb(const char *req, int len, int *ret)
{
	uart_print("BAL enable\n");
	g_bal_act = true;
}

static void bal_off_cb(const char *req, int len, int *ret)
{
	uart_print("BAL disable\n");
	g_bal_act = false;
}

const console_cmd_t console_cmd[] = {
	{"info", info_cb},
	{"bq_damp", bq_damp_cb},
	// {"bq_flash", bq_flash_cb},
	{"bq1", bq_cb},
	{"bq2", bq2_cb},
	{"bms", bms_cb},
	{"save", save_cb},
	{"balon", bal_on_cb},
	{"baloff", bal_off_cb},
};
const uint32_t console_cmd_sz = sizeof(console_cmd) / sizeof(console_cmd[0]);