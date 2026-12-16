#!/usr/bin/env python3
"""Build the browser flasher ZIP from this project's PlatformIO images."""

import argparse
import hashlib
import json
import os
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
FLASH_SIZE = 4 * 1024 * 1024
SECTOR_SIZE = 4096


def main():
    core_dir = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--build-dir", type=Path, default=ROOT / ".pio/build/esp32-c3-devkitm-1")
    parser.add_argument("--boot-app", type=Path, default=core_dir / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin")
    parser.add_argument("--output", type=Path, default=ROOT / "firmware/timemore-dot-esp32c3.zip")
    args = parser.parse_args()

    # Values from the pinned PlatformIO project's FLASH_EXTRA_IMAGES and ESP32_APP_OFFSET.
    parts = [
        ("bootloader.bin", 0x0000, args.build_dir / "bootloader.bin"),
        ("partitions.bin", 0x8000, args.build_dir / "partitions.bin"),
        ("boot_app0.bin", 0xE000, args.boot_app),
        ("firmware.bin", 0x10000, args.build_dir / "firmware.bin"),
    ]
    images = {}
    entries = []
    previous_end = 0
    for name, offset, path in parts:
        image = path.read_bytes()
        end = offset + len(image)
        if not image or offset % SECTOR_SIZE or offset < previous_end or end > FLASH_SIZE:
            parser.error(f"Invalid flash range for {path}")
        if offset < 0xE000 and end > 0x9000:
            parser.error(f"{path} would overwrite the project's NVS partition")
        previous_end = ((end + SECTOR_SIZE - 1) // SECTOR_SIZE) * SECTOR_SIZE
        entries.append({"path": name, "offset": offset, "sha256": hashlib.sha256(image).hexdigest()})
        images[name] = image

    manifest = {
        "name": "泰摩 DOT 触控秤",
        "version": args.version,
        "builds": [{"chipFamily": "ESP32-C3", "parts": entries}],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(args.output, "w", compression=ZIP_DEFLATED) as package:
        package.writestr("manifest.json", json.dumps(manifest, ensure_ascii=False, indent=2) + "\n")
        for name, image in images.items():
            package.writestr(name, image)

    with ZipFile(args.output) as package:
        if package.testzip() is not None or any(package.read(name) != image for name, image in images.items()):
            raise ValueError(f"Invalid ZIP: {args.output}")
    print(args.output.resolve())


if __name__ == "__main__":
    main()
