# 技术整理说明

本整理包保留可复现代码，移除了答辩 PPT、演示视频、AI 生成说明视频、Python 缓存、编译中间产物和本地日志。源码未改动原始目录，仅在整理包中完成以下处理：

- 将地瓜派视觉节点置于 `src/digua_edge_vision`，补齐缺失的 `camera_utils.qr_backend`。
- 保留 C70 摄像头配置和 WeChatQRCode 模型文件，保证视觉识别可运行。
- 将 STM32 主控业务代码、板级驱动、CubeMX 工程和 RT-Thread 放入辅助目录。
- 将 WiFi SSID、密码、OneNet 产品 ID、设备名和 token 替换为占位符。
- 补充 `README_cn.md`、`README.md`、`nodehub.json`、运行脚本和环境检查脚本。
