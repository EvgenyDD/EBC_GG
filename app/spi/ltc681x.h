#ifndef LTC681X_H
#define LTC681X_H

#include <stdbool.h>
#include <stdint.h>

#define LTC681x_MD_422HZ_1KHZ 0
#define LTC681x_MD_27KHZ_14KHZ 1
#define LTC681x_MD_7KHZ_3KHZ 2
#define LTC681x_MD_26HZ_2KHZ 3

#define LTC681x_ADC_OPT_ENABLED 1
#define LTC681x_ADC_OPT_DISABLED 0

#define LTC681x_CELL_CH_ALL 0
#define LTC681x_CELL_CH_1and7 1
#define LTC681x_CELL_CH_2and8 2
#define LTC681x_CELL_CH_3and9 3
#define LTC681x_CELL_CH_4and10 4
#define LTC681x_CELL_CH_5and11 5
#define LTC681x_CELL_CH_6and12 6

#define LTC681x_SELFTEST_1 1
#define LTC681x_SELFTEST_2 2

#define LTC681x_AUX_CH_ALL 0
#define LTC681x_AUX_CH_GPIO1 1
#define LTC681x_AUX_CH_GPIO2 2
#define LTC681x_AUX_CH_GPIO3 3
#define LTC681x_AUX_CH_GPIO4 4
#define LTC681x_AUX_CH_GPIO5 5
#define LTC681x_AUX_CH_VREF2 6

#define LTC681x_STAT_CH_ALL 0
#define LTC681x_STAT_CH_SOC 1
#define LTC681x_STAT_CH_ITEMP 2
#define LTC681x_STAT_CH_VREGA 3
#define LTC681x_STAT_CH_VREGD 4

#define LTC681x_DCP_DISABLED 0
#define LTC681x_DCP_ENABLED 1

#define LTC681x_PULL_UP_CURRENT 1
#define LTC681x_PULL_DOWN_CURRENT 0

#define LTC681x_RX_BYTE 8

#define LTC681x_REG_CELL 1
#define LTC681x_REG_AUX 2
#define LTC681x_REG_STAT 3
#define LTC681x_REG_CFGR 0
#define LTC681x_REG_CFGRB 4

// ===========================
#define LTC681x_NUM_CH 12
#define LTC681x_NUM_STAT_CH 4
#define LTC681x_NUM_AUX_CH 6
#define LTC681x_NUM_CV_REG 4   // cell voltage register count
#define LTC681x_NUM_GPIO_REG 2 // number of aux register
#define LTC681x_NUM_STAT_REG 3 // number of status register

/*! Cell Voltage data structure. */
typedef struct
{
	uint16_t c_codes[18]; //!< Cell Voltage Codes
	uint8_t pec_match[6]; //!< If a PEC error was detected during most recent read cmd
} ltc681x_cv_t;

/*! LTC681x_REG_AUX Reg Voltage Data structure */
typedef struct
{
	uint16_t a_codes[9];  //!< Aux Voltage Codes
	uint8_t pec_match[4]; //!< If a PEC error was detected during most recent read cmd
} ltc681x_ax_t;

/*! Status Reg data structure. */
typedef struct
{
	uint16_t stat_codes[4]; //!< Status codes.
	uint8_t flags[3];		//!< Byte array that contains the uv/ov flag data
	uint8_t mux_fail[1];	//!< Mux self test status flag
	uint8_t thsd[1];		//!< Thermal shutdown status
	uint8_t pec_match[2];	//!< If a PEC error was detected during most recent read cmd
} ltc681x_st_t;

/*! IC register structure. */
typedef struct
{
	uint8_t tx_data[6];	  //!< Stores data to be transmitted
	uint8_t rx_data[8];	  //!< Stores received data
	uint8_t rx_pec_match; //!< If a PEC error was detected during most recent read cmd
} ltc681x_ic_reg_t;

