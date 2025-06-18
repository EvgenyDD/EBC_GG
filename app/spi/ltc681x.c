#include "ltc681x.h"
#include "platform.h"
#include "spi_common.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CS_H GPIOA->BSRR = (1 << 15)
#define CS_L GPIOA->BRR = (1 << 15)

static const uint16_t crc15Table[256] = {0x0, 0xc599, 0xceab, 0xb32, 0xd8cf, 0x1d56, 0x1664, 0xd3fd, 0xf407, 0x319e, 0x3aac,
										 0xff35, 0x2cc8, 0xe951, 0xe263, 0x27fa, 0xad97, 0x680e, 0x633c, 0xa6a5, 0x7558, 0xb0c1,
										 0xbbf3, 0x7e6a, 0x5990, 0x9c09, 0x973b, 0x52a2, 0x815f, 0x44c6, 0x4ff4, 0x8a6d, 0x5b2e,
										 0x9eb7, 0x9585, 0x501c, 0x83e1, 0x4678, 0x4d4a, 0x88d3, 0xaf29, 0x6ab0, 0x6182, 0xa41b,
										 0x77e6, 0xb27f, 0xb94d, 0x7cd4, 0xf6b9, 0x3320, 0x3812, 0xfd8b, 0x2e76, 0xebef, 0xe0dd,
										 0x2544, 0x2be, 0xc727, 0xcc15, 0x98c, 0xda71, 0x1fe8, 0x14da, 0xd143, 0xf3c5, 0x365c,
										 0x3d6e, 0xf8f7, 0x2b0a, 0xee93, 0xe5a1, 0x2038, 0x7c2, 0xc25b, 0xc969, 0xcf0, 0xdf0d,
										 0x1a94, 0x11a6, 0xd43f, 0x5e52, 0x9bcb, 0x90f9, 0x5560, 0x869d, 0x4304, 0x4836, 0x8daf,
										 0xaa55, 0x6fcc, 0x64fe, 0xa167, 0x729a, 0xb703, 0xbc31, 0x79a8, 0xa8eb, 0x6d72, 0x6640,
										 0xa3d9, 0x7024, 0xb5bd, 0xbe8f, 0x7b16, 0x5cec, 0x9975, 0x9247, 0x57de, 0x8423, 0x41ba,
										 0x4a88, 0x8f11, 0x57c, 0xc0e5, 0xcbd7, 0xe4e, 0xddb3, 0x182a, 0x1318, 0xd681, 0xf17b,
										 0x34e2, 0x3fd0, 0xfa49, 0x29b4, 0xec2d, 0xe71f, 0x2286, 0xa213, 0x678a, 0x6cb8, 0xa921,
										 0x7adc, 0xbf45, 0xb477, 0x71ee, 0x5614, 0x938d, 0x98bf, 0x5d26, 0x8edb, 0x4b42, 0x4070,
										 0x85e9, 0xf84, 0xca1d, 0xc12f, 0x4b6, 0xd74b, 0x12d2, 0x19e0, 0xdc79, 0xfb83, 0x3e1a, 0x3528,
										 0xf0b1, 0x234c, 0xe6d5, 0xede7, 0x287e, 0xf93d, 0x3ca4, 0x3796, 0xf20f, 0x21f2, 0xe46b, 0xef59,
										 0x2ac0, 0xd3a, 0xc8a3, 0xc391, 0x608, 0xd5f5, 0x106c, 0x1b5e, 0xdec7, 0x54aa, 0x9133, 0x9a01,
										 0x5f98, 0x8c65, 0x49fc, 0x42ce, 0x8757, 0xa0ad, 0x6534, 0x6e06, 0xab9f, 0x7862, 0xbdfb, 0xb6c9,
										 0x7350, 0x51d6, 0x944f, 0x9f7d, 0x5ae4, 0x8919, 0x4c80, 0x47b2, 0x822b, 0xa5d1, 0x6048, 0x6b7a,
										 0xaee3, 0x7d1e, 0xb887, 0xb3b5, 0x762c, 0xfc41, 0x39d8, 0x32ea, 0xf773, 0x248e, 0xe117, 0xea25,
										 0x2fbc, 0x846, 0xcddf, 0xc6ed, 0x374, 0xd089, 0x1510, 0x1e22, 0xdbbb, 0xaf8, 0xcf61, 0xc453,
										 0x1ca, 0xd237, 0x17ae, 0x1c9c, 0xd905, 0xfeff, 0x3b66, 0x3054, 0xf5cd, 0x2630, 0xe3a9, 0xe89b,
										 0x2d02, 0xa76f, 0x62f6, 0x69c4, 0xac5d, 0x7fa0, 0xba39, 0xb10b, 0x7492, 0x5368, 0x96f1, 0x9dc3,
										 0x585a, 0x8ba7, 0x4e3e, 0x450c, 0x8095};

/* Wake isoSPI up from IDlE state and enters the READY state */
void ltc681x_wakeup_idle(uint8_t total_ic)
{
	uint8_t dummy = 0xFF;
	for(int i = 0; i < total_ic; i++)
	{
		CS_L;
		delay_us(2);
		spi_tx(&dummy, 1); // Guarantees the isoSPI will be in ready mode
		CS_H;
		delay_us(2);
	}
}

/* Generic wakeup command to wake the LTC681x from sleep state */
void ltc681x_wakeup_sleep(uint8_t total_ic)
{
	for(int i = 0; i < total_ic; i++)
	{
		CS_L;
		delay_us(300); // Guarantees the LTC681x will be in standby
		CS_H;
		delay_us(10);
	}
}

/* Generic function to write 68xx commands. Function calculates PEC for tx_cmd data. */
void ltc681x_cmd_68(uint8_t tx_cmd[2])
{
	uint8_t cmd[4];
	uint16_t cmd_pec;
	cmd[0] = tx_cmd[0];
	cmd[1] = tx_cmd[1];
	cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);
	CS_L;
	spi_tx(cmd, 4);
	CS_H;
	delay_us(2);
}

/*
Generic function to write 68xx commands and write payload data.
Function calculates PEC for tx_cmd data and the data to be transmitted  */
void ltc681x_write_68(uint8_t total_ic,	 // Number of ICs to be written to
					  uint8_t tx_cmd[2], // The command to be transmitted
					  uint8_t data[])	 // Payload Data
{
	const uint8_t BYTES_IN_REG = 6;
	const uint8_t CMD_LEN = 4 + (8 * total_ic);
	uint8_t cmd[CMD_LEN];
	uint16_t data_pec, cmd_pec;
	uint8_t cmd_index;

	cmd[0] = tx_cmd[0];
	cmd[1] = tx_cmd[1];
	cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);
	cmd_index = 4;
	for(uint8_t current_ic = total_ic; current_ic > 0; current_ic--) // Executes for each LTC681x, this loops starts with the last IC on the stack.
	{																 // The first configuration written is received by the last IC in the daisy chain
		for(uint8_t current_byte = 0; current_byte < BYTES_IN_REG; current_byte++)
		{
			cmd[cmd_index] = data[((current_ic - 1) * 6) + current_byte];
			cmd_index = cmd_index + 1;
		}

		data_pec = (uint16_t)ltc681x_pec15_calc(BYTES_IN_REG, &data[(current_ic - 1) * 6]); // Calculating the PEC for each ICs configuration register data
		cmd[cmd_index] = (uint8_t)(data_pec >> 8);
		cmd[cmd_index + 1] = (uint8_t)data_pec;
		cmd_index = cmd_index + 2;
	}

	CS_L;
	spi_tx(cmd, CMD_LEN);
	CS_H;
	delay_us(2);
}

