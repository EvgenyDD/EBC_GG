#include "adc.h"
#include "CANopen.h"
#include "OD.h"
#include "stm32f10x.h"

enum
{
	ADC_CH_T_MCU = 0,
	ADC_CH,
};

#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define CLIP(a, l, h) (MAX((MIN((a), (h))), (l)))

#define v_ref 3.3f
#define adc_max_cnt 4095.0f

adc_val_t adc_val = {0};

static volatile uint16_t adc_buf[ADC_CH];

void adc_init(void)
{
	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
	RCC_ADCCLKConfig(RCC_PCLK2_Div6);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &GPIO_InitStructure);

	ADC_InitTypeDef adc_struct;
	adc_struct.ADC_Mode = ADC_Mode_Independent;
	adc_struct.ADC_DataAlign = ADC_DataAlign_Right;
	adc_struct.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
	adc_struct.ADC_ScanConvMode = ENABLE;
	adc_struct.ADC_ContinuousConvMode = DISABLE;
	adc_struct.ADC_NbrOfChannel = ADC_CH;
	ADC_Init(ADC1, &adc_struct);

	ADC_RegularChannelConfig(ADC1, ADC_Channel_TempSensor, 1, ADC_SampleTime_239Cycles5);

	DMA_DeInit(DMA1_Channel1);
	DMA_InitTypeDef dma_struct;
	dma_struct.DMA_PeripheralBaseAddr = (uint32_t)&ADC1->DR;
	dma_struct.DMA_MemoryBaseAddr = (uint32_t)adc_buf;
	dma_struct.DMA_DIR = DMA_DIR_PeripheralSRC;
	dma_struct.DMA_BufferSize = ADC_CH;
	dma_struct.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
	dma_struct.DMA_MemoryInc = DMA_MemoryInc_Enable;
	dma_struct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
	dma_struct.DMA_MemoryDataSize = DMA_MemoryDataSize_HalfWord;
	dma_struct.DMA_Mode = DMA_Mode_Normal;
	dma_struct.DMA_Priority = DMA_Priority_Medium;
	dma_struct.DMA_M2M = DMA_M2M_Disable;
	DMA_Init(DMA1_Channel1, &dma_struct);
	DMA_Cmd(DMA1_Channel1, ENABLE);

	ADC_DMACmd(ADC1, ENABLE);
	ADC_Cmd(ADC1, ENABLE);

	ADC_TempSensorVrefintCmd(ENABLE);

	ADC_ResetCalibration(ADC1);
	while(ADC_GetResetCalibrationStatus(ADC1))
		;
	ADC_StartCalibration(ADC1);
	while(ADC_GetCalibrationStatus(ADC1))
		;

	adc_trig_conv();
}

void adc_trig_conv(void)
{
	ADC_SoftwareStartConvCmd(ADC1, ENABLE);
}

bool adc_track(void)
{
	bool upd = false;
	if(DMA1_Channel1->CNDTR == 0)
	{
		adc_val.t_mcu = (3575580 - adc_buf[ADC_CH_T_MCU] * 1874) / 1000;

		upd = true;

		DMA_Cmd(DMA1_Channel1, DISABLE);
		DMA1_Channel1->CNDTR = ADC_CH;
		DMA1_Channel1->CMAR = (uint32_t)adc_buf;
		DMA_Cmd(DMA1_Channel1, ENABLE);
		adc_trig_conv();
	}
	return upd;
}