/*! PEC error counter structure. */
typedef struct
{
	uint16_t pec_count;	  //!< Overall PEC error count
	uint16_t cfgr_pec;	  //!< Configuration register data PEC error count
	uint16_t cell_pec[6]; //!< Cell voltage register data PEC error count
	uint16_t aux_pec[4];  //!< Aux register data PEC error count
	uint16_t stat_pec[2]; //!< Status register data PEC error count
} ltc681x_pec_counter_t;

/*! Cell variable structure */
typedef struct
{
	ltc681x_ic_reg_t config;
	ltc681x_ic_reg_t configb;
	ltc681x_cv_t cells;
	ltc681x_ax_t aux;
	ltc681x_st_t stat;
	ltc681x_ic_reg_t com;
	ltc681x_ic_reg_t pwm;
	ltc681x_ic_reg_t pwmb;
	ltc681x_ic_reg_t sctrl;
	ltc681x_ic_reg_t sctrlb;
	uint8_t sid[6];
	bool isospi_reverse;
	ltc681x_pec_counter_t crc_count;

	uint16_t adc_pu[LTC681x_NUM_CH];
	uint16_t adc_pd[LTC681x_NUM_CH];
} cell_asic;

void ltc681x_wakeup_idle(uint8_t total_ic);	 // Wake isoSPI up from IDlE state and enters the READY state
void ltc681x_wakeup_sleep(uint8_t total_ic); // Wake the LTC681x from the sleep state
void ltc681x_cmd_68(uint8_t tx_cmd[2]);		 // Sends a command to the BMS IC. This code will calculate the PEC code for the transmitted command

// Writes an array of data to the daisy chain
void ltc681x_write_68(uint8_t total_ic,
					  uint8_t tx_cmd[2], //!< 2 byte array containing the BMS command to be sent
					  uint8_t data[]);	 //!< Array containing the data to be written to the BMS ICs

// Issues a command onto the daisy chain and reads back 6*total_ic data in the rx_data array
int8_t ltc681x_read_68(uint8_t total_ic,
					   uint8_t tx_cmd[2], //!< 2 byte array containing the BMS command to be sent
					   uint8_t *rx_data); //!< Array that the read back data will be stored in.

uint16_t ltc681x_pec15_calc(uint8_t len, uint8_t *data); // Calculates and returns the CRC15

/* Write the LTC681x CFGRA register
 This command will write the configuration registers of the LTC681xs connected in a daisy chain stack.
 The configuration is written in descending order so the last device's configuration is written first */
void ltc681x_wrcfg(uint8_t total_ic, cell_asic *ic);

/* Write the LTC681x LTC681x_REG_CFGRB register
 This command will write the configuration registers of the LTC681xs connected in a daisy chain stack.
 The configuration is written in descending order so the last device's configuration is written first */
void ltc681x_wrcfgb(uint8_t total_ic, cell_asic *ic);

// Reads the LTC681x CFGRA register
int8_t ltc681x_rdcfg(uint8_t total_ic, cell_asic *ic);

// Reads the LTC681x LTC681x_REG_CFGRB register
int8_t ltc681x_rdcfgb(uint8_t total_ic, cell_asic *ic);

/* Starts cell voltage conversion
 Starts ADC conversions of the LTC681x Cpin inputs.
 The type of ADC conversion executed can be changed by setting the following parameters: */
void ltc681x_adcv(uint8_t MD,  //!< ADC conversion Mode
				  uint8_t DCP, //!< Controls if Discharge is permitted during conversion
				  uint8_t CH); //!< Sets which Cell channels are converted

// Start a GPIO and Vref2 Conversion
void ltc681x_adax(uint8_t MD,	//!< ADC Conversion Mode
				  uint8_t CHG); //!< Sets which GPIO channels are converted

// Start a Status ADC Conversion
void ltc681x_adstat(uint8_t MD,	   //!< ADC Conversion Mode
					uint8_t CHST); //!< Sets which Stat channels are converted

// Starts cell voltage  and GPIO 1&2 conversion
void ltc681x_adcvax(uint8_t MD,	  //!< ADC Conversion Mode
					uint8_t DCP); //!< Controls if Discharge is permitted during conversion