/* Generic function to write 68xx commands and read data. Function calculated PEC for tx_cmd data */
int8_t ltc681x_read_68(uint8_t total_ic,
					   uint8_t tx_cmd[2], // The command to be transmitted
					   uint8_t *rx_data	  // Data to be read
)
{
	const uint8_t BYTES_IN_REG = 8;
	uint8_t cmd[4];
	uint8_t data[BYTES_IN_REG * total_ic];
	memset(cmd, 0, sizeof(cmd));
	int8_t pec_error = 0;
	uint16_t data_pec, received_pec;

	cmd[0] = tx_cmd[0];
	cmd[1] = tx_cmd[1];
	uint16_t cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);

	CS_L;
	spi_tx_rx(cmd, 4, data, BYTES_IN_REG * total_ic); // Transmits the command and reads the configuration data of all ICs on the daisy chain into rx_data[] array
	CS_H;
	delay_us(2);

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++) // Executes for each LTC681x in the daisy chain and packs the data
	{																 // into the rx_data array as well as check the received data for any bit errors
		for(uint8_t current_byte = 0; current_byte < BYTES_IN_REG; current_byte++)
		{
			rx_data[(current_ic * 8) + current_byte] = data[current_byte + (current_ic * BYTES_IN_REG)];
		}

		received_pec = (rx_data[(current_ic * 8) + 6] << 8) + rx_data[(current_ic * 8) + 7];
		data_pec = ltc681x_pec15_calc(6, &rx_data[current_ic * 8]);

		if(received_pec != data_pec) pec_error = -1;
	}

	return pec_error;
}

/* Calculates  and returns the CRC15 */
uint16_t ltc681x_pec15_calc(uint8_t len,  // Number of bytes that will be used to calculate a PEC
							uint8_t *data // Array of data that will be used to calculate  a PEC
)
{
	uint16_t remainder = 16 /* PEC */, addr;
	for(uint8_t i = 0; i < len; i++) // loops for each byte in data array
	{
		addr = ((remainder >> 7) ^ data[i]) & 0xff; // calculate PEC table address
		remainder = (remainder << 8) ^ crc15Table[addr];
	}
	return remainder * 2; // The CRC15 has a 0 in the LSB so the remainder must be multiplied by 2
}

/* Write the LTC681x CFGRA */
void ltc681x_wrcfg(uint8_t total_ic, // The number of ICs being written to
				   cell_asic ic[]	 // A two dimensional array of the configuration data that will be written
)
{
	uint8_t cmd[2] = {0x00, 0x01}, write_buffer[256], write_count = 0, c_ic = 0;
	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(uint8_t data = 0; data < 6; data++)
		{
			write_buffer[write_count] = ic[c_ic].config.tx_data[data];
			write_count++;
		}
	}
	ltc681x_write_68(total_ic, cmd, write_buffer);
}

/* Write the LTC681x LTC681x_REG_CFGRB */
void ltc681x_wrcfgb(uint8_t total_ic, // The number of ICs being written to
					cell_asic ic[]	  // A two dimensional array of the configuration data that will be written
)
{
	uint8_t cmd[2] = {0x00, 0x24}, write_buffer[256], write_count = 0, c_ic = 0;
	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}
		for(uint8_t data = 0; data < 6; data++)
		{
			write_buffer[write_count] = ic[c_ic].configb.tx_data[data];
			write_count++;
		}
	}
	ltc681x_write_68(total_ic, cmd, write_buffer);
}

/* Read the LTC681x CFGA */
int8_t ltc681x_rdcfg(uint8_t total_ic,
					 cell_asic ic[] // A two dimensional array that the function stores the read configuration data.
)
{
	uint8_t cmd[2] = {0x00, 0x02}, read_buffer[256];
	uint16_t data_pec, calc_pec;
	uint8_t c_ic = 0;

	int8_t pec_error = ltc681x_read_68(total_ic, cmd, read_buffer);

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(int byte = 0; byte < 8; byte++)
		{
			ic[c_ic].config.rx_data[byte] = read_buffer[byte + (8 * current_ic)];
		}

		calc_pec = ltc681x_pec15_calc(6, &read_buffer[8 * current_ic]);
		data_pec = read_buffer[7 + (8 * current_ic)] | (read_buffer[6 + (8 * current_ic)] << 8);
		if(calc_pec != data_pec)
		{
			ic[c_ic].config.rx_pec_match = 1;
		}
		else
			ic[c_ic].config.rx_pec_match = 0;
	}
	ltc681x_check_pec(total_ic, LTC681x_REG_CFGR, ic);

	return pec_error;
}

/* Reads the LTC681x CFGB */
int8_t ltc681x_rdcfgb(uint8_t total_ic,
					  cell_asic ic[] // A two dimensional array that the function stores the read configuration data.
)
{
	uint8_t cmd[2] = {0x00, 0x26};
	uint8_t read_buffer[256];
	int8_t pec_error = 0;
	uint16_t data_pec;
	uint16_t calc_pec;
	uint8_t c_ic = 0;

	pec_error = ltc681x_read_68(total_ic, cmd, read_buffer);

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(int byte = 0; byte < 8; byte++)
		{
			ic[c_ic].configb.rx_data[byte] = read_buffer[byte + (8 * current_ic)];
		}

		calc_pec = ltc681x_pec15_calc(6, &read_buffer[8 * current_ic]);
		data_pec = read_buffer[7 + (8 * current_ic)] | (read_buffer[6 + (8 * current_ic)] << 8);
		if(calc_pec != data_pec)
		{
			ic[c_ic].configb.rx_pec_match = 1;
		}
		else
			ic[c_ic].configb.rx_pec_match = 0;
	}
	ltc681x_check_pec(total_ic, LTC681x_REG_CFGRB, ic);

	return pec_error;
}

/* Starts ADC conversion for cell voltage */
void ltc681x_adcv(uint8_t MD,  // ADC Mode
				  uint8_t DCP, // Discharge Permit
				  uint8_t CH   // Cell Channels to be measured
)
{
	uint8_t cmd[2], md_bits;
	md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x02;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + 0x60 + (DCP << 4) + CH;
	ltc681x_cmd_68(cmd);
}

/* Start ADC Conversion for GPIO and Vref2  */
void ltc681x_adax(uint8_t MD, // ADC Mode
				  uint8_t CHG // GPIO Channels to be measured
)
{
	uint8_t cmd[4], md_bits;
	md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + 0x60 + CHG;
	ltc681x_cmd_68(cmd);
}

/* Start ADC Conversion for Status  */
void ltc681x_adstat(uint8_t MD,	 // ADC Mode
					uint8_t CHST // Stat Channels to be measured
)
{
	uint8_t cmd[4], md_bits;
	md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + 0x68 + CHST;
	ltc681x_cmd_68(cmd);
}

/* Starts cell voltage and SOC conversion */
void ltc681x_adcvsc(uint8_t MD, // ADC Mode
					uint8_t DCP // Discharge Permit
)
{
	uint8_t cmd[2], md_bits;
	md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits | 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits | 0x60 | (DCP << 4) | 0x07;
	ltc681x_cmd_68(cmd);
}

/* Starts cell voltage and GPIO 1&2 conversion */
void ltc681x_adcvax(uint8_t MD, // ADC Mode
					uint8_t DCP // Discharge Permit
)
{
	uint8_t cmd[2], md_bits;
	md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits | 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits | ((DCP & 0x01) << 4) | 0x6F; /// todo
	ltc681x_cmd_68(cmd);
}

