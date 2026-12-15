"""Build a stable ESPHome OTA feed from one ESP32-C3 app image."""
import argparse
import hashlib
import json
import re
from pathlib import Path

REPO = "https://github.com/ciaizmai1024-sudo/esp32-c3-air-monitor"
BINARY = "air-monitor-esp32c3.ota.bin"
MANIFEST = "air-monitor-ota-v2.json"
VERSION = re.compile(r"(?:0|[1-9][0-9]{0,8})(?:\.(?:0|[1-9][0-9]{0,8})){2}")


def make_release(tag, firmware, output):
    if not tag.startswith("v") or not VERSION.fullmatch(tag[1:]):
        raise ValueError("Expected a stable vMAJOR.MINOR.PATCH tag")
    blob = firmware.read_bytes()
    # ESP app image header: magic at byte 0, ESP32-C3 chip ID at 12,
    # and app descriptor magic at 32 (not a merged factory image).
    if (len(blob) < 256 or blob[0] != 0xE9 or blob[12:14] != b"\x05\x00"
            or blob[32:36] != b"\x32\x54\xcd\xab"):
        raise ValueError("Expected an ESP32-C3 OTA application image")
    output.mkdir(parents=True, exist_ok=True)
    (output / BINARY).write_bytes(blob)
    url = f"{REPO}/releases/tag/{tag}"
    data = {
        "name": "Air Monitor",
        "version": tag[1:],
        "builds": [{
            "chipFamily": "ESP32-C3",
            "ota": {
                "path": f"{REPO}/releases/download/{tag}/{BINARY}",
                "md5": hashlib.md5(blob, usedforsecurity=False).hexdigest(),
                "release_url": url,
            },
        }],
    }
    (output / MANIFEST).write_text(json.dumps(data, indent=2) + "\n")
    sha256 = hashlib.sha256(blob).hexdigest()
    (output / "SHA256SUMS").write_text(f"{sha256}  {BINARY}\n")
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("firmware", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    make_release(args.tag, args.firmware, args.output)