// Starts cell voltage and SOC conversion
void ltc681x_adcvsc(uint8_t MD,	  //!< ADC Conversion Mode
					uint8_t DCP); //!< Controls if Discharge is permitted during conversion

/* Reads and parses the LTC681x cell voltage registers.
 The function is used to read the cell codes of the LTC681x.
 This function will send the requested read commands parse the data and store the cell voltages in the cell_asic structure */
int8_t ltc681x_rdcv(uint8_t reg,	  //!< Controls which cell voltage register is read back.
					uint8_t total_ic, //!< The number of ICs in the system
					cell_asic *ic);	  //!< Array of the parsed cell codes

/* Reads and parses the LTC681x auxiliary registers.
 The function is used to read the  parsed GPIO codes of the LTC681x.
 This function will send the requested read commands parse the data and store the gpio voltages in the cell_asic structure */
int8_t ltc681x_rdaux(uint8_t reg,	   //!< Determines which GPIO voltage register is read back.
					 uint8_t total_ic, //!< the number of ICs in the system
					 cell_asic *ic);   //!<  Array of the parsed aux codes

/* Reads and parses the LTC681x stat registers.
 The function is used to read the  parsed status codes of the LTC681x.
 This function will send the requested read commands parse the data and store the status voltages in the cell_asic structure */
int8_t ltc681x_rdstat(uint8_t reg,		//!< Determines which Stat  register is read back.
					  uint8_t total_ic, //!< The number of ICs in the system
					  cell_asic *ic);	//!< Array of the parsed stat codes

// Reads the raw cell voltage register data
void ltc681x_rdcv_reg(uint8_t reg,		//!< Determines which cell voltage register is read back
					  uint8_t total_ic, //!< The number of ICs in the
					  uint8_t *data);	//!< An array of the unparsed cell codes

/* Read the raw data from the LTC681x auxiliary register
 The function reads a single GPIO voltage register and stores the read data in the *data point as a byte array.
 This function is rarely used outside of the ltc681x_rdaux() command */
void ltc681x_rdaux_reg(uint8_t reg,		 //!< Determines which GPIO voltage register is read back
					   uint8_t total_ic, //!< The number of ICs in the system
					   uint8_t *data);	 //!< Array of the unparsed auxiliary codes

/* Read the raw data from the LTC681x stat register
 The function reads a single Status register and stores the read data in the *data point as a byte array.
 This function is rarely used outside of the ltc681x_rdstat() command */
void ltc681x_rdstat_reg(uint8_t reg,	  //!< Determines which stat register is read back
						uint8_t total_ic, //!< The number of ICs in the system
						uint8_t *data);	  //!< Array of the unparsed stat codes

// Helper function that parses voltage measurement registers
int8_t parse_cells(uint8_t current_ic,	 //!< Current IC
				   uint8_t cell_reg,	 //!< Type of register
				   uint8_t cell_data[],	 //!< Unparsed data
				   uint16_t *cell_codes, //!< Parsed data
				   uint8_t *ic_pec);	 //!< PEC error

/* Sends the poll ADC command
 @returns uint8_t adc_state 1 byte read back after a pladc command. If the byte is not 0xFF ADC conversion has completed */
uint8_t ltc681x_pladc(void);

/* blocking until the ADC has finished it's conversion
  @returns uint32_t counter The approximate time it took for the ADC function to complete */
uint32_t ltc681x_pollAdc(void);

/* Clears the LTC681x Cell voltage registers
 The command clears the cell voltage registers and initializes all values to 1.
 The register will read back hexadecimal 0xFF after the command is sent */
void ltc681x_clrcell(void);

/* Clears the LTC681x Auxiliary registers
 The command clears the Auxiliary registers and initializes all values to 1.
 The register will read back hexadecimal 0xFF after the command is sent */
void ltc681x_clraux(void);

/* Clears the LTC681x Stat registers
 The command clears the Stat registers and initializes all values to 1.
 The register will read back hexadecimal 0xFF after the command is sent */
void ltc681x_clrstat(void);

/* Starts the Mux Decoder diagnostic self test
 Running this command will start the Mux Decoder Diagnostic Self Test
 This test takes roughly 1ms to complete. The MUXFAIL bit will be updated,
 the bit will be set to 1 for a failure and 0 if the test has been passed */