/*
Reads and parses the LTC681x cell voltage registers.
The function is used to read the parsed Cell voltages codes of the LTC681x.
This function will send the requested read commands parse the data
and store the cell voltages in c_codes variable */
int8_t ltc681x_rdcv(uint8_t reg, // Controls which cell voltage register is read back.
					uint8_t total_ic,
					cell_asic *ic)
{
	int8_t pec_error = 0;
	uint8_t c_ic = 0, cell_data[LTC681x_RX_BYTE * total_ic];
	if(reg == 0)
	{
		for(uint8_t cell_reg = 1; cell_reg < LTC681x_NUM_CV_REG + 1; cell_reg++) // Executes once for each of the LTC681x cell voltage registers
		{
			ltc681x_rdcv_reg(cell_reg, total_ic, cell_data);
			for(int current_ic = 0; current_ic < total_ic; current_ic++)
			{
				if(ic->isospi_reverse == false)
				{
					c_ic = current_ic;
				}
				else
				{
					c_ic = total_ic - current_ic - 1;
				}
				pec_error += parse_cells(current_ic, cell_reg, cell_data,
										 &ic[c_ic].cells.c_codes[0],
										 &ic[c_ic].cells.pec_match[0]);
			}
		}
	}
	else
	{
		ltc681x_rdcv_reg(reg, total_ic, cell_data);
		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{
			if(ic->isospi_reverse == false)
			{
				c_ic = current_ic;
			}
			else
			{
				c_ic = total_ic - current_ic - 1;
			}
			pec_error = pec_error + parse_cells(current_ic, reg, &cell_data[8 * c_ic],
												&ic[c_ic].cells.c_codes[0],
												&ic[c_ic].cells.pec_match[0]);
		}
	}
	ltc681x_check_pec(total_ic, LTC681x_REG_CELL, ic);
	return pec_error;
}

/* The function is used to read the  parsed GPIO codes of the LTC681x.
This function will send the requested read commands parse the data
and store the gpio voltages in a_codes variable */
int8_t ltc681x_rdaux(uint8_t reg, // Determines which GPIO voltage register is read back.
					 uint8_t total_ic,
					 cell_asic *ic // A two dimensional array of the gpio voltage codes.
)
{
	int8_t pec_error = 0;
	uint8_t c_ic = 0, data[LTC681x_RX_BYTE * total_ic];
	if(reg == 0)
	{
		for(uint8_t gpio_reg = 1; gpio_reg < LTC681x_NUM_GPIO_REG + 1; gpio_reg++) // Executes once for each of the LTC681x aux voltage registers
		{
			ltc681x_rdaux_reg(gpio_reg, total_ic, data); // Reads the raw auxiliary register data into the data[] array
			for(int current_ic = 0; current_ic < total_ic; current_ic++)
			{
				if(ic->isospi_reverse == false)
				{
					c_ic = current_ic;
				}
				else
				{
					c_ic = total_ic - current_ic - 1;
				}
				pec_error = parse_cells(current_ic, gpio_reg, data, &ic[c_ic].aux.a_codes[0], &ic[c_ic].aux.pec_match[0]);
			}
		}
	}
	else
	{
		ltc681x_rdaux_reg(reg, total_ic, data);

		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{
			if(ic->isospi_reverse == false)
			{
				c_ic = current_ic;
			}
			else
			{
				c_ic = total_ic - current_ic - 1;
			}
			pec_error = parse_cells(current_ic, reg, data, &ic[c_ic].aux.a_codes[0], &ic[c_ic].aux.pec_match[0]);
		}
	}
	ltc681x_check_pec(total_ic, LTC681x_REG_AUX, ic);
	return pec_error;
}

/* Reads and parses the LTC681x stat registers.
The function is used to read the  parsed Stat codes of the LTC681x.
This function will send the requested read commands parse the data
and store the gpio voltages in stat_codes variable */
int8_t ltc681x_rdstat(uint8_t reg, // Determines which Stat  register is read back.
					  uint8_t total_ic,
					  cell_asic *ic // A two dimensional array of the stat codes.
)
{
	const uint8_t BYT_IN_REG = 6;
	const uint8_t STAT_IN_REG = 3;
	uint8_t data_counter = 0;
	int8_t pec_error = 0;
	uint16_t parsed_stat, received_pec, data_pec;
	uint8_t c_ic = 0;
	uint8_t data[LTC681x_RX_BYTE * total_ic];

	if(reg == 0)
	{
		for(uint8_t stat_reg = 1; stat_reg < 3; stat_reg++) // Executes once for each of the LTC681x stat voltage registers
		{
			data_counter = 0;
			ltc681x_rdstat_reg(stat_reg, total_ic, data); // Reads the raw status register data into the data[] array

			for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++) // Executes for every LTC681x in the daisy chain
			{																 // current_ic is used as the IC counter
				if(ic->isospi_reverse == false)
				{
					c_ic = current_ic;
				}
				else
				{
					c_ic = total_ic - current_ic - 1;
				}

				if(stat_reg == 1)
				{
					for(uint8_t current_stat = 0; current_stat < STAT_IN_REG; current_stat++) // This loop parses the read back data into Status registers,
					{																		  // it loops once for each of the 3 stat codes in the register
						parsed_stat = data[data_counter] + (data[data_counter + 1] << 8);	  // Each stat codes is received as two bytes and is combined to create the parsed status code
						ic[c_ic].stat.stat_codes[current_stat] = parsed_stat;
						data_counter = data_counter + 2; // Because stat codes are two bytes the data counter
					}
				}
				else if(stat_reg == 2)
				{
					parsed_stat = data[data_counter] + (data[data_counter + 1] << 8); // Each stat is received as two bytes and is combined to create the parsed status code
					data_counter = data_counter + 2;
					ic[c_ic].stat.stat_codes[3] = parsed_stat;
					ic[c_ic].stat.flags[0] = data[data_counter++];
					ic[c_ic].stat.flags[1] = data[data_counter++];
					ic[c_ic].stat.flags[2] = data[data_counter++];
					ic[c_ic].stat.mux_fail[0] = (data[data_counter] & 0x02) >> 1;
					ic[c_ic].stat.thsd[0] = data[data_counter++] & 0x01;
				}

				received_pec = (data[data_counter] << 8) + data[data_counter + 1]; // The received PEC for the current_ic is transmitted as the 7th and 8th
																				   // after the 6 status data bytes
				data_pec = ltc681x_pec15_calc(BYT_IN_REG, &data[current_ic * LTC681x_RX_BYTE]);

				if(received_pec != data_pec)
				{
					pec_error = -1;							   // The pec_error variable is simply set negative if any PEC errors
					ic[c_ic].stat.pec_match[stat_reg - 1] = 1; // are detected in the received serial data
				}
				else
				{
					ic[c_ic].stat.pec_match[stat_reg - 1] = 0;
				}

				data_counter += 2; // Because the transmitted PEC code is 2 bytes long the data_counter
								   // must be incremented by 2 bytes to point to the next ICs status data
			}
		}
	}
	else
	{
		ltc681x_rdstat_reg(reg, total_ic, data);
		for(int current_ic = 0; current_ic < total_ic; current_ic++) // Executes for every LTC681x in the daisy chain
		{															 // current_ic is used as an IC counter
			if(ic->isospi_reverse == false)
			{
				c_ic = current_ic;
			}
			else
			{
				c_ic = total_ic - current_ic - 1;
			}
			if(reg == 1)
			{
				for(uint8_t current_stat = 0; current_stat < STAT_IN_REG; current_stat++) // This loop parses the read back data into Status voltages, it
				{																		  // loops once for each of the 3 stat codes in the register

					parsed_stat = data[data_counter] + (data[data_counter + 1] << 8); // Each stat codes is received as two bytes and is combined to create the parsed stat code

					ic[c_ic].stat.stat_codes[current_stat] = parsed_stat;
					data_counter = data_counter + 2; // Because stat codes are two bytes the data counter
													 // must increment by two for each parsed stat code
				}
			}
			else if(reg == 2)
			{
				parsed_stat = data[data_counter++];
				parsed_stat += (data[data_counter++] << 8); // Each stat codes is received as two bytes and is combined to
				ic[c_ic].stat.stat_codes[3] = parsed_stat;
				ic[c_ic].stat.flags[0] = data[data_counter++];
				ic[c_ic].stat.flags[1] = data[data_counter++];
				ic[c_ic].stat.flags[2] = data[data_counter++];
				ic[c_ic].stat.mux_fail[0] = (data[data_counter] & 0x02) >> 1;
				ic[c_ic].stat.thsd[0] = data[data_counter++] & 0x01;
			}

			received_pec = (data[data_counter] << 8) + data[data_counter + 1]; // The received PEC for the current_ic is transmitted as the 7th and 8th
																			   // after the 6 status data bytes
			data_pec = ltc681x_pec15_calc(BYT_IN_REG, &data[current_ic * LTC681x_RX_BYTE]);
			if(received_pec != data_pec)
			{
				pec_error = -1; // The pec_error variable is simply set negative if any PEC errors
				ic[c_ic].stat.pec_match[reg - 1] = 1;
			}

			data_counter = data_counter + 2;
		}
	}
	ltc681x_check_pec(total_ic, LTC681x_REG_STAT, ic);
	return pec_error;
}

