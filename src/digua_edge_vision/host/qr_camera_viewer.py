#!/usr/bin/env python3
import argparse
import json
import os
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime

import cv2

PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

from camera_utils.qr_backend import build_qr_decoder


DEFAULT_CONFIG_FILENAME = "c70_camera_config.json"


def find_default_config_path() -> str:
    script_dir = os.path.dirname(os.path.abspath(__file__))
    candidates = [
        os.path.normpath(
            os.path.join(script_dir, "..", "camera_configs", DEFAULT_CONFIG_FILENAME)
        ),
        os.path.normpath(
            os.path.join(script_dir, "camera_configs", DEFAULT_CONFIG_FILENAME)
        ),
        os.path.normpath(
            os.path.join(os.getcwd(), "camera_configs", DEFAULT_CONFIG_FILENAME)
        ),
    ]
    for candidate in candidates:
        if os.path.exists(candidate):
            return candidate
    return candidates[0]


def load_camera_config(path: str) -> dict:
    if not path:
        return {}
    try:
        with open(path, "r", encoding="utf-8") as handle:
            return json.load(handle)
    except FileNotFoundError:
        print(f"[WARN] Camera config not found: {path}", file=sys.stderr)
    except (OSError, json.JSONDecodeError) as exc:
        print(f"[WARN] Failed to load camera config {path}: {exc}", file=sys.stderr)
    return {}


def get_runtime_defaults(config: dict) -> dict:
    runtime = config.get("runtime_defaults", {})
    capture = config.get("capture", {})
    resolution = runtime.get("resolution", {})
    if not resolution:
        resolution = capture.get("calibration_resolution", {})
    return {
        "camera": int(runtime.get("camera_id", 0)),
        "width": int(resolution.get("width", 1280)),
        "height": int(resolution.get("height", 720)),
        "cooldown": float(runtime.get("cooldown", 2.0)),
        "decode_width": int(runtime.get("decode_width", resolution.get("width", 960))),
        "detector": str(config.get("detector", {}).get("preferred_backend", "auto")),
    }


def parse_payload(text: str) -> dict:
    text = text.strip()
    if not text:
        return {}

    try:
        parsed = json.loads(text)
        if isinstance(parsed, dict):
            return parsed
    except json.JSONDecodeError:
        pass

    result = {"raw_text": text}
    normalized = text.replace(";", ",")
    for item in normalized.split(","):
        if "=" not in item:
            continue
        key, value = item.split("=", 1)
        key = key.strip()
        value = value.strip()
        if key:
            result[key] = value
    return result


def ensure_dir(path: str) -> None:
    directory = os.path.dirname(path)
    if directory:
        os.makedirs(directory, exist_ok=True)


def append_event(log_path: str, event: dict) -> None:
    ensure_dir(log_path)
    with open(log_path, "a", encoding="utf-8") as handle:
        handle.write(json.dumps(event, ensure_ascii=False) + "\n")


