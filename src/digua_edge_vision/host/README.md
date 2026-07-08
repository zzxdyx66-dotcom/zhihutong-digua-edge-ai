# XURI Host Repo

This is a standalone Linux-side repo for the XuRi board.

## Included now

- realtime camera QR detection
- on-screen bounding box preview
- local jsonl event logging
- optional HTTP upload to your website

## Suggested layout

```text
xuri_host_repo/
|- qr_camera_viewer.py
|- requirements.txt
|- README.md
`- data/
```

## Install

Prefer system packages first:

```bash
sudo apt update
sudo apt install -y python3-opencv
```

Or use pip:

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

`requirements.txt` now uses `opencv-contrib-python` so the project can use the
official `WeChatQRCode` backend from OpenCV. If that backend is unavailable at
runtime, the script automatically falls back to `QRCodeDetector`.

## Run

```bash
python3 qr_camera_viewer.py
```

The default run parameters now come from `../camera_configs/c70_camera_config.json`.
You can still override any value on the command line, or switch files with:

```bash
python3 qr_camera_viewer.py --config ../camera_configs/c70_camera_config.json
```

The same config also points to the official model files under
`../camera_models/wechat_qrcode`.

If the XuRi board has a monitor attached:

```bash
export DISPLAY=:0
python3 qr_camera_viewer.py
```

Headless mode:

```bash
python3 qr_camera_viewer.py --headless
```

Upload to your website:

```bash
python3 qr_camera_viewer.py --api-url http://127.0.0.1:8000/api/qr-events
```
