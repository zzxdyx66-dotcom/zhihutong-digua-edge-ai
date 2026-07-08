/*
 * wifi_task.c
 *
 *  Created on: 2026年1月31日
 *      Author: User
 *      Description: ESP8266/32 Connect to OneNet (MQTT) via AT Commands
 */

#include "wifi_task.h"
#include "board.h"
#include "control_module/system_control.h"
#include <rtdevice.h>
#include <rtthread.h>
#include <stdlib.h>
#include <string.h>

/* #include "cJSON.h"  <- Not used, using custom parsing */
#include "control_module/system_control.h" /* For sys_ctrl_set_xxx */
#include "uart_module/uart_task.h"         /* For u1_printf */
#include <stdio.h>

/* OneNet Configuration (from User's successful test) */
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

#define MQTT_BROKER_URL "mqtts.heclouds.com"
#define MQTT_BROKER_PORT 1883
#define ONENET_PRODUCT_ID "YOUR_ONENET_PRODUCT_ID"
#define ONENET_DEVICE_NAME "YOUR_DEVICE_NAME"
#define ONENET_TOKEN "YOUR_ONENET_TOKEN"

#define WIFI_UART_NAME "uart3"
#define WIFI_UART_BAUD 115200

#define WIFI_THREAD_STACK_SIZE 4096
#define MAX_CMD_LEN 1024

static rt_device_t wifi_dev = RT_NULL;
static struct rt_semaphore wifi_rx_sem;
static struct rt_mutex wifi_tx_lock;

/* External variables to update */
float current_temp = 0.0f;
float current_flow = 0.0f;
float remaining_vol = 0.0f;

/* Static Command Strings */
const char string1[] = "AT+RST\r\n";
const char string2[] = "AT+CWMODE=1\r\n";
const char string3[] = "AT+CWDHCP=1,1\r\n";

static void at_send_cmd(const char *cmd, int len) {
  if (len <= 0)
    len = strlen(cmd);

  rt_mutex_take(&wifi_tx_lock, RT_WAITING_FOREVER);
  rt_device_write(wifi_dev, 0, cmd, len);
  rt_mutex_release(&wifi_tx_lock);

  rt_thread_mdelay(1000);
}

/* Callback for generic RX */
static rt_err_t wifi_rx_ind(rt_device_t dev, rt_size_t size) {
  rt_sem_release(&wifi_rx_sem);
  return RT_EOK;
}

static void wifi_entry(void *parameter) {
  char cmd_buf[MAX_CMD_LEN];
  int count = 0;

  rt_thread_mdelay(1000);

  /* 1. Reset */
  at_send_cmd(string1, sizeof(string1) - 1);
  rt_thread_mdelay(3000);

  /* 2. Mode */
  at_send_cmd(string2, sizeof(string2) - 1);
  at_send_cmd(string3, sizeof(string3) - 1);

  /* 3. Connect to WiFi */
  memset(cmd_buf, 0, sizeof(cmd_buf));
  sprintf(cmd_buf, "AT+CWJAP=\"%s\",\"%s\"\r\n", WIFI_SSID, WIFI_PASSWORD);
  at_send_cmd(cmd_buf, strlen(cmd_buf));

  rt_kprintf("Connecting to WiFi (8s)...\n");
  rt_thread_mdelay(8000);

  /* Check IP Status */
  at_send_cmd("AT+CIPSTATUS\r\n", -1);
  rt_thread_mdelay(1000);

  /* 4. MQTT User Config */
  memset(cmd_buf, 0, sizeof(cmd_buf));
  sprintf(cmd_buf, "AT+MQTTUSERCFG=0,1,\"%s\",\"%s\",\"%s\",0,0,\"\"\r\n",
          ONENET_DEVICE_NAME, ONENET_PRODUCT_ID, ONENET_TOKEN);
  at_send_cmd(cmd_buf, strlen(cmd_buf));
  rt_thread_mdelay(1000);

  /* 5. MQTT Connect */
  memset(cmd_buf, 0, sizeof(cmd_buf));
  sprintf(cmd_buf, "AT+MQTTCONN=0,\"%s\",%d,1\r\n", MQTT_BROKER_URL,
          MQTT_BROKER_PORT);
  at_send_cmd(cmd_buf, strlen(cmd_buf));
  rt_thread_mdelay(1000);

  /* 6. Subscribe to Topics */
  /* Topic 1: Property Set */
  memset(cmd_buf, 0, sizeof(cmd_buf));
  sprintf(cmd_buf, "AT+MQTTSUB=0,\"$sys/%s/%s/thing/property/set\",1\r\n",
          ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);
  at_send_cmd(cmd_buf, strlen(cmd_buf));
  rt_thread_mdelay(1000);

  /* Topic 2: Property Post Reply */
  memset(cmd_buf, 0, sizeof(cmd_buf));
  sprintf(cmd_buf,
          "AT+MQTTSUB=0,\"$sys/%s/%s/thing/property/post/reply\",1\r\n",
          ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);
  at_send_cmd(cmd_buf, strlen(cmd_buf));
  rt_thread_mdelay(1000);

  /* 7. Loop: Publish */
  while (1) {
    memset(cmd_buf, 0, sizeof(cmd_buf));

    /* Temputure: -50 to 125 */
    if (current_temp < -50.0f)
      current_temp = -50.0f;
    if (current_temp > 125.0f)
      current_temp = 125.0f;

    /* ml (Remaining Vol): 0-5000 */
    if (remaining_vol < 0.0f)
      remaining_vol = 0.0f;
    if (remaining_vol > 5000.0f)
      remaining_vol = 5000.0f;

    /* Speed (Flow): 0-1000 */
    if (current_flow < 0.0f)
      current_flow = 0.0f;
    if (current_flow > 1000.0f)
      current_flow = 1000.0f;

    /* Calculate time */
    int remaining_time = 0;
    if (current_flow > 0.01f) {
      remaining_time = (int)(remaining_vol / current_flow);
    }
    /* Time: 0-1000 */
    if (remaining_time > 1000)
      remaining_time = 1000;

    /* AI辅助生成：OpenAI Codex（GPT-5），2026-02-13
     * 辅助梳理 OneNet 属性上报报文的组织方式与字段映射。 */
    sprintf(cmd_buf,
            "AT+MQTTPUB=0,\"$sys/%s/%s/thing/property/post\",\""
            "{\\\"id\\\":\\\"%d\\\"\\,"
            "\\\"params\\\":{"
            "\\\"temputure\\\":{\\\"value\\\":%d}\\,"
            "\\\"ml\\\":{\\\"value\\\":%d}\\,"
            "\\\"speed\\\":{\\\"value\\\":%d}\\,"
            "\\\"time\\\":{\\\"value\\\":%d}"
            "}}\",0,0\r\n",
            ONENET_PRODUCT_ID, ONENET_DEVICE_NAME, count++, (int)current_temp,
            (int)remaining_vol, (int)current_flow, remaining_time);

    int len = strlen(cmd_buf);
    if (len >= MAX_CMD_LEN - 1) {
      rt_kprintf("[ERROR] CMD buffer overflow!\n");
    } else {
      at_send_cmd(cmd_buf, len);
      /* rt_kprintf("[WiFi] PUB T:%d F:%d V:%d\n", (int)current_temp,
                 (int)current_flow, (int)remaining_vol); */
    }
    rt_thread_mdelay(3000); /* Faster update 3s */
  }
}