def post_event(api_url: str, event: dict, timeout: float) -> None:
    data = json.dumps(event).encode("utf-8")
    request = urllib.request.Request(
        api_url,
        data=data,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    with urllib.request.urlopen(request, timeout=timeout) as response:
        body = response.read().decode("utf-8", errors="ignore")
        print(f"[API] {response.status} {body}")


def draw_polygon(frame, points, color, thickness=2):
    if points is None:
        return
    pts = points.reshape(-1, 2).astype(int)
    count = len(pts)
    for i in range(count):
        p1 = tuple(pts[i])
        p2 = tuple(pts[(i + 1) % count])
        cv2.line(frame, p1, p2, color, thickness)


def draw_label(frame, text: str, x: int, y: int) -> None:
    cv2.rectangle(frame, (x, max(0, y - 22)), (x + 360, max(20, y)), (0, 0, 0), -1)
    cv2.putText(
        frame,
        text[:48],
        (x + 4, max(16, y - 6)),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.55,
        (0, 255, 0),
        2,
        cv2.LINE_AA,
    )


def build_event(text: str, camera_id: int) -> dict:
    payload = parse_payload(text)
    return {
        "timestamp": datetime.now().isoformat(timespec="seconds"),
        "camera_id": camera_id,
        "decoded_text": text,
        "parsed": payload,
    }


def main() -> int:
    bootstrap = argparse.ArgumentParser(add_help=False)
    bootstrap.add_argument(
        "--config",
        default=find_default_config_path(),
        help="Path to the camera config JSON file.",
    )
    bootstrap_args, remaining = bootstrap.parse_known_args()
    camera_config = load_camera_config(bootstrap_args.config)
    runtime_defaults = get_runtime_defaults(camera_config)

    parser = argparse.ArgumentParser(
        description="Realtime QR viewer for Linux host boards."
    )
    parser.add_argument(
        "--config",
        default=bootstrap_args.config,
        help="Path to the camera config JSON file.",
    )
    parser.add_argument(
        "--camera", type=int, default=runtime_defaults["camera"], help="Camera index."
    )
    parser.add_argument(
        "--width", type=int, default=runtime_defaults["width"], help="Capture width."
    )
    parser.add_argument(
        "--height", type=int, default=runtime_defaults["height"], help="Capture height."
    )
    parser.add_argument(
        "--cooldown",
        type=float,
        default=runtime_defaults["cooldown"],
        help="Seconds before the same QR code is accepted again.",
    )
    parser.add_argument(
        "--decode-width",
        type=int,
        default=runtime_defaults["decode_width"],
        help="Max width used for QR decoding.",
    )
    parser.add_argument(
        "--detector",
        default=runtime_defaults["detector"],
        choices=["auto", "wechat_qrcode", "legacy"],
        help="QR backend: prefer OpenCV WeChatQRCode or use legacy QRCodeDetector.",
    )
    parser.add_argument(
        "--log",
        default="data/qr_events.jsonl",
        help="Path to local event log.",
    )
    parser.add_argument(
        "--api-url",
        default="",
        help="Optional HTTP endpoint for uploading each new event.",
    )
    parser.add_argument(
        "--api-timeout", type=float, default=3.0, help="HTTP POST timeout in seconds."
    )
    parser.add_argument(
        "--headless",
        action="store_true",
        help="Disable local preview window and only print/log detections.",
    )
    args = parser.parse_args(remaining)

    cap = cv2.VideoCapture(args.camera)
    if not cap.isOpened():
        print(f"[ERROR] Cannot open camera {args.camera}", file=sys.stderr)
        return 1

    cap.set(cv2.CAP_PROP_FRAME_WIDTH, args.width)
    cap.set(cv2.CAP_PROP_FRAME_HEIGHT, args.height)

    qr_decoder, detector_info = build_qr_decoder(
        camera_config, args.config, args.detector
    )
    last_seen_at = {}
    window_name = "QR Camera Viewer"

    if not args.headless:
        cv2.namedWindow(window_name, cv2.WINDOW_NORMAL)

    print("[INFO] Press q to quit.")
    if camera_config:
        model_name = camera_config.get("camera_model", "unknown camera")
        print(f"[INFO] Loaded camera config: {model_name} ({args.config})")
    print(f"[INFO] Logging to {args.log}")
    print(f"[INFO] QR detector: {detector_info}")
    if args.api_url:
        print(f"[INFO] Uploading detections to {args.api_url}")

    try:
        while True:
            ok, frame = cap.read()
            if not ok:
                print("[WARN] Failed to read frame.")
                time.sleep(0.1)
                continue

            detections = qr_decoder.decode(frame, args.decode_width)
            now = time.time()

            for text, points in detections:
                draw_polygon(frame, points, (0, 255, 0), 2)

                label_x = 20
                label_y = 40
                if points is not None:
                    pts = points.reshape(-1, 2).astype(int)
                    label_x = max(0, pts[0][0])
                    label_y = max(24, pts[0][1])
                draw_label(frame, text, label_x, label_y)

                last_time = last_seen_at.get(text, 0.0)
                if now - last_time < args.cooldown:
                    continue

                last_seen_at[text] = now
                event = build_event(text, args.camera)
                append_event(args.log, event)
                print(f"[QR] {event['timestamp']} {text}")

                if args.api_url:
                    try:
                        post_event(args.api_url, event, args.api_timeout)
                    except urllib.error.URLError as exc:
                        print(f"[API] upload failed: {exc}")

            status = datetime.now().strftime("%H:%M:%S")
            cv2.putText(
                frame,
                f"Camera {args.camera}  {status}",
                (20, frame.shape[0] - 20),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.7,
                (255, 255, 255),
                2,
                cv2.LINE_AA,
            )

            if not args.headless:
                cv2.imshow(window_name, frame)
                key = cv2.waitKey(1) & 0xFF
                if key == ord("q"):
                    break
            else:
                time.sleep(0.01)
    finally:
        cap.release()
        if not args.headless:
            cv2.destroyAllWindows()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