/* Writes the command and reads the raw cell voltage register data */
void ltc681x_rdcv_reg(uint8_t reg,		// Determines which cell voltage register is read back
					  uint8_t total_ic, // the number of ICs in the
					  uint8_t *data)	// An array of the unparsed cell codes
{
	const uint8_t REG_LEN = 8; // Number of bytes in each ICs register + 2 bytes for the PEC
	uint8_t cmd[4] = {0};

	if(reg == 1) // 1: RDCVA
	{
		cmd[1] = 0x04;
		cmd[0] = 0x00;
	}
	else if(reg == 2) // 2: RDCVB
	{
		cmd[1] = 0x06;
		cmd[0] = 0x00;
	}
	else if(reg == 3) // 3: RDCVC
	{
		cmd[1] = 0x08;
		cmd[0] = 0x00;
	}
	else if(reg == 4) // 4: RDCVD
	{
		cmd[1] = 0x0A;
		cmd[0] = 0x00;
	}
	else if(reg == 5) // 4: RDCVE
	{
		cmd[1] = 0x09;
		cmd[0] = 0x00;
	}
	else if(reg == 6) // 4: RDCVF
	{
		cmd[1] = 0x0B;
		cmd[0] = 0x00;
	}

	uint16_t cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)cmd_pec;

	CS_L;
	spi_tx_rx(cmd, 4, data, REG_LEN * total_ic);
	CS_H;
	delay_us(2);
}

/* The function reads a single GPIO voltage register and stores the read data
in the *data point as a byte array. This function is rarely used outside of
the ltc681x_rdaux() command */
void ltc681x_rdaux_reg(uint8_t reg, // Determines which GPIO voltage register is read back
					   uint8_t total_ic,
					   uint8_t *data // Array of the unparsed auxiliary codes
)
{
	const uint8_t REG_LEN = 8; // Number of bytes in the register + 2 bytes for the PEC
	uint8_t cmd[4];
	uint16_t cmd_pec;

	if(reg == 1) // Read back auxiliary group A
	{
		cmd[1] = 0x0C;
		cmd[0] = 0x00;
	}
	else if(reg == 2) // Read back auxiliary group B
	{
		cmd[1] = 0x0E;
		cmd[0] = 0x00;
	}
	else if(reg == 3) // Read back auxiliary group C
	{
		cmd[1] = 0x0D;
		cmd[0] = 0x00;
	}
	else if(reg == 4) // Read back auxiliary group D
	{
		cmd[1] = 0x0F;
		cmd[0] = 0x00;
	}
	else // Read back auxiliary group A
	{
		cmd[1] = 0x0C;
		cmd[0] = 0x00;
	}

	cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);

	CS_L;
	spi_tx_rx(cmd, 4, data, 8 * total_ic);
	CS_H;
	delay_us(2);
}

/* The function reads a single stat  register and stores the read data
in the *data point as a byte array. This function is rarely used outside of
the ltc681x_rdstat() command */
void ltc681x_rdstat_reg(uint8_t reg, // Determines which stat register is read back
						uint8_t total_ic,
						uint8_t *data) // Array of the unparsed stat codes
{
	const uint8_t REG_LEN = 8; // number of bytes in the register + 2 bytes for the PEC
	uint8_t cmd[4];
	memset(cmd, 0, sizeof(cmd));

	if(reg == 1) // Read back status group A
	{
		cmd[1] = 0x10;
		cmd[0] = 0x00;
	}
	else if(reg == 2) // Read back status group B
	{
		cmd[1] = 0x12;
		cmd[0] = 0x00;
	}

	else // Read back status group A
	{
		cmd[1] = 0x10;
		cmd[0] = 0x00;
	}

	uint16_t cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);

	CS_L;
	spi_tx_rx(cmd, 4, data, REG_LEN * total_ic);
	CS_H;
	delay_us(2);
}

/* Helper function that parses voltage measurement registers */
int8_t parse_cells(uint8_t current_ic,	 // Current IC
				   uint8_t cell_reg,	 // Type of register
				   uint8_t cell_data[],	 // Unparsed data
				   uint16_t *cell_codes, // Parsed data
				   uint8_t *ic_pec)		 // PEC error
{
	const uint8_t BYT_IN_REG = 6;
	const uint8_t CELL_IN_REG = 3;
	int8_t pec_error = 0;
	uint16_t parsed_cell;
	uint16_t received_pec;
	uint16_t data_pec;
	uint8_t data_counter = current_ic * LTC681x_RX_BYTE; // data counter

	for(uint8_t current_cell = 0; current_cell < CELL_IN_REG; current_cell++) // This loop parses the read back data into the register codes, it loops once for each of the 3 codes in the register
	{
		parsed_cell = cell_data[data_counter] + (cell_data[data_counter + 1] << 8); // Each code is received as two bytes and is combined to create the parsed code
		cell_codes[current_cell + ((cell_reg - 1) * CELL_IN_REG)] = parsed_cell;
		data_counter += 2; // Because the codes are two bytes, the data counter must increment by two for each parsed code
	}
	received_pec = (cell_data[data_counter] << 8) | cell_data[data_counter + 1]; // The received PEC for the current_ic is transmitted as the 7th and 8th after the 6 cell voltage data bytes

	data_pec = ltc681x_pec15_calc(BYT_IN_REG, &cell_data[current_ic * LTC681x_RX_BYTE]);
	if(received_pec != data_pec)
	{
		pec_error = 1; // The pec_error variable is simply set negative if any PEC errors
		ic_pec[cell_reg - 1] = 1;
	}
	else
	{
		ic_pec[cell_reg - 1] = 0;
	}
	data_counter += 2;

	return pec_error;
}

/* Sends the poll ADC command */
uint8_t ltc681x_pladc(void)
{
	uint8_t cmd[4], adc_state = 0xFF;
	cmd[0] = 0x07;
	cmd[1] = 0x14;
	uint16_t cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);
	CS_L;
	spi_tx(cmd, 4);
	uint8_t dummy = 0xFF;
	spi_trx(&dummy, &adc_state, 1);
	CS_H;
	delay_us(2);

	return adc_state;
}

/* This function will block operation until the ADC has finished it's conversion */
uint32_t ltc681x_pollAdc(void)
{
	uint32_t counter = 0;
	uint8_t finished = 0, current_time = 0, cmd[4];

	cmd[0] = 0x07;
	cmd[1] = 0x14;
	uint16_t cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);

	CS_L;
	spi_tx(cmd, 4);
	uint8_t dummy = 0xFF;
	while((counter < 200000) && (finished == 0))
	{
		spi_trx(&dummy, &current_time, 1);
		if(current_time > 0)
		{
			finished = 1;
		}
		else
		{
			counter += 10;
		}
	}
	CS_H;
	return counter;
}