void wifi_send_data(float temp, float flow, float volume) {
  current_temp = temp;
  current_flow = flow;
  remaining_vol = volume;
}

/* Echo RX thread & Parser */
static void wifi_rx_entry(void *parameter) {
  /* Using static buffer to save stack space would be safer, but 4096 stack is
   * enough for 1024 buffer */
  char rx_buf[1024];
  int rx_pos = 0;

  while (1) {
    if (rt_sem_take(&wifi_rx_sem, RT_WAITING_FOREVER) == RT_EOK) {
      while (1) {
        /* Read 1 byte at a time to parse line/packet */
        char ch;
        int len = rt_device_read(wifi_dev, 0, &ch, 1);
        if (len > 0) {
          /* Debug: Print all WiFi RX char */
          rt_kprintf("%c", ch);

          /* Simple buffer handling */
          if (rx_pos < sizeof(rx_buf) - 1) {
            rx_buf[rx_pos++] = ch;
            rx_buf[rx_pos] = '\0';
          }

          /* Check for end of JSON object OR end of line */
          /* Note: We check '}' because payload ends with it */
          /* But we must be careful about nested braces */
          /* For simplicity, we assume we receive one full message if we see '}'
           * and it contains "params" or "set" */
          if (ch == '}') {
            char *pParams = strstr(rx_buf, "\"params\"");
            if (pParams || strstr(rx_buf, "set")) {
              /* Debug: Print ALL likely command packets */
              rt_kprintf("[WiFi] RX Packet: %s\n", rx_buf);

              /* Extract ID for Reply */
              char *pId = strstr(rx_buf, "\"id\"");
              char idStr[32] = "0"; // Default ID if not found
              if (pId) {
                char *pColon = strchr(pId, ':');
                if (pColon) {
                  char *pStart = pColon + 1;
                  while (*pStart == ' ' || *pStart == '"')
                    pStart++;
                  char *pEnd = pStart;
                  while (*pEnd != '"' && *pEnd != ',')
                    pEnd++;
                  int idLen = pEnd - pStart;
                  if (idLen > 0 && idLen < 31) {
                    strncpy(idStr, pStart, idLen);
                    idStr[idLen] = '\0';
                  }
                }
              }

              /* AI辅助生成：OpenAI Codex（GPT-5），2026-02-13
               * 辅助整理云端下发属性的解析顺序与 ACK 回包流程。 */
              /* Logic to Process Params (Speed, Temp, ml) */
              int processed = 0;

              /* Robust Parsing for Speed */
              char *pSpeed = strstr(rx_buf, "\"speed\"");
              if (pSpeed) {
                char *pColon = strchr(pSpeed, ':');
                if (pColon) {
                  char *pScan = pColon + 1;
                  while (*pScan == ' ' || *pScan == '"')
                    pScan++;

                  int val = 0;
                  if (*pScan == '{') {
                    char *pValKey = strstr(pScan, "\"value\"");
                    if (pValKey) {
                      char *pValColon = strchr(pValKey, ':');
                      if (pValColon)
                        val = atoi(pValColon + 1);
                    }
                  } else {
                    val = atoi(pScan);
                  }

                  if (val > 0) {
                    sys_ctrl_set_flow(val);
                    rt_kprintf("[Cloud] Set Speed: %d\n", val);
                    processed = 1;
                  }
                }
              }

              /* Robust Parsing for Temperature */
              char *pTemp = strstr(rx_buf, "\"temputure\"");
              if (pTemp) {
                char *pColon = strchr(pTemp, ':');
                if (pColon) {
                  char *pScan = pColon + 1;
                  while (*pScan == ' ' || *pScan == '"')
                    pScan++;

                  int val = 0;
                  if (*pScan == '{') {
                    char *pValKey = strstr(pScan, "\"value\"");
                    if (pValKey)
                      val = atoi(strchr(pValKey, ':') + 1);
                  } else {
                    val = atoi(pScan);
                  }

                  if (val > 0) {
                    sys_ctrl_set_temp((float)val);
                    rt_kprintf("[Cloud] Set Temp: %d\n", val);
                    processed = 1;
                  }
                }
              }

              /* Robust Parsing for ML (Volume) */
              char *pML = strstr(rx_buf, "\"ml\"");
              if (pML) {
                char *pColon = strchr(pML, ':');
                if (pColon) {
                  char *pScan = pColon + 1;
                  while (*pScan == ' ' || *pScan == '"')
                    pScan++;

                  int val = 0;
                  if (*pScan == '{') {
                    char *pValKey = strstr(pScan, "\"value\"");
                    if (pValKey)
                      val = atoi(strchr(pValKey, ':') + 1);
                  } else {
                    val = atoi(pScan);
                  }

                  if (val > 0) {
                    sys_ctrl_set_total_volume(val);
                    rt_kprintf("[Cloud] Set Volume: %d\n", val);
                    processed = 1;
                  }
                }
              }

              /* Send Reply (ACK) to OneNet to prevent Timeout */
              if (processed ||
                  1) { // Always reply if it looks like a params packet
                char reply_topic[128];
                snprintf(reply_topic, sizeof(reply_topic),
                         "$sys/%s/%s/thing/property/set_reply",
                         ONENET_PRODUCT_ID, ONENET_DEVICE_NAME);

                char reply_payload[128];
                snprintf(reply_payload, sizeof(reply_payload),
                         "{\"id\":\"%s\",\"code\":200,\"msg\":\"success\"}",
                         idStr);

                char cmd[512];
                /* Use escaped quotes for payload string in AT command */
                snprintf(cmd, sizeof(cmd), "AT+MQTTPUB=0,\"%s\",\"%s\",0,0\r\n",
                         reply_topic, reply_payload);
                at_send_cmd(cmd, 0);
                rt_kprintf("[Cloud] Sent Reply: %s\n", reply_payload);
              }
            }
            /* Clear buffer */
            rx_pos = 0;
          }
        } else {
          /* No more data */
          break;
        }
      }
    }
  }
}

