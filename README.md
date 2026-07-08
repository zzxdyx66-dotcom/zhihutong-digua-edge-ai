# Zhihutong RDK X5 Edge Vision Controller

Zhihutong is a smart infusion monitoring project built around RDK X5, also referred to as Digua X5. RDK X5 is the primary edge AI vision controller: it connects the bedside camera, performs local QR recognition, records patient/bed binding events, and optionally uploads structured results to a host service.

STM32, RT-Thread, WiFi/OneNet, and board driver modules support sensing, infusion control, real-time scheduling, and cloud linkage. Together they form an edge vision plus embedded control solution for safer and more traceable infusion monitoring.

## Quick Start

```bash
pip install -r requirements.txt
python src/digua_edge_vision/host/qr_camera_viewer.py --headless
```

See `README_cn.md` for the Chinese overview, module map, and runtime notes.