/* The command clears the cell voltage registers and initializes
all values to 1. The register will read back hexadecimal 0xFF
after the command is sent */
void ltc681x_clrcell(void)
{
	uint8_t cmd[2] = {0x07, 0x11};
	ltc681x_cmd_68(cmd);
}

/* The command clears the Auxiliary registers and initializes
all values to 1. The register will read back hexadecimal 0xFF
after the command is sent */
void ltc681x_clraux(void)
{
	uint8_t cmd[2] = {0x07, 0x12};
	ltc681x_cmd_68(cmd);
}

// The command clears the Stat registers and initializes all values to 1. The register will read back hexadecimal 0xFF after the command is sent
void ltc681x_clrstat(void)
{
	uint8_t cmd[2] = {0x07, 0x13};
	ltc681x_cmd_68(cmd);
}

/* Starts the Mux Decoder diagnostic self test */
void ltc681x_diagn(void)
{
	uint8_t cmd[2] = {0x07, 0x15};
	ltc681x_cmd_68(cmd);
}

/* Starts cell voltage self test conversion */
void ltc681x_cvst(uint8_t MD, // ADC Mode
				  uint8_t ST) // Self Test
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x02;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + ((ST) << 5) + 0x07;
	ltc681x_cmd_68(cmd);
}

/* Start an Auxiliary Register Self Test Conversion */
void ltc681x_axst(uint8_t MD, // ADC Mode
				  uint8_t ST) // Self Test
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + ((ST & 0x03) << 5) + 0x07;
	ltc681x_cmd_68(cmd);
}

/* Start a Status Register Self Test Conversion */
void ltc681x_statst(uint8_t MD, // ADC Mode
					uint8_t ST) // Self Test
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + ((ST & 0x03) << 5) + 0x0F;
	ltc681x_cmd_68(cmd);
}

/* Starts cell voltage overlap conversion */
void ltc681x_adol(uint8_t MD,  // ADC Mode
				  uint8_t DCP) // Discharge Permit
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x02;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + (DCP << 4) + 0x01;
	ltc681x_cmd_68(cmd);
}

/* Start an GPIO Redundancy test */
void ltc681x_adaxd(uint8_t MD,	// ADC Mode
				   uint8_t CHG) // GPIO Channels to be measured
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + CHG;
	ltc681x_cmd_68(cmd);
}

/* Start a Status register redundancy test Conversion */
void ltc681x_adstatd(uint8_t MD,   // ADC Mode
					 uint8_t CHST) // Stat Channels to be measured
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + 0x08 + CHST;
	ltc681x_cmd_68(cmd);
}

/* Runs the Digital Filter Self Test */
int16_t ltc681x_run_cell_adc_st(uint8_t adc_reg, // Type of register
								uint8_t total_ic,
								cell_asic *ic,
								uint8_t md,	 // ADC Mode
								bool adcopt) // ADCOPT bit in the configuration register
{
	int16_t error = 0;
	uint16_t expected_result = 0;
	for(int self_test = 1; self_test < 3; self_test++)
	{
		expected_result = ltc681x_st_lookup(md, self_test, adcopt);
		ltc681x_wakeup_idle(total_ic);

		switch(adc_reg)
		{
		case LTC681x_REG_CELL:
			ltc681x_wakeup_idle(total_ic);
			ltc681x_clrcell();
			ltc681x_cvst(md, self_test);
			ltc681x_pollAdc();

			ltc681x_wakeup_idle(total_ic);
			error = ltc681x_rdcv(0, total_ic, ic);
			for(int cic = 0; cic < total_ic; cic++)
			{
				for(int channel = 0; channel < LTC681x_NUM_CH; channel++)
				{
					if(ic[cic].cells.c_codes[channel] != expected_result) error++;
				}
			}
			break;
		case LTC681x_REG_AUX:
			error = 0;
			ltc681x_wakeup_idle(total_ic);
			ltc681x_clraux();
			ltc681x_axst(md, self_test);
			ltc681x_pollAdc();

			ltc681x_wakeup_idle(total_ic);
			ltc681x_rdaux(0, total_ic, ic);
			for(int cic = 0; cic < total_ic; cic++)
			{
				for(int channel = 0; channel < LTC681x_NUM_AUX_CH; channel++)
				{
					if(ic[cic].aux.a_codes[channel] != expected_result) error++;
				}
			}
			break;
		case LTC681x_REG_STAT:
			ltc681x_wakeup_idle(total_ic);
			ltc681x_clrstat();
			ltc681x_statst(md, self_test);
			ltc681x_pollAdc();

			ltc681x_wakeup_idle(total_ic);
			error = ltc681x_rdstat(0, total_ic, ic);
			for(int cic = 0; cic < total_ic; cic++)
			{
				for(int channel = 0; channel < LTC681x_NUM_STAT_CH; channel++)
				{
					if(ic[cic].stat.stat_codes[channel] != expected_result) error++;
				}
			}
			break;

		default: return -1;
		}
	}

	return error;
}

/* Runs the ADC overlap test for the IC */
uint16_t ltc681x_run_adc_overlap(uint8_t total_ic, cell_asic *ic)
{
	uint16_t error = 0;
	int32_t measure_delta = 0;
	int16_t failure_pos_limit = 20;
	int16_t failure_neg_limit = -20;
	int32_t a, b;

	ltc681x_wakeup_idle(total_ic);
	ltc681x_adol(LTC681x_MD_7KHZ_3KHZ, LTC681x_DCP_DISABLED);
	ltc681x_pollAdc();
	ltc681x_wakeup_idle(total_ic);
	error = ltc681x_rdcv(0, total_ic, ic);

	for(int cic = 0; cic < total_ic; cic++)
	{
		measure_delta = (int32_t)ic[cic].cells.c_codes[6] - (int32_t)ic[cic].cells.c_codes[7];

		if((measure_delta > failure_pos_limit) || (measure_delta < failure_neg_limit))
		{
			error |= (1 << (cic - 1));
		}
	}

	return error;
}

/* Runs the redundancy self test */
int16_t ltc681x_run_adc_redundancy_st(uint8_t adc_mode, // ADC Mode
									  uint8_t adc_reg,	// Type of register
									  uint8_t total_ic,
									  cell_asic *ic)
{
	int16_t error = 0;
	for(int self_test = 1; self_test < 3; self_test++)
	{
		ltc681x_wakeup_idle(total_ic);
		switch(adc_reg)
		{
		case LTC681x_REG_AUX:
			ltc681x_clraux();
			ltc681x_adaxd(adc_mode, LTC681x_AUX_CH_ALL);
			ltc681x_pollAdc();

			ltc681x_wakeup_idle(total_ic);
			error = ltc681x_rdaux(0, total_ic, ic);
			for(int cic = 0; cic < total_ic; cic++)
			{
				for(int channel = 0; channel < LTC681x_NUM_AUX_CH; channel++)
				{
					if(ic[cic].aux.a_codes[channel] >= 65280) error++;
				}
			}
			break;
		case LTC681x_REG_STAT:
			ltc681x_clrstat();
			ltc681x_adstatd(adc_mode, LTC681x_STAT_CH_ALL);
			ltc681x_pollAdc();
			ltc681x_wakeup_idle(total_ic);
			error = ltc681x_rdstat(0, total_ic, ic);
			for(int cic = 0; cic < total_ic; cic++)
			{
				for(int channel = 0; channel < LTC681x_NUM_STAT_CH; channel++)
				{
					if(ic[cic].stat.stat_codes[channel] >= 65280) error++;
				}
			}
			break;

		default:
			error = -1;
			break;
		}
	}
	return (error);
}

