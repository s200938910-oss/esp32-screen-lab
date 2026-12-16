#!/usr/bin/env python3
"""Scaffold a new flashing package under packages/<id> from packages/_template.

Usage:
    python3 scripts/new_package.py my-app \
        --name-zh "我的屏幕程序" --name-en "My Screen App" \
        --desc-zh "一句话说明" --desc-en "One-line summary" \
        --chip ESP32-S3 --tag demo --tag screen
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACKAGES_DIR = ROOT / "packages"
TEMPLATE_DIR = PACKAGES_DIR / "_template"

ID_RE = re.compile(r"^[a-z0-9][a-z0-9-]{0,38}[a-z0-9]$")
SEMVER_RE = re.compile(r"^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$")

# Default ESP-IDF flash layout: (bootloader, partition-table, app) offsets in bytes.
CHIP_OFFSETS = {
    "ESP32": (0x1000, 0x8000, 0x10000),
    "ESP32-S2": (0x0, 0x8000, 0x10000),
    "ESP32-S3": (0x0, 0x8000, 0x10000),
    "ESP32-C3": (0x0, 0x8000, 0x10000),
    "ESP32-C6": (0x0, 0x8000, 0x10000),
    "ESP32-H2": (0x0, 0x8000, 0x10000),
    "ESP32-P4": (0x2000, 0x8000, 0x10000),
}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Create a new firmware package skeleton in packages/<id>/"
    )
    parser.add_argument("id", help="package id, lowercase letters / digits / dashes (3-40 chars)")
    parser.add_argument("--name-zh", required=True, help="中文名称")
    parser.add_argument("--name-en", required=True, help="English name")
    parser.add_argument("--desc-zh", required=True, help="中文简介")
    parser.add_argument("--desc-en", required=True, help="English description")
    parser.add_argument(
        "--chip",
        default="ESP32-S3",
        choices=sorted(CHIP_OFFSETS),
        help="ESP chip family (default: ESP32-S3)",
    )
    parser.add_argument("--tag", action="append", default=[], help="tag, repeatable")
    parser.add_argument("--version", default="0.1.0", help="initial version (default: 0.1.0)")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    pid = args.id.strip()

    if not ID_RE.match(pid):
        print(
            f"error: invalid package id '{pid}'. Use 3-40 chars of lowercase letters, digits and dashes.",
            file=sys.stderr,
        )
        return 1
    if not TEMPLATE_DIR.is_dir():
        print(f"error: template directory missing: {TEMPLATE_DIR}", file=sys.stderr)
        return 1
    if not SEMVER_RE.match(args.version):
        print(f"error: invalid version '{args.version}' (expected e.g. 0.1.0)", file=sys.stderr)
        return 1

    target = PACKAGES_DIR / pid
    if target.exists():
        print(f"error: packages/{pid} already exists.", file=sys.stderr)
        return 1

    boot, part, app = CHIP_OFFSETS[args.chip]
    tags_json = "[" + ", ".join(json.dumps(t.strip(), ensure_ascii=False) for t in args.tag if t.strip()) + "]"
    replacements = {
        "{{id}}": pid,
        "{{name_zh}}": args.name_zh.strip(),
        "{{name_en}}": args.name_en.strip(),
        "{{desc_zh}}": args.desc_zh.strip(),
        "{{desc_en}}": args.desc_en.strip(),
        "{{chip}}": args.chip,
        "{{version}}": args.version,
        "{{date}}": dt.date.today().isoformat(),
        "{{tags}}": tags_json,
        "{{bootloader_offset}}": str(boot),
        "{{partition_offset}}": str(part),
        "{{app_offset}}": str(app),
        "{{bootloader_offset_hex}}": f"0x{boot:X}",
        "{{partition_offset_hex}}": f"0x{part:X}",
        "{{app_offset_hex}}": f"0x{app:X}",
    }

    for src in TEMPLATE_DIR.rglob("*"):
        rel = src.relative_to(TEMPLATE_DIR)
        dst = target / rel
        if src.is_dir():
            dst.mkdir(parents=True, exist_ok=True)
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        if src.suffix in {".json", ".md"}:
            text = src.read_text(encoding="utf-8")
            for key, value in replacements.items():
                text = text.replace(key, value)
            dst.write_text(text, encoding="utf-8")
        else:
            shutil.copy2(src, dst)

    print(f"Created packages/{pid}/")
    print("Next steps:")
    print(f"  1. Put compiled binaries into packages/{pid}/firmware/ "
          f"(bootloader.bin @ 0x{boot:X}, partition-table.bin @ 0x{part:X}, app.bin @ 0x{app:X})")
    print(f"  2. Edit packages/{pid}/manifest.json if your flash layout differs")
    print(f"  3. Set \"status\": \"active\" in packages/{pid}/package.json")
    print("  4. Run: python3 scripts/build_site.py")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
