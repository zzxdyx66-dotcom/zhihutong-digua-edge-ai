/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-01-23     RT-Thread    first version
 */

#include <board.h>
#include <rtdevice.h>
#include <rtthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include <board.h>
#include <rtdevice.h>
#include <rtthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "sensor_module/ds18b20_driver.h" /* For DS18B20 */
#include "sensor_module/flow_driver.h"    /* For Flow Sensor */
#include "sensor_module/hx711_driver.h"   /* HX711 Framework */
#include "sensor_module/hx711_logic.h"    /* For hx711_get_remaining_volume */
#include "sensor_module/xkcy25_driver.h"  /* For XKCY-25 */
#include "tjc_module/tjc_task.h"
#include "uart_module/uart_task.h" /* For u1_printf */
#include "wifi_task.h"

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

/* Import u1_printf for debugging */
extern int u1_printf(const char *format, ...);

#include "control_module/heater_driver.h"
#include "control_module/pump_driver.h"
#include "control_module/system_control.h"


void update_display_volume()
{
    /* 首次进入时，用当前液量初始化显示基准 */  // 这里手动的将9 改为了8 方便后续的调试 
    if (last_displayed_vol > 8000.0f)
    {
        last_displayed_vol = current_vol;
    }
}


 /* AI辅助生成：OpenAI Codex（GPT-5），2026-04-13 */
int main(void) {
  /* Use u1_printf to verify main execution immediately */
  u1_printf(">>> MAIN FUNCTION START (u1_printf) <<<\r\n");

  /* 初始化 TJC 模块 */
  tjc_module_init();

  /* 初始化 HX711 模块 */
  hx711_module_init();
  /* 开机自动去皮 (读取10次平均值作为空瓶基准) */
  hx711_auto_tare();

  /* 初始化 DS18B20 */
  ds18b20_init();

  /* 初始化 液位传感器 (XKCY-25) */
  xkcy25_init();

  /* 初始化 流量传感器 (滴速) */
  flow_sensor_init();

  /* 初始化 加热棒 */
  heater_init();

  /* 初始化 蠕动泵 */
  pump_init();

  /* 初始化 系统控制 (PID) */
  sys_ctrl_init();

  /* 初始化 WiFi 模块 (TCP Client) - [调试暂时屏蔽] */
  wifi_module_init();

  rt_thread_mdelay(2000); /* Wait for sensor stability */

  /* 启动 PID 控制: 设置目标流速 60 dpm */
  /* Remove auto-start: Flow 0 (Real Mode) */
  // sys_ctrl_set_flow(60);

  int count = 1;

 /* AI辅助生成：OpenAI Codex（GPT-5），2026-04-13 */
static float last_displayed_vol = 9999.0f;

while (count++)
{
    sys_ctrl_update();

    int32_t raw_weight = hx711_read_raw();
    float current_temp = ds18b20_read_temp();
    float flow_rate = (float)sys_ctrl_get_display_flow();
    float pump_pwm = pump_get_pwm();
    float current_vol = hx711_get_remaining_volume();


    update_display_volume();

    /* 正常输液时，显示值尽量单向递减 */
    if (current_vol < last_displayed_vol)
    {
        last_displayed_vol = current_vol;
    }
    /* 若液量突然增加超过 10ml，认为重新挂瓶或补液 */
    else if (current_vol > last_displayed_vol + 10.0f)
    {
        last_displayed_vol = current_vol;
    }
    /* 其余轻微回升视为称重波动，保持原显示值 */

    if (count % 2 == 0)
    {
        tjc_update_data(sys_ctrl_get_target_flow(),
                        (int)flow_rate,
                        (int)sys_ctrl_get_target_temp(),
                        (int)current_temp,
                        sys_ctrl_get_total_volume(),
                        (int)last_displayed_vol,
                        sys_ctrl_get_remaining_time());
    }

    if (count % 3 == 0)
    {
        wifi_send_data(current_temp, flow_rate, last_displayed_vol);
    }

    rt_thread_mdelay(1000);
}


  return RT_EOK;
}