/* Looks up the result pattern for digital filter self test */
uint16_t ltc681x_st_lookup(uint8_t MD,	// ADC Mode
						   uint8_t ST,	// Self Test
						   bool adcopt) // ADCOPT bit in the configuration register
{
	uint16_t test_pattern = 0;
	if(MD == 1)
	{
		if(adcopt == false)
		{
			if(ST == 1)
			{
				test_pattern = 0x9565;
			}
			else
			{
				test_pattern = 0x6A9A;
			}
		}
		else
		{
			if(ST == 1)
			{
				test_pattern = 0x9553;
			}
			else
			{
				test_pattern = 0x6AAC;
			}
		}
	}
	else
	{
		if(ST == 1)
		{
			test_pattern = 0x9555;
		}
		else
		{
			test_pattern = 0x6AAA;
		}
	}
	return test_pattern;
}

/* Start an open wire Conversion */
void ltc681x_adow(uint8_t MD,  // ADC Mode
				  uint8_t PUP, // Pull up/Pull down current
				  uint8_t CH,  // Channels
				  uint8_t DCP) // Discharge Permit
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x02;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + 0x28 + (PUP << 6) + CH + (DCP << 4);
	ltc681x_cmd_68(cmd);
}

/* Start GPIOs open wire ADC conversion */
void ltc681x_axow(uint8_t MD,  // ADC Mode
				  uint8_t PUP) // Pull up/Pull down current
{
	uint8_t cmd[2], md_bits = (MD & 0x02) >> 1;
	cmd[0] = md_bits + 0x04;
	md_bits = (MD & 0x01) << 7;
	cmd[1] = md_bits + 0x10 + (PUP << 6); //+ CH;
	ltc681x_cmd_68(cmd);
}

/* Runs the data sheet algorithm for open wire for single cell detection */
void ltc681x_get_openwire_pu_pd(uint8_t total_ic, cell_asic ic[])
{
	uint16_t OPENWIRE_THRESHOLD = 4000;
	int16_t openWire_delta[total_ic][LTC681x_NUM_CH];
	int8_t error;
	uint32_t conv_time = 0;

	ltc681x_wakeup_sleep(total_ic);
	ltc681x_clrcell();

	for(int8_t i = 0; i < 3; i++) // Pull Ups
	{
		ltc681x_wakeup_idle(total_ic);
		ltc681x_adow(LTC681x_MD_26HZ_2KHZ, LTC681x_PULL_UP_CURRENT, LTC681x_CELL_CH_ALL, LTC681x_DCP_DISABLED);
		conv_time = ltc681x_pollAdc();
	}

	ltc681x_wakeup_idle(total_ic);
	error = ltc681x_rdcv(0, total_ic, ic);

	for(int cic = 0; cic < total_ic; cic++)
	{
		for(int cell = 0; cell < LTC681x_NUM_CH; cell++)
		{
			ic[cic].adc_pu[cell] = ic[cic].cells.c_codes[cell];
		}
	}

	for(int8_t i = 0; i < 3; i++) // Pull Downs
	{
		ltc681x_wakeup_idle(total_ic);
		ltc681x_adow(LTC681x_MD_26HZ_2KHZ, LTC681x_PULL_DOWN_CURRENT, LTC681x_CELL_CH_ALL, LTC681x_DCP_DISABLED);
		conv_time = ltc681x_pollAdc();
	}

	ltc681x_wakeup_idle(total_ic);
	error = ltc681x_rdcv(0, total_ic, ic);

	for(int cic = 0; cic < total_ic; cic++)
	{
		for(int cell = 0; cell < LTC681x_NUM_CH; cell++)
		{
			ic[cic].adc_pd[cell] = ic[cic].cells.c_codes[cell];
		}
	}
}

/* Runs open wire for GPIOs */
void ltc681x_run_gpio_openwire(uint8_t total_ic, cell_asic ic[])
{
	uint16_t OPENWIRE_THRESHOLD = 150;
	const uint8_t N_CHANNELS = LTC681x_NUM_AUX_CH + 1;

	uint16_t aux_val[total_ic][N_CHANNELS];
	uint16_t pDwn[total_ic][N_CHANNELS];
	uint16_t ow_delta[total_ic][N_CHANNELS];

	int8_t error;
	int8_t i;
	uint32_t conv_time = 0;

	ltc681x_wakeup_sleep(total_ic);
	ltc681x_clraux();

	for(i = 0; i < 3; i++)
	{
		ltc681x_wakeup_idle(total_ic);
		ltc681x_adax(LTC681x_MD_7KHZ_3KHZ, LTC681x_AUX_CH_ALL);
		conv_time = ltc681x_pollAdc();
	}

	ltc681x_wakeup_idle(total_ic);
	error = ltc681x_rdaux(0, total_ic, ic);

	for(int cic = 0; cic < total_ic; cic++)
	{
		for(int channel = 0; channel < N_CHANNELS; channel++)
		{
			aux_val[cic][channel] = ic[cic].aux.a_codes[channel];
		}
	}
	ltc681x_clraux();

	for(i = 0; i < 3; i++) // pull downs
	{
		ltc681x_wakeup_idle(total_ic);
		ltc681x_axow(LTC681x_MD_7KHZ_3KHZ, LTC681x_PULL_DOWN_CURRENT);
		conv_time = ltc681x_pollAdc();
	}

	ltc681x_wakeup_idle(total_ic);
	error = ltc681x_rdaux(0, total_ic, ic);

	for(int cic = 0; cic < total_ic; cic++)
	{
		for(int channel = 0; channel < N_CHANNELS; channel++)
		{
			pDwn[cic][channel] = ic[cic].aux.a_codes[channel];
		}
	}

	for(int cic = 0; cic < total_ic; cic++)
	{
		// ic[cic].system_open_wire = 0xFFFF;

		for(int channel = 0; channel < N_CHANNELS; channel++)
		{
			if(pDwn[cic][channel] > aux_val[cic][channel])
			{
				ow_delta[cic][channel] = (pDwn[cic][channel] - aux_val[cic][channel]);
			}
			else
			{
				ow_delta[cic][channel] = 0;
			}

			if(channel < 5)
			{
				if(ow_delta[cic][channel] > OPENWIRE_THRESHOLD)
				{
					// ic[cic].system_open_wire = channel + 1;
				}
			}
			else if(channel > 5)
			{
				if(ow_delta[cic][channel] > OPENWIRE_THRESHOLD)
				{
					// ic[cic].system_open_wire = channel;
				}
			}
		}
	}
}

/* Clears all of the DCC bits in the configuration registers */
void ltc681x_clear_discharge(uint8_t i, cell_asic *ic)
{
	ic[i].config.tx_data[4] = 0;
	ic[i].config.tx_data[5] = ic[i].config.tx_data[5] & (0xF0);
	ic[i].configb.tx_data[0] = ic[i].configb.tx_data[0] & (0x0F);
	ic[i].configb.tx_data[1] = ic[i].configb.tx_data[1] & (0xF0);
}

/* Writes the pwm register */
void ltc681x_wrpwm(uint8_t total_ic,
				   uint8_t pwmReg, // The PWM Register to be written A or B
				   cell_asic ic[])
{
	uint8_t cmd[2];
	uint8_t write_buffer[256];
	uint8_t write_count = 0;
	uint8_t c_ic = 0;
	if(pwmReg == 0)
	{
		cmd[0] = 0x00;
		cmd[1] = 0x20;
	}
	else
	{
		cmd[0] = 0x00;
		cmd[1] = 0x1C;
	}

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(uint8_t data = 0; data < 6; data++)
		{
			write_buffer[write_count] = ic[c_ic].pwm.tx_data[data];
			write_count++;
		}
	}
	ltc681x_write_68(total_ic, cmd, write_buffer);
}

