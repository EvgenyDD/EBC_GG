#include "uart_common.h"
#include "platform.h"
#include "stm32f10x.h"
#include <stdarg.h>
#include <stdio.h>

static char buf_print[1024];

void uart_common_init(void)
{
	// A2 tx
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	GPIO_InitStruct.GPIO_Pin = GPIO_Pin_2;
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AF_PP;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStruct);

	RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

	USART_InitTypeDef USART_InitStructure = {0};
	USART_InitStructure.USART_BaudRate = 115200;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Tx;
	USART_Init(USART2, &USART_InitStructure);
	USART_Cmd(USART2, ENABLE);
}

void uart_tx(const uint8_t *data, uint32_t len)
{
	for(uint32_t i = 0; i < len; i++)
	{
		while(USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET)
			;
		USART_SendData(USART2, data[i]);
	}
}

#include "CANopen.h"
extern CO_t *CO;

void uart_print(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	int len = vsnprintf(buf_print, sizeof(buf_print), format, args);
	va_end(args);
	uart_tx((uint8_t *)buf_print, (uint32_t)len);
	co_term_send(&CO->term, (uint8_t *)buf_print, (uint32_t)len);
}
