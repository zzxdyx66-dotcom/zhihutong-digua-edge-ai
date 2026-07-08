from __future__ import annotations

import os
from dataclasses import dataclass
from typing import Any, Iterable

import cv2


@dataclass
class QRDetection:
    text: str
    points: Any


class LegacyQRCodeDecoder:
    def __init__(self) -> None:
        self.detector = cv2.QRCodeDetector()

    def decode(self, frame, decode_width: int = 0) -> list[tuple[str, Any]]:
        image, scale = _resize_for_decode(frame, decode_width)
        detections: list[tuple[str, Any]] = []
        ok, decoded_info, points, _ = self.detector.detectAndDecodeMulti(image)
        if ok and points is not None:
            for text, polygon in zip(decoded_info, points):
                if not text:
                    continue
                detections.append((text, _restore_points(polygon, scale)))
            return detections

        text, points, _ = self.detector.detectAndDecode(image)
        if text:
            detections.append((text, _restore_points(points, scale)))
        return detections


class WeChatQRCodeDecoder:
    def __init__(self, model_paths: dict[str, str]) -> None:
        self.detector = cv2.wechat_qrcode.WeChatQRCode(
            model_paths["detect_prototxt"],
            model_paths["detect_model"],
            model_paths["sr_prototxt"],
            model_paths["sr_model"],
        )

    def decode(self, frame, decode_width: int = 0) -> list[tuple[str, Any]]:
        image, scale = _resize_for_decode(frame, decode_width)
        texts, points = self.detector.detectAndDecode(image)
        detections: list[tuple[str, Any]] = []
        for index, text in enumerate(texts):
            if not text:
                continue
            polygon = points[index] if points is not None and index < len(points) else None
            detections.append((text, _restore_points(polygon, scale)))
        return detections


def build_qr_decoder(config: dict[str, Any], config_path: str, preferred: str = "auto"):
    preferred = (preferred or "auto").lower()
    if preferred in {"auto", "wechat_qrcode"}:
        try:
            model_paths = _resolve_model_paths(config, config_path)
            if hasattr(cv2, "wechat_qrcode"):
                return WeChatQRCodeDecoder(model_paths), "OpenCV WeChatQRCode"
        except Exception as exc:
            if preferred == "wechat_qrcode":
                print(f"[WARN] WeChatQRCode unavailable, fallback to legacy: {exc}")

    return LegacyQRCodeDecoder(), "OpenCV QRCodeDetector"


def _resolve_model_paths(config: dict[str, Any], config_path: str) -> dict[str, str]:
    detector_cfg = config.get("detector", {})
    model_dir = detector_cfg.get("model_dir", "../camera_models/wechat_qrcode")
    model_files = detector_cfg.get("model_files", {})
    base_dir = os.path.dirname(os.path.abspath(config_path)) if config_path else os.getcwd()
    model_root = os.path.normpath(os.path.join(base_dir, model_dir))
    paths = {
        "detect_prototxt": os.path.join(model_root, model_files.get("detect_prototxt", "detect_2021nov.prototxt")),
        "detect_model": os.path.join(model_root, model_files.get("detect_model", "detect_2021nov.caffemodel")),
        "sr_prototxt": os.path.join(model_root, model_files.get("sr_prototxt", "sr_2021nov.prototxt")),
        "sr_model": os.path.join(model_root, model_files.get("sr_model", "sr_2021nov.caffemodel")),
    }
    missing = [name for name, path in paths.items() if not os.path.exists(path)]
    if missing:
        raise FileNotFoundError(f"missing QR model files: {', '.join(missing)}")
    return paths


def _resize_for_decode(frame, decode_width: int):
    if not decode_width or frame.shape[1] <= decode_width:
        return frame, 1.0
    scale = decode_width / float(frame.shape[1])
    height = max(1, int(frame.shape[0] * scale))
    return cv2.resize(frame, (decode_width, height)), scale


def _restore_points(points, scale: float):
    if points is None or scale == 1.0:
        return points
    return points / scale
