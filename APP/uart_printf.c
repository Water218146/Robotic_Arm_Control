#include "uart_printf.h"

static volatile bool my_printf_tx_done = false;

int my_printf(const uart_instance_t *uart, const char *format,...)
{
	char buffer[512];
	va_list arg;
	int len;
	fsp_err_t err;

	va_start(arg, format);
	len = vsnprintf(buffer, sizeof(buffer), format, arg);
	va_end(arg);
	
	if(len<=0)
	{
		return len;
	}
	
	if(len >= (int)sizeof(buffer))
	{
		len = sizeof(buffer) - 1;
	}
	
	my_printf_tx_done = false;
	
	err = uart->p_api->write(uart->p_ctrl, (uint8_t *)buffer, (uint32_t)len);
	if(FSP_SUCCESS != err)
	{
		return -1;
	}
	
	while(!my_printf_tx_done)
	{
		/* 等待发送完成 */
	}
	return len;
}

void my_printf_callback(uart_callback_args_t *p_args)
{
	if (p_args->event == UART_EVENT_TX_COMPLETE)
	{
			my_printf_tx_done = true;
	}
}