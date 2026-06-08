#include "hal_data.h"
#include "mydefine.h"
#include "debug_uart_app.h"

void hal_entry(void)
{
    systick_init_us(1000);
		debug_uart_init();
    my_printf(&g_debug_uart, "\r\nRA6M5 debug uart servo command test\r\n");
    my_printf(&g_debug_uart, "Please input: channel pulse_us\r\n");
	
		fsp_err_t err;

		err = hmi_uart_init();
		if (FSP_SUCCESS != err)
		{
				my_printf(&g_debug_uart, "hmi uart open failed: %d\r\n", err);
		}
		else
		{
				my_printf(&g_debug_uart, "hmi uart open ok\r\n");
		}

		err = pca9685_init();
		if (FSP_SUCCESS != err)
		{
				my_printf(&g_debug_uart, "PCA9685 i2c open failed: %d\r\n", err);
		}
		else
		{
				err = pca9685_quick_test();
				if (FSP_SUCCESS != err)
				{
						my_printf(&g_debug_uart, "PCA9685 quick test failed: %d\r\n", err);
				}
				else
				{
						err = arm_control_init();
						if (FSP_SUCCESS != err)
						{
								my_printf(&g_debug_uart, "arm control init failed: %d\r\n", err);
						}
						else
						{
								my_printf(&g_debug_uart, "arm control ready: %u servos\r\n", (unsigned int)ARM_SERVO_COUNT);
						}
				}
		}
		scheduler_init();
    while (1)
    {
        scheduler_run();
    }
}
