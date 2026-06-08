#include "scheduler.h"

typedef struct{
	void (*task_func)(void);
	uint32_t rate_ms;
	uint32_t last_ms;
}task_t;





static task_t scheduler_task[] = {
		{debug_uart_task,5,0},
		{hmi_uart_task,5,0},
		{arm_control_task,5,0},
};

uint8_t task_num = 0;

//调度器初始化
void scheduler_init()
{
	task_num = sizeof(scheduler_task) / sizeof(task_t);
}

//调度器执行
void scheduler_run()
{
	for(uint8_t i = 0;i < task_num; i++)
	{
		uint32_t now_time = g_tick;
		if(now_time - scheduler_task[i].last_ms >= scheduler_task[i].rate_ms)
		{
			scheduler_task[i].last_ms = now_time;
			scheduler_task[i].task_func();
		}
	}
}