int wifi_module_init(void) {
  wifi_dev = rt_device_find(WIFI_UART_NAME);
  if (!wifi_dev) {
    rt_kprintf("WiFi: Can't find %s\n", WIFI_UART_NAME);
    return -1;
  }

  struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
  config.baud_rate = WIFI_UART_BAUD;
  config.bufsz = 4096;
  rt_device_control(wifi_dev, RT_DEVICE_CTRL_CONFIG, &config);

  rt_sem_init(&wifi_rx_sem, "wifi_rx", 0, RT_IPC_FLAG_FIFO);
  rt_mutex_init(&wifi_tx_lock, "wifi_tx", RT_IPC_FLAG_FIFO); // Init Mutex
  rt_device_open(wifi_dev, RT_DEVICE_FLAG_INT_RX | RT_DEVICE_FLAG_RDWR);
  rt_device_set_rx_indicate(wifi_dev, wifi_rx_ind);

  /* Stack size 4096 to prevent overflow */
  rt_thread_t rx_tid =
      rt_thread_create("wifi_rx", wifi_rx_entry, RT_NULL, 4096, 15, 10);
  if (rx_tid)
    rt_thread_startup(rx_tid);

  rt_thread_t tid = rt_thread_create("wifi_task", wifi_entry, RT_NULL,
                                     WIFI_THREAD_STACK_SIZE, 16, 10);
  if (tid)
    rt_thread_startup(tid);

  return 0;
}