/* Reads pwm registers of a LTC681x daisy chain */
int8_t ltc681x_rdpwm(uint8_t total_ic,
					 uint8_t pwmReg, // The PWM Register to be written A or B
					 cell_asic ic[])
{
	const uint8_t BYTES_IN_REG = 8;
	uint8_t cmd[4];
	uint8_t read_buffer[256];
	int8_t pec_error = 0;
	uint16_t data_pec;
	uint16_t calc_pec;
	uint8_t c_ic = 0;

	if(pwmReg == 0)
	{
		cmd[0] = 0x00;
		cmd[1] = 0x22;
	}
	else
	{
		cmd[0] = 0x00;
		cmd[1] = 0x1E;
	}

	pec_error = ltc681x_read_68(total_ic, cmd, read_buffer);
	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(int byte = 0; byte < 8; byte++)
		{
			ic[c_ic].pwm.rx_data[byte] = read_buffer[byte + (8 * current_ic)];
		}

		calc_pec = ltc681x_pec15_calc(6, &read_buffer[8 * current_ic]);
		data_pec = read_buffer[7 + (8 * current_ic)] | (read_buffer[6 + (8 * current_ic)] << 8);
		if(calc_pec != data_pec)
		{
			ic[c_ic].pwm.rx_pec_match = 1;
		}
		else
			ic[c_ic].pwm.rx_pec_match = 0;
	}
	return pec_error;
}

/*  Write the LTC681x Sctrl register */
void ltc681x_wrsctrl(uint8_t total_ic,
					 uint8_t sctrl_reg, // The Sctrl Register to be written A or B
					 cell_asic *ic)
{
	uint8_t cmd[2];
	uint8_t write_buffer[256];
	uint8_t write_count = 0;
	uint8_t c_ic = 0;
	if(sctrl_reg == 0)
	{
		cmd[0] = 0x00;
		cmd[1] = 0x14;
	}
	else
	{
		cmd[0] = 0x00;
		cmd[1] = 0x1C;
	}

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(uint8_t data = 0; data < 6; data++)
		{
			write_buffer[write_count] = ic[c_ic].sctrl.tx_data[data];
			write_count++;
		}
	}
	ltc681x_write_68(total_ic, cmd, write_buffer);
}

/*  Reads sctrl registers of a LTC681x daisy chain */
int8_t ltc681x_rdsctrl(uint8_t total_ic,
					   uint8_t sctrl_reg, // The Sctrl Register to be written A or B
					   cell_asic *ic)
{
	uint8_t cmd[4];
	uint8_t read_buffer[256];
	int8_t pec_error = 0;
	uint16_t data_pec;
	uint16_t calc_pec;
	uint8_t c_ic = 0;

	if(sctrl_reg == 0)
	{
		cmd[0] = 0x00;
		cmd[1] = 0x16;
	}
	else
	{
		cmd[0] = 0x00;
		cmd[1] = 0x1E;
	}

	pec_error = ltc681x_read_68(total_ic, cmd, read_buffer);

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(int byte = 0; byte < 8; byte++)
		{
			ic[c_ic].sctrl.rx_data[byte] = read_buffer[byte + (8 * current_ic)];
		}

		calc_pec = ltc681x_pec15_calc(6, &read_buffer[8 * current_ic]);
		data_pec = read_buffer[7 + (8 * current_ic)] | (read_buffer[6 + (8 * current_ic)] << 8);
		if(calc_pec != data_pec)
		{
			ic[c_ic].sctrl.rx_pec_match = 1;
		}
		else
			ic[c_ic].sctrl.rx_pec_match = 0;
	}
	return pec_error;
}

/* Start Sctrl data communication. This command will start the sctrl pulse communication over the S-pins */
void ltc681x_stsctrl(void)
{
	uint8_t cmd[4];
	uint16_t cmd_pec;

	cmd[0] = 0x00;
	cmd[1] = 0x19;
	cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);

	CS_L;
	spi_tx(cmd, 4);
	CS_H;
	delay_us(2);
}

// The command clears the Sctrl registers and initializes all values to 0. The register will read back hexadecimal 0x00 after the command is sent.
void ltc681x_clrsctrl(void)
{
	uint8_t cmd[2] = {0x00, 0x18};
	ltc681x_cmd_68(cmd);
}

/* Writes the comm register */
void ltc681x_wrcomm(uint8_t total_ic, cell_asic ic[])
{
	uint8_t cmd[2] = {0x07, 0x21};
	uint8_t write_buffer[256];
	uint8_t write_count = 0;
	uint8_t c_ic = 0;
	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(uint8_t data = 0; data < 6; data++)
		{
			write_buffer[write_count] = ic[c_ic].com.tx_data[data];
			write_count++;
		}
	}
	ltc681x_write_68(total_ic, cmd, write_buffer);
}

/* Reads COMM registers of a LTC681x daisy chain */
int8_t ltc681x_rdcomm(uint8_t total_ic, cell_asic ic[])
{
	uint8_t cmd[2] = {0x07, 0x22};
	uint8_t read_buffer[256];
	int8_t pec_error = 0;
	uint16_t data_pec;
	uint16_t calc_pec;
	uint8_t c_ic = 0;

	pec_error = ltc681x_read_68(total_ic, cmd, read_buffer);

	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		if(ic->isospi_reverse == false)
		{
			c_ic = current_ic;
		}
		else
		{
			c_ic = total_ic - current_ic - 1;
		}

		for(int byte = 0; byte < 8; byte++)
		{
			ic[c_ic].com.rx_data[byte] = read_buffer[byte + (8 * current_ic)];
		}

		calc_pec = ltc681x_pec15_calc(6, &read_buffer[8 * current_ic]);
		data_pec = read_buffer[7 + (8 * current_ic)] | (read_buffer[6 + (8 * current_ic)] << 8);
		ic[c_ic].com.rx_pec_match = calc_pec != data_pec ? 1 : 0;
	}

	return pec_error;
}

/* Shifts data in COMM register out over LTC681x SPI/I2C port */
void ltc681x_stcomm(uint8_t len) // Length of data to be transmitted
{
	uint8_t cmd[4];
	cmd[0] = 0x07;
	cmd[1] = 0x23;
	uint16_t cmd_pec = ltc681x_pec15_calc(2, cmd);
	cmd[2] = (uint8_t)(cmd_pec >> 8);
	cmd[3] = (uint8_t)(cmd_pec);

	CS_L;
	spi_tx(cmd, 4);
	uint8_t dummy = 0xFF;
	for(int i = 0; i < len * 3; i++)
	{
		spi_tx(&dummy, 1);
	}
	CS_H;
	delay_us(2);
}

/* Helper function that increments PEC counters */
void ltc681x_check_pec(uint8_t total_ic,
					   uint8_t reg, // Type of Register
					   cell_asic *ic)
{
	switch(reg)
	{
	case LTC681x_REG_CFGR:
		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{
			ic[current_ic].crc_count.pec_count = ic[current_ic].crc_count.pec_count + ic[current_ic].config.rx_pec_match;
			ic[current_ic].crc_count.cfgr_pec = ic[current_ic].crc_count.cfgr_pec + ic[current_ic].config.rx_pec_match;
		}
		break;

	case LTC681x_REG_CFGRB:
		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{
			ic[current_ic].crc_count.pec_count = ic[current_ic].crc_count.pec_count + ic[current_ic].configb.rx_pec_match;
			ic[current_ic].crc_count.cfgr_pec = ic[current_ic].crc_count.cfgr_pec + ic[current_ic].configb.rx_pec_match;
		}
		break;
	case LTC681x_REG_CELL:
		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{
			for(int i = 0; i < LTC681x_NUM_CV_REG; i++)
			{
				ic[current_ic].crc_count.pec_count = ic[current_ic].crc_count.pec_count + ic[current_ic].cells.pec_match[i];
				ic[current_ic].crc_count.cell_pec[i] = ic[current_ic].crc_count.cell_pec[i] + ic[current_ic].cells.pec_match[i];
			}
		}
		break;
	case LTC681x_REG_AUX:
		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{
			for(int i = 0; i < LTC681x_NUM_GPIO_REG; i++)
			{
				ic[current_ic].crc_count.pec_count = ic[current_ic].crc_count.pec_count + (ic[current_ic].aux.pec_match[i]);
				ic[current_ic].crc_count.aux_pec[i] = ic[current_ic].crc_count.aux_pec[i] + (ic[current_ic].aux.pec_match[i]);
			}
		}

		break;
	case LTC681x_REG_STAT:
		for(int current_ic = 0; current_ic < total_ic; current_ic++)
		{

			for(int i = 0; i < LTC681x_NUM_STAT_REG - 1; i++)
			{
				ic[current_ic].crc_count.pec_count = ic[current_ic].crc_count.pec_count + ic[current_ic].stat.pec_match[i];
				ic[current_ic].crc_count.stat_pec[i] = ic[current_ic].crc_count.stat_pec[i] + ic[current_ic].stat.pec_match[i];
			}
		}
		break;
	default: break;
	}
}

