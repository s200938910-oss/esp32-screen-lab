#!/usr/bin/env python3
"""Scaffold a new firmware package under packages/<id>/.

Two ways to use it:

  1. With an already-built flashable ZIP (manifest.json + *.bin at ZIP root):
       python3 scripts/new_package.py my-package \
         --name-zh "我的屏幕程序" --name-en "My Screen App" \
         --desc-zh "一句话说明" --desc-en "One-line summary" \
         --chip ESP32-C3 --flash-size 4 --zip path/to/firmware.zip
     The version is read from the ZIP's manifest.json; status becomes active.

  2. Without a ZIP (draft only, not shown on the site yet):
       python3 scripts/new_package.py my-package ... --chip ESP32-C3
     Drop the ZIP into packages/<id>/firmware/ later, set "firmware" and
     "status": "active" in package.json.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parent
ROOT = SCRIPTS_DIR.parent
PACKAGES_DIR = ROOT / "packages"

sys.path.insert(0, str(SCRIPTS_DIR))
from build_site import CHIP_FAMILIES, ID_RE, VERSION_RE, validate_package  # noqa: E402


def read_zip_version(zip_path: Path) -> tuple[str | None, str | None]:
    """Return (version, error) from a firmware ZIP's manifest.json."""
    try:
        with zipfile.ZipFile(zip_path) as archive:
            manifest = json.loads(archive.read("manifest.json").decode("utf-8"))
    except (OSError, KeyError, zipfile.BadZipFile, UnicodeDecodeError, json.JSONDecodeError) as exc:
        return None, f"cannot read manifest.json from {zip_path}: {exc}"
    version = manifest.get("version") if isinstance(manifest, dict) else None
    if not isinstance(version, str) or not VERSION_RE.match(version):
        return None, f"manifest.json in {zip_path} has no valid version"
    return version, None


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Create a new firmware package folder")
    parser.add_argument("id", help="package id: lowercase letters / digits / dashes (3-40 chars)")
    parser.add_argument("--name-zh", required=True)
    parser.add_argument("--name-en", required=True)
    parser.add_argument("--desc-zh", required=True)
    parser.add_argument("--desc-en", required=True)
    parser.add_argument("--chip", default="ESP32-C3", choices=sorted(CHIP_FAMILIES))
    parser.add_argument("--flash-size", type=float, default=4, help="flash size in MB (default: 4)")
    parser.add_argument("--tag", action="append", default=[], help="tag, repeatable")
    parser.add_argument("--zip", help="path to an existing flashable firmware ZIP")
    parser.add_argument("--version", help="version (default: read from ZIP manifest, else 0.1.0)")
    return parser.parse_args()


def write_readme(target: Path, args: argparse.Namespace, version: str, zip_name: str | None) -> None:
    flash = f"{args.flash_size:g} MB"
    if zip_name:
        firmware_line = f"`firmware/{zip_name}`"
        howto = (
            "将 ZIP 放入 `firmware/` 并保持 `package.json` 的 `firmware` 指向它。\n"
            "Keep the ZIP in `firmware/` and point `package.json` -> `firmware` at it."
        )
    else:
        firmware_line = "（待添加 / TBD）"
        howto = (
            "把烧录包 ZIP 放进 `firmware/`，在 `package.json` 填好 `firmware` 并把 `status` 改为 `active`。\n"
            "Put the flashable ZIP into `firmware/`, set `firmware` in `package.json` and change `status` to `active`."
        )

    content = f"""# {args.name_zh} / {args.name_en}

> {args.desc_zh}
>
> {args.desc_en}

| 项目 / Item | 值 / Value |
| --- | --- |
| Package ID | `{args.id}` |
| Version | `{version}` |
| Chip | `{args.chip}` |
| Flash | {flash} |
| Firmware ZIP | {firmware_line} |

## 功能说明 / What it does

{args.desc_zh}

{args.desc_en}

## 更新记录 / Changelog

- `{version}` — 初始版本 / Initial release

## 维护说明 / Maintenance

{howto}
"""
    (target / "README.md").write_text(content, encoding="utf-8")


def main() -> int:
    args = parse_args()
    pid = args.id.strip()

    if not ID_RE.match(pid):
        print(
            f"error: invalid package id '{pid}'. Use 3-40 chars of lowercase letters, digits and dashes.",
            file=sys.stderr,
        )
        return 1
    target = PACKAGES_DIR / pid
    if target.exists():
        print(f"error: packages/{pid} already exists.", file=sys.stderr)
        return 1

    zip_name: str | None = None
    version = args.version
    if args.zip:
        src_zip = Path(args.zip).expanduser().resolve()
        if not src_zip.is_file():
            print(f"error: ZIP not found: {src_zip}", file=sys.stderr)
            return 1
        zip_version, err = read_zip_version(src_zip)
        if err:
            print(f"error: {err}", file=sys.stderr)
            return 1
        if version and version != zip_version:
            print(
                f"error: --version {version} does not match manifest.json version {zip_version}",
                file=sys.stderr,
            )
            return 1
        version = zip_version
        zip_name = src_zip.name
    elif not version:
        version = "0.1.0"

    if not VERSION_RE.match(version):
        print(f"error: invalid version '{version}'", file=sys.stderr)
        return 1

    firmware_dir = target / "firmware"
    firmware_dir.mkdir(parents=True)
    if args.zip:
        shutil.copy2(Path(args.zip).expanduser().resolve(), firmware_dir / zip_name)
    else:
        (firmware_dir / ".gitkeep").write_text("", encoding="utf-8")

    meta = {
        "id": pid,
        "name": {"zh": args.name_zh.strip(), "en": args.name_en.strip()},
        "description": {"zh": args.desc_zh.strip(), "en": args.desc_en.strip()},
        "version": version,
        "chipFamily": args.chip,
        "flashSizeMB": args.flash_size,
        "tags": [t.strip() for t in args.tag if t.strip()],
        "firmware": f"firmware/{zip_name}" if zip_name else "",
        "status": "active" if zip_name else "draft",
        "updated": dt.date.today().isoformat(),
    }
    (target / "package.json").write_text(
        json.dumps(meta, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    write_readme(target, args, version, zip_name)

    # Validate immediately with the same rules as the build
    entry, rep = validate_package(target)
    for warning in rep.warnings:
        print(f"warning: {warning}")
    if rep.errors:
        for error in rep.errors:
            print(f"error: {error}", file=sys.stderr)
        print(f"\npackages/{pid}/ created, but validation failed — fix the issues above.", file=sys.stderr)
        return 1

    print(f"Created packages/{pid}/ (status={'active' if entry else 'draft'}, version={version})")
    print("Next: python3 scripts/build_site.py   # or: python3 scripts/serve.py")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
