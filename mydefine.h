/*
 * mydefine.h
 *
 *  Created on: 2026年3月28日
 *      Author: Water21
 */

#ifndef MYDEFINE_H_
#define MYDEFINE_H_

/* 系统头文件 */
#include "hal_data.h"
#include "scheduler.h"
#include "bsp_systick.h"
#include "stdio.h"
#include "stdarg.h"
#include "string.h"
#include <stdbool.h>
/* APP */
#include "uart_printf.h"
#include "debug_uart_app.h"
#include "hmi_uart_app.h"
#include "pca9685_app.h"
#include "arm_control_app.h"
/* Components */
#include "ringbuffer.h"

/* 外部引用 */
extern volatile uint32_t g_tick;
#endif /* MYDEFINe_H_ */