/* Helper Function to reset PEC counters */
void ltc681x_reset_crc_count(uint8_t total_ic, cell_asic *ic)
{
	for(int current_ic = 0; current_ic < total_ic; current_ic++)
	{
		ic[current_ic].crc_count.pec_count = 0;
		ic[current_ic].crc_count.cfgr_pec = 0;
		for(int i = 0; i < 6; i++)
		{
			ic[current_ic].crc_count.cell_pec[i] = 0;
		}
		for(int i = 0; i < 4; i++)
		{
			ic[current_ic].crc_count.aux_pec[i] = 0;
		}
		for(int i = 0; i < 2; i++)
		{
			ic[current_ic].crc_count.stat_pec[i] = 0;
		}
	}
}

/* Helper function to initialize CFG variables */
void ltc681x_init_cfg(uint8_t total_ic, cell_asic *ic)
{
	for(uint8_t current_ic = 0; current_ic < total_ic; current_ic++)
	{
		for(int j = 0; j < 6; j++)
		{
			ic[current_ic].config.tx_data[j] = 0;
		}
	}
}

/* Helper function to set ltc681x_CFGR variable */
void ltc681x_set_cfgr(uint8_t nIC, // Current IC
					  cell_asic *ic,
					  bool refon,	// The REFON bit
					  bool adcopt,	// The ADCOPT bit
					  bool gpio[5], // The GPIO bits
					  bool dcc[12], // The DCC bits
					  bool dcto[4], // The Dcto bits
					  uint16_t uv,	// The UV value
					  uint16_t ov	// The OV value
)
{
	ltc681x_set_cfgr_refon(nIC, ic, refon);
	ltc681x_set_cfgr_adcopt(nIC, ic, adcopt);
	ltc681x_set_cfgr_gpio(nIC, ic, gpio);
	ltc681x_set_cfgr_dis(nIC, ic, dcc);
	ltc681x_set_cfgr_dcto(nIC, ic, dcto);
	ltc681x_set_cfgr_uv(nIC, ic, uv);
	ltc681x_set_cfgr_ov(nIC, ic, ov);
}

/* Helper function to set the REFON bit */
void ltc681x_set_cfgr_refon(uint8_t nIC, cell_asic *ic, bool refon)
{
	if(refon)
		ic[nIC].config.tx_data[0] = ic[nIC].config.tx_data[0] | 0x04;
	else
		ic[nIC].config.tx_data[0] = ic[nIC].config.tx_data[0] & 0xFB;
}

/* Helper function to set the ADCOPT bit */
void ltc681x_set_cfgr_adcopt(uint8_t nIC, cell_asic *ic, bool adcopt)
{
	if(adcopt)
		ic[nIC].config.tx_data[0] = ic[nIC].config.tx_data[0] | 0x01;
	else
		ic[nIC].config.tx_data[0] = ic[nIC].config.tx_data[0] & 0xFE;
}

/* Helper function to set GPIO bits */
void ltc681x_set_cfgr_gpio(uint8_t nIC, cell_asic *ic, bool gpio[5])
{
	for(int i = 0; i < 5; i++)
	{
		if(gpio[i])
			ic[nIC].config.tx_data[0] = ic[nIC].config.tx_data[0] | (0x01 << (i + 3));
		else
			ic[nIC].config.tx_data[0] = ic[nIC].config.tx_data[0] & (~(0x01 << (i + 3)));
	}
}

/* Helper function to control discharge */
void ltc681x_set_cfgr_dis(uint8_t nIC, cell_asic *ic, bool dcc[12])
{
	for(int i = 0; i < 8; i++)
	{
		if(dcc[i])
			ic[nIC].config.tx_data[4] = ic[nIC].config.tx_data[4] | (0x01 << i);
		else
			ic[nIC].config.tx_data[4] = ic[nIC].config.tx_data[4] & (~(0x01 << i));
	}
	for(int i = 0; i < 4; i++)
	{
		if(dcc[i + 8])
			ic[nIC].config.tx_data[5] = ic[nIC].config.tx_data[5] | (0x01 << i);
		else
			ic[nIC].config.tx_data[5] = ic[nIC].config.tx_data[5] & (~(0x01 << i));
	}
}

/* Helper function to control discharge time value */
void ltc681x_set_cfgr_dcto(uint8_t nIC, cell_asic *ic, bool dcto[4])
{
	for(int i = 0; i < 4; i++)
	{
		if(dcto[i])
			ic[nIC].config.tx_data[5] = ic[nIC].config.tx_data[5] | (0x01 << (i + 4));
		else
			ic[nIC].config.tx_data[5] = ic[nIC].config.tx_data[5] & (~(0x01 << (i + 4)));
	}
}

/* Helper Function to set UV value in CFG register */
void ltc681x_set_cfgr_uv(uint8_t nIC, cell_asic *ic, uint16_t uv)
{
	uint16_t tmp = (uv / 16) - 1;
	ic[nIC].config.tx_data[1] = 0x00FF & tmp;
	ic[nIC].config.tx_data[2] = ic[nIC].config.tx_data[2] & 0xF0;
	ic[nIC].config.tx_data[2] = ic[nIC].config.tx_data[2] | ((0x0F00 & tmp) >> 8);
}

/* Helper function to set OV value in CFG register */
void ltc681x_set_cfgr_ov(uint8_t nIC, cell_asic *ic, uint16_t ov)
{
	uint16_t tmp = (ov / 16);
	ic[nIC].config.tx_data[3] = 0x00FF & (tmp >> 4);
	ic[nIC].config.tx_data[2] = ic[nIC].config.tx_data[2] & 0x0F;
	ic[nIC].config.tx_data[2] = ic[nIC].config.tx_data[2] | ((0x000F & tmp) << 4);
}

/* Helper function to set discharge bit in CFG register */
void ltc681x_set_discharge(int cell, // cell to be discharged [0-11]
						   bool en,
						   uint8_t i,	  // IC
						   cell_asic *ic) // A two dimensional array that will store the data
{
	if(en)
	{
		if(cell < 8)
		{
			ic[i].config.tx_data[4] |= (1 << cell);
		}
		else if(cell < 12)
		{
			ic[i].config.tx_data[5] |= (1 << (cell - 8));
		}
	}
	else
	{
		if(cell < 8)
		{
			ic[i].config.tx_data[4] &= ~(1 << cell);
		}
		else if(cell < 12)
		{
			ic[i].config.tx_data[5] &= ~(1 << (cell - 8));
		}
	}
}

/* Helper function to set pwm in PWM register */
void ltc681x_set_pwm(uint8_t pwm, // PWM value: [0-15]
					 int cell,	  // cell to be discharged [0-11]
					 uint8_t i, cell_asic *ic)
{
	if(cell < LTC681x_NUM_CH) ic[i].pwm.tx_data[cell >> 1] = (ic[i].pwm.tx_data[cell >> 1] & ((cell & 1) ? 0x0F : 0xF0)) | ((pwm & 0xF) << ((cell & 1) ? 4 : 0));
}
