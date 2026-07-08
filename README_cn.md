# 智护通 RDK X5 边缘视觉主控节点

## 项目概述

智护通面向医院输液监控场景，主控采用 RDK X5（地瓜派 X5）作为边缘 AI 视觉节点，在床旁完成摄像头接入、二维码识别、患者与床位绑定、视觉事件记录和本地上传。系统通过边缘端先行处理关键视觉信息，降低对云端网络的依赖，为输液监测提供低延迟、可离线运行的辅助能力。

项目中 STM32、RT-Thread、WiFi/OneNet 与板级驱动代码作为辅助模块，主要负责传感采集、输液控制、实时任务调度和云端联动。整体形成“RDK X5 边缘视觉主控 + STM32 实时控制 + 物联网平台同步”的智慧输液监控方案。

## 主控定位

RDK X5 是本项目的核心主控，主要承担边缘视觉和数据入口职责：

- 接入 USB 摄像头，读取床旁实时画面。
- 本地识别二维码，完成患者、床位、输液单等信息绑定。
- 生成结构化识别事件，写入本地日志并支持 HTTP 上传。
- 为后续回血检测、输液管状态识别等视觉算法预留扩展接口。
- 与嵌入式控制端、上位机或云平台协同，实现输液状态联动。

## 核心功能

- **边缘二维码识别**：优先使用 OpenCV WeChatQRCode，模型不可用时回退到 QRCodeDetector。
- **患者床位绑定**：将二维码内容解析为结构化字段，便于护理系统或上位机调用。
- **本地事件记录**：识别事件保存为 `data/qr_events.jsonl`，断网时仍可追溯。
- **远程事件上传**：通过 `--api-url` 将识别结果推送到业务系统或云端接口。
- **辅助控制联动**：STM32 与 RT-Thread 模块负责采集、控制和异常状态上报。

## 目录说明

```text
zhihutong_digua_edge_ai/
├─ README_cn.md                 项目中文说明
├─ README.md                    项目英文简述
├─ nodehub.json                 项目元数据
├─ requirements.txt             Python 依赖
├─ scripts/                     运行与环境检查脚本
├─ src/digua_edge_vision/       RDK X5 边缘视觉主控代码
├─ src/embedded_app/            STM32 主控业务辅助代码
├─ src/board_drivers/           板级驱动辅助代码
├─ src/stm32_cubemx/            CubeMX 底层工程
└─ third_party/rt-thread/       RT-Thread 运行支撑
```

## 运行环境

- RDK X5（地瓜派 X5）或兼容 Linux 边缘计算板
- Python 3.8 及以上
- OpenCV / `opencv-contrib-python`
- USB 摄像头，默认配置适配 WHEELTEC C70

## 快速运行

```bash
pip install -r requirements.txt
python src/digua_edge_vision/host/qr_camera_viewer.py --headless
```

带显示器预览时可去掉 `--headless`；需要上传事件时增加接口地址：

```bash
python src/digua_edge_vision/host/qr_camera_viewer.py --api-url http://127.0.0.1:8000/api/qr-events
```

## 项目简介

智护通以 RDK X5（地瓜派 X5）为边缘视觉主控，面向智慧输液场景实现二维码识别、患者床位绑定、视觉事件记录和本地上传；STM32、RT-Thread 与云平台模块作为采集、控制和联动辅助，共同提升输液监测的实时性与可追溯性。
