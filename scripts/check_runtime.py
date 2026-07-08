import os
import sys


def main() -> int:
    print(f"Python: {sys.version.split()[0]}")
    try:
        import cv2
    except Exception as exc:
        print(f"OpenCV: unavailable ({exc})")
        return 1

    print(f"OpenCV: {cv2.__version__}")
    has_wechat = hasattr(cv2, "wechat_qrcode")
    print(f"WeChatQRCode backend: {'yes' if has_wechat else 'no, will use QRCodeDetector fallback'}")

    root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    config = os.path.join(root, "src", "digua_edge_vision", "camera_configs", "c70_camera_config.json")
    print(f"Camera config: {'found' if os.path.exists(config) else 'missing'} - {config}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
