# 智护通 RDK X5 边缘视觉主控节点

本项目面向智慧输液监控场景，以 RDK X5（地瓜派 X5）作为边缘 AI 视觉主控：它负责在病房侧接入摄像头，本地完成二维码识别、床位/患者信息绑定、视觉事件记录与上传，为输液监测系统提供低延迟、可离线运行的视觉能力。STM32、RT-Thread、WiFi/OneNet 与底层板级代码作为输液控制、传感采集和云端联动的辅助模块，配合 RDK X5 完成完整的智慧输液监测链路。

## 项目目标

医院输液管理依赖人工巡视，容易出现换瓶不及时、滴速异常发现滞后、床位信息录入繁琐等问题。本项目通过 RDK X5（地瓜派 X5）在床旁部署主控视觉节点，将二维码识别和视觉事件预处理前移到边缘端，减少对网络和云端的依赖；同时结合 STM32 控制端、RT-Thread 实时任务和 OneNet 数据通道，实现输液状态采集、异常提醒、远程查看和过程追溯。

## RDK X5 主控的主要作用

- 本地摄像头接入：适配 WHEELTEC C70 等 USB 摄像头，读取实时画面并加载相机参数。
- 边缘二维码识别：优先使用 OpenCV WeChatQRCode 模型进行检测，模型不可用时自动回退到 OpenCV QRCodeDetector。
- 患者与床位绑定：识别二维码后解析患者、床位、输液单等字段，生成结构化事件。
- 本地事件留痕：将识别结果写入 `data/qr_events.jsonl`，便于断网情况下后续补传。
- 云端或上位机联动：可通过 `--api-url` 将识别事件 HTTP POST 到医院业务系统、上位机或物联网后台。
- 视觉安全扩展接口：当前包保留摄像头配置、模型路径和事件输出结构，可继续扩展回血检测、输液管状态识别等算法。

## 辅助模块

- `src/embedded_app`：STM32 主控业务代码和 WiFi/OneNet MQTT 任务，负责传感采集、输液控制和云端数据收发。
- `src/board_drivers`：板级驱动代码，包括 UART、GPIO、ADC、PWM、I2C、SPI、RTC、WDT 等外设适配。
- `src/stm32_cubemx`：CubeMX 生成的芯片底层工程，便于重新生成初始化代码或核对 HAL 配置。
- `third_party/rt-thread`：RT-Thread 内核与组件源码，作为嵌入式实时任务调度基础。

## 目录结构

```text
zhihutong_digua_edge_ai/
├─ README.md
├─ README_cn.md
├─ nodehub.json
├─ requirements.txt
├─ .env.example
├─ scripts/
│  ├─ run_edge_qr_viewer.bat
│  ├─ run_edge_qr_viewer.sh
│  └─ check_runtime.py
├─ src/
│  ├─ digua_edge_vision/
│  │  ├─ host/qr_camera_viewer.py
│  │  ├─ camera_configs/c70_camera_config.json
│  │  ├─ camera_models/wechat_qrcode/
│  │  └─ camera_utils/qr_backend.py
│  ├─ embedded_app/
│  ├─ board_drivers/
│  └─ stm32_cubemx/
└─ third_party/rt-thread/
```

## 运行环境

- RDK X5（地瓜派 X5）或兼容 Linux 边缘计算板
- Python 3.8 及以上
- OpenCV，推荐安装 `opencv-contrib-python`
- USB 摄像头，默认配置为 WHEELTEC C70，其他摄像头可修改 `camera_configs/c70_camera_config.json`
- 可选：可接收 HTTP POST 的业务服务或上位机接口

## 快速运行

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
python src/digua_edge_vision/host/qr_camera_viewer.py --headless
```

Windows 调试可执行：

```bat
scripts\run_edge_qr_viewer.bat --headless
```

Linux / RDK X5 端可执行：

```bash
chmod +x scripts/run_edge_qr_viewer.sh
./scripts/run_edge_qr_viewer.sh --headless
```

带显示器预览时去掉 `--headless`；如果摄像头编号不是 0，可增加 `--camera 1` 等参数。

## 事件上传

识别到新的二维码后，程序会生成如下 JSON 事件：

```json
{
  "timestamp": "2026-07-08T10:00:00",
  "camera_id": 0,
  "decoded_text": "bed=03,patient=001,order=IV2026",
  "parsed": {
    "bed": "03",
    "patient": "001",
    "order": "IV2026"
  }
}
```

指定接口地址后，每条新事件会同步上传：

```bash
python src/digua_edge_vision/host/qr_camera_viewer.py --api-url http://127.0.0.1:8000/api/qr-events
```

## 配置说明

- `camera_configs/c70_camera_config.json`：摄像头型号、默认分辨率、解码宽度、二维码模型路径。
- `camera_models/wechat_qrcode`：OpenCV WeChatQRCode 所需模型文件。
- `.env.example`：WiFi、OneNet、HTTP API 等部署参数示例。
- `src/embedded_app/wifi_task.c`：已将原始 WiFi 与 OneNet 凭据替换为占位符，实际部署时需按现场环境填写。

## 嵌入式端说明

嵌入式端主要承担传感器采集、泵控、加热控制、异常状态上报和云端指令接收。RDK X5（地瓜派 X5）视觉主控节点与嵌入式控制端之间可通过上位机、HTTP 接口、串口或云端消息进行解耦联动。这样可以让 RDK X5 专注视觉识别与边缘 AI，STM32 专注实时控制和硬件安全。

## 验证清单

1. 执行 `python scripts/check_runtime.py`，确认 Python 与 OpenCV 环境可用。
2. 执行 `python src/digua_edge_vision/host/qr_camera_viewer.py --headless`，确认摄像头可打开。
3. 将二维码放入画面，检查终端是否输出 `[QR]` 日志。
4. 查看 `src/digua_edge_vision/host/data/qr_events.jsonl`，确认本地事件记录生成。
5. 配置 `--api-url` 后，检查服务端是否收到事件。

## 项目简介

智护通 RDK X5 边缘视觉主控节点面向智慧输液场景，利用 RDK X5（地瓜派 X5）在床旁完成二维码识别、患者床位绑定、视觉事件记录和本地上传，为输液监测提供低延迟、可离线的边缘 AI 能力；STM32、RT-Thread 与云平台模块作为采集、控制和联动辅助。