void ltc681x_diagn(void);

// Starts cell voltage self test conversion
void ltc681x_cvst(uint8_t MD,  //!< ADC Conversion Mode
				  uint8_t ST); //!<  Sets if self test 1 or 2 is run

// Start an Auxiliary Register Self Test Conversion
void ltc681x_axst(uint8_t MD,  //!< ADC Conversion Mode
				  uint8_t ST); //!< Sets if self test 1 or 2 is run

// Start a Status Register Self Test Conversion
void ltc681x_statst(uint8_t MD,	 //!< ADC Conversion Mode
					uint8_t ST); //!< Sets if self test 1 or 2 is run

// Starts cell voltage overlap conversion
void ltc681x_adol(uint8_t MD,	//!< ADC Conversion Mode
				  uint8_t DCP); //!< Discharge permitted during conversion

// Start an GPIO Redundancy test
void ltc681x_adaxd(uint8_t MD,	 //!< ADC Conversion Mode
				   uint8_t CHG); //!< Sets which GPIO channels are converted

// Start a Status register redundancy test Conversion
void ltc681x_adstatd(uint8_t MD,	//!< ADC Mode
					 uint8_t CHST); //!< Sets which Status channels are converted

// Helper function that runs the ADC Self Tests
int16_t ltc681x_run_cell_adc_st(uint8_t adc_reg, //!< Type of register
								uint8_t total_ic,
								cell_asic *ic,
								uint8_t md,	  //!< ADC Mode
								bool adcopt); //!< ADCOPT bit in the configuration register

/* Self Test Helper Function
 @return uint16_t test_pattern returns the register data pattern for a given ADC MD and Self test */
uint16_t ltc681x_st_lookup(uint8_t MD,	 //!< ADC Mode
						   uint8_t ST,	 //!< Self Test
						   bool adcopt); //!< ADCOPT bit in the configuration register

// Helper Function that runs the ADC Overlap test
uint16_t ltc681x_run_adc_overlap(uint8_t total_ic, cell_asic *ic);

/* Helper function that runs the ADC Digital Redundancy commands and checks output for errors */
int16_t ltc681x_run_adc_redundancy_st(uint8_t adc_mode, //!< ADC Mode
									  uint8_t adc_reg,	//!< Type of register
									  uint8_t total_ic,
									  cell_asic *ic);

// Start an open wire Conversion
void ltc681x_adow(uint8_t MD,	//!< ADC Conversion Mode
				  uint8_t PUP,	//!< Pull up/Pull down current
				  uint8_t CH,	//!< Channels
				  uint8_t DCP); //!< Discharge Permit

// Start GPIOs open wire ADC conversion
void ltc681x_axow(uint8_t MD,	//!< ADC Mode
				  uint8_t PUP); //!< Pull up/Pull down current

// Helper function that runs the datasheet algorithm for open wire for single cell detection
void ltc681x_get_openwire_pu_pd(uint8_t total_ic, cell_asic *ic);

// Runs open wire for GPIOs
void ltc681x_run_gpio_openwire(uint8_t total_ic, cell_asic *ic);

// Helper Function to clear DCC bits in the LTC681x_REG_CFGR Registers
void ltc681x_clear_discharge(uint8_t total_ic, cell_asic *ic);

/* Write the LTC681x PWM register
 This command will write the pwm registers of the LTC681x connected in a daisy chain stack.
 The pwm is written in descending order so the last device's pwm is written first */
void ltc681x_wrpwm(uint8_t total_ic,
				   uint8_t pwmReg, //!< The PWM Register to be written
				   cell_asic *ic);

// Reads pwm registers of a LTC681x daisy chain
int8_t ltc681x_rdpwm(uint8_t total_ic,
					 uint8_t pwmReg, //!< The PWM Register to be written A or B
					 cell_asic *ic); //!< A two dimensional array that will store the read data

