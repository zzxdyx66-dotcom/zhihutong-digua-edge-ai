/*
 * wifi_task.h
 *
 *  Created on: 2026年1月29日
 *      Author: User
 */

#ifndef APPLICATIONS_WIFI_TASK_H_
#define APPLICATIONS_WIFI_TASK_H_

/* 初始化 WiFi 模块 (TCP Client) */
int wifi_module_init(void);

/* 发送传感器数据 */
void wifi_send_data(float temp, float flow, float volume);

#endif /* APPLICATIONS_WIFI_TASK_H_ */