// Write the LTC681x Sctrl register
void ltc681x_wrsctrl(uint8_t total_ic,
					 uint8_t sctrl_reg, //!< The Sctrl Register to be written A or B
					 cell_asic *ic);

// Reads sctrl registers of a LTC681x daisy chain
int8_t ltc681x_rdsctrl(uint8_t total_ic,
					   uint8_t sctrl_reg, //!< The Sctrl Register to be written A or B
					   cell_asic *ic);

// Start Sctrl data communication. This command will start the sctrl pulse communication over the pins
void ltc681x_stsctrl(void);

/* Clears the LTC681x SCTRL registers
 The command clears the SCTRL registers and initializes all values to 0.
 The register will read back hexadecimal 0x00 after the command is sent */
void ltc681x_clrsctrl(void);

/* Write the LTC681x COMM register
 This command will write the comm registers of the LTC681x connected in a daisy chain stack.
 The comm is written in descending order so the last device's configuration is written first */
void ltc681x_wrcomm(uint8_t total_ic, cell_asic *ic);

// Reads comm registers of a LTC681x daisy chain
int8_t ltc681x_rdcomm(uint8_t total_ic, cell_asic *ic);

// Issues a stcomm command and clocks data out of the COMM register
void ltc681x_stcomm(uint8_t len); //!< Length of data to be transmitted

// Helper Function that counts overall PEC errors and register/IC PEC errors
void ltc681x_check_pec(uint8_t total_ic,
					   uint8_t reg, //!< Type of register
					   cell_asic *ic);

// Helper Function that resets the PEC error counters
void ltc681x_reset_crc_count(uint8_t total_ic, cell_asic *ic);

// Helper Function to initialize the LTC681x_REG_CFGR data structures
void ltc681x_init_cfg(uint8_t total_ic, cell_asic *ic);

// Helper function to set appropriate bits in LTC681x_REG_CFGR register based on bit function
void ltc681x_set_cfgr(uint8_t nIC, //!< Current IC
					  cell_asic *ic,
					  bool refon,	//!< The REFON bit
					  bool adcopt,	//!< The ADCOPT bit
					  bool gpio[5], //!< The GPIO bits
					  bool dcc[12], //!< The DCC bits
					  uint8_t dcto, //!< The DCTO bits
					  uint16_t uv,	//!< The UV value
					  uint16_t ov	//!< The OV value
);

// Helper function to turn the REFON bit HIGH or LOW
void ltc681x_set_cfgr_refon(uint8_t nIC, //!< Current IC
							cell_asic *ic,
							bool refon //!< The REFON bit
);

// Helper function to turn the ADCOPT bit HIGH or LOW
void ltc681x_set_cfgr_adcopt(uint8_t nIC, //!< Current IC
							 cell_asic *ic,
							 bool adcopt //!< The ADCOPT bit
);

// Helper function to turn the GPIO bits HIGH or LOW
void ltc681x_set_cfgr_gpio(uint8_t nIC, //!< Current IC
						   cell_asic *ic,
						   bool gpio[5] //!< The GPIO bits
);

// Helper function to turn the DCC bits HIGH or LOW
void ltc681x_set_cfgr_dis(uint8_t nIC, //!< Current IC
						  cell_asic *ic,
						  bool dcc[12] //!< The DCC bits
);

// Helper function to control discharge time value
void ltc681x_set_cfgr_dcto(uint8_t nIC, //!< Current IC
						   cell_asic *ic,
						   uint8_t dcto //!< The DCTO value
);

// Helper function to set uv field in CFGRA register
void ltc681x_set_cfgr_uv(uint8_t nIC, //!< Current IC
						 cell_asic *ic,
						 uint16_t uv //!< The UV value
);

// Helper function to set ov field in CFGRA register
void ltc681x_set_cfgr_ov(uint8_t nIC, //!< Current IC
						 cell_asic *ic,
						 uint16_t ov //!< The OV value
);

void ltc681x_set_discharge(uint8_t cell, bool en, uint8_t i, cell_asic *ic);
void ltc681x_set_pwm(uint8_t pwm, int cell, uint8_t i, cell_asic *ic);

#endif // LTC681X_H