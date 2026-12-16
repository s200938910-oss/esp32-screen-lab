#!/usr/bin/env python3
"""Validate firmware packages, generate packages.json and assemble dist/.

Repository layout:
  webui/index.html              single-file flasher page (deployed at site root)
  packages/<id>/package.json    package metadata (bilingual name/description, version, ...)
  packages/<id>/firmware/*.zip  flashable package: manifest.json + *.bin at ZIP root

Pipeline:
  1. Validate every packages/<id>/ and the firmware ZIP it points to.
  2. Skip packages whose status is "draft".
  3. Copy webui/ -> dist/, copy firmware ZIPs -> dist/packages/<id>/...
  4. Write dist/packages.json (consumed by the hosted-package loader in the page).

Exit code is non-zero when any package fails validation (CI uses this).
"""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import math
import re
import shutil
import sys
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parent.parent
PACKAGES_DIR = ROOT / "packages"
WEBUI_DIR = ROOT / "webui"
DEFAULT_DIST = ROOT / "dist"

CHIP_FAMILIES = {
    "ESP32",
    "ESP32-S2",
    "ESP32-S3",
    "ESP32-C3",
    "ESP32-C6",
    "ESP32-H2",
    "ESP32-P4",
}
ID_RE = re.compile(r"^[a-z0-9][a-z0-9-]{0,38}[a-z0-9]$")
VERSION_RE = re.compile(r"^[0-9A-Za-z][0-9A-Za-z._-]{0,31}$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
BIN_NAME_RE = re.compile(r"^[A-Za-z0-9_][A-Za-z0-9_.-]*\.bin$", re.IGNORECASE)
STATUSES = {"active", "draft"}
SECTOR_SIZE = 4096

# Capabilities hard-coded in webui/index.html (ESP32-C3 flasher, 4 MB flash target).
TARGET_CHIP = "ESP32-C3"
MAX_FLASH_BYTES = 4 * 1024 * 1024


class Reporter:
    def __init__(self) -> None:
        self.errors: list[str] = []
        self.warnings: list[str] = []

    def error(self, msg: str) -> None:
        self.errors.append(msg)

    def warn(self, msg: str) -> None:
        self.warnings.append(msg)


def load_json(path: Path, rel: str, rep: Reporter) -> dict | None:
    if not path.is_file():
        rep.error(f"{rel}: file is missing")
        return None
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        rep.error(f"{rel}: invalid JSON ({exc})")
        return None
    if not isinstance(data, dict):
        rep.error(f"{rel}: must be a JSON object")
        return None
    return data


def require_text(value: object, field: str, rep: Reporter) -> str:
    if not isinstance(value, str) or not value.strip():
        rep.error(f"{field}: must be a non-empty string")
        return ""
    return value.strip()


def sector_end(address: int, length: int) -> int:
    return int(math.ceil((address + length) / SECTOR_SIZE)) * SECTOR_SIZE


def validate_firmware_zip(
    zip_path: Path,
    rel_zip: str,
    version: str,
    chip: str,
    flash_mb: float | None,
    rep: Reporter,
) -> str | None:
    """Validate the flashable ZIP the same way webui/index.html will consume it.

    Returns the SHA-256 hex digest of the ZIP when valid, otherwise None.
    """
    if not zip_path.is_file():
        rep.error(f"{rel_zip}: firmware file not found")
        return None
    if zip_path.stat().st_size == 0:
        rep.error(f"{rel_zip}: firmware file is empty")
        return None
    if zip_path.stat().st_size > MAX_FLASH_BYTES + 65536:
        rep.error(f"{rel_zip}: ZIP is larger than the 4 MB flash capacity of the current flasher")
        return None

    try:
        with zipfile.ZipFile(zip_path) as archive:
            if archive.testzip() is not None:
                rep.error(f"{rel_zip}: corrupted ZIP entry")
                return None
            names = archive.namelist()
            if "manifest.json" not in names:
                rep.error(f"{rel_zip}: manifest.json must sit at the ZIP root")
                return None
            try:
                manifest = json.loads(archive.read("manifest.json").decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                rep.error(f"{rel_zip}: manifest.json is not valid UTF-8 JSON ({exc})")
                return None
            if not isinstance(manifest, dict):
                rep.error(f"{rel_zip}: manifest.json must be a JSON object")
                return None

            manifest_name = manifest.get("name")
            if not isinstance(manifest_name, str) or not manifest_name.strip():
                rep.error(f"{rel_zip}: manifest.json name must be a non-empty string")
            manifest_version = manifest.get("version")
            if not isinstance(manifest_version, str) or not manifest_version.strip():
                rep.error(f"{rel_zip}: manifest.json version must be a non-empty string")
            elif version and manifest_version != version:
                rep.error(
                    f"{rel_zip}: manifest.json version '{manifest_version}' must match "
                    f"package.json version '{version}'"
                )

            builds = manifest.get("builds")
            if not isinstance(builds, list) or not builds:
                rep.error(f"{rel_zip}: manifest.json builds must be a non-empty array")
                return None
            build = next(
                (b for b in builds if isinstance(b, dict) and b.get("chipFamily") == chip),
                None,
            )
            if build is None:
                rep.error(f"{rel_zip}: manifest.json builds has no entry for chipFamily '{chip}'")
                return None
            parts = build.get("parts")
            if not isinstance(parts, list) or not parts:
                rep.error(f"{rel_zip}: builds[chipFamily={chip}].parts must be a non-empty array")
                return None

            flash_bytes = MAX_FLASH_BYTES
            if flash_mb:
                flash_bytes = min(int(flash_mb * 1024 * 1024), MAX_FLASH_BYTES)
            ranges: list[tuple[int, int, str]] = []
            for i, part in enumerate(parts):
                where = f"{rel_zip}: builds[chipFamily={chip}].parts[{i}]"
                if not isinstance(part, dict):
                    rep.error(f"{where}: must be an object")
                    continue
                part_path = part.get("path")
                offset = part.get("offset")
                if not isinstance(part_path, str) or not BIN_NAME_RE.match(part_path):
                    rep.error(
                        f"{where}.path: must be a *.bin file name at the ZIP root (got {part_path!r})"
                    )
                    continue
                if (
                    isinstance(offset, bool)
                    or not isinstance(offset, int)
                    or offset < 0
                    or offset % SECTOR_SIZE
                ):
                    rep.error(
                        f"{where}.offset: must be a non-negative multiple of {SECTOR_SIZE} (got {offset!r})"
                    )
                    continue
                if part_path not in names:
                    rep.error(f"{where}.path: '{part_path}' is missing from the ZIP")
                    continue
                data = archive.read(part_path)
                if len(data) == 0:
                    rep.error(f"{where}.path: '{part_path}' is empty")
                    continue
                if offset + len(data) > flash_bytes:
                    rep.error(
                        f"{where}: '{part_path}' at 0x{offset:X} exceeds the 4 MB flash capacity"
                    )
                    continue
                expected_sha = part.get("sha256")
                if expected_sha is not None:
                    actual_sha = hashlib.sha256(data).hexdigest()
                    if not isinstance(expected_sha, str) or expected_sha.lower() != actual_sha:
                        rep.error(f"{where}: sha256 mismatch for '{part_path}'")
                        continue
                ranges.append((offset, len(data), part_path))

            ranges.sort()
            for prev, cur in zip(ranges, ranges[1:]):
                if sector_end(prev[0], prev[1]) > cur[0]:
                    rep.error(f"{rel_zip}: flash regions overlap between '{prev[2]}' and '{cur[2]}'")
                    break
    except zipfile.BadZipFile:
        rep.error(f"{rel_zip}: not a valid ZIP file")
        return None

    return hashlib.sha256(zip_path.read_bytes()).hexdigest()


def validate_package(pkg_dir: Path) -> tuple[dict | None, Reporter]:
    """Validate one package. Returns (index entry or None, reporter)."""
    rep = Reporter()
    pid = pkg_dir.name
    rel = f"packages/{pid}"

    if not ID_RE.match(pid):
        rep.error(f"{rel}: invalid package folder name (lowercase letters, digits, dashes only)")

    meta = load_json(pkg_dir / "package.json", f"{rel}/package.json", rep)
    if meta is None:
        return None, rep

    if meta.get("id") != pid:
        rep.error(f"{rel}/package.json: id '{meta.get('id')}' must equal folder name '{pid}'")

    name = meta.get("name") if isinstance(meta.get("name"), dict) else {}
    desc = meta.get("description") if isinstance(meta.get("description"), dict) else {}
    name_zh = require_text(name.get("zh"), f"{rel}/package.json: name.zh", rep)
    name_en = require_text(name.get("en"), f"{rel}/package.json: name.en", rep)
    desc_zh = require_text(desc.get("zh"), f"{rel}/package.json: description.zh", rep)
    desc_en = require_text(desc.get("en"), f"{rel}/package.json: description.en", rep)

    version = meta.get("version")
    if not isinstance(version, str) or not VERSION_RE.match(version):
        rep.error(
            f"{rel}/package.json: version must be a non-empty token like 0.1.0 or 2026.12.16"
        )
        version = ""

    chip = meta.get("chipFamily")
    if chip not in CHIP_FAMILIES:
        rep.error(
            f"{rel}/package.json: chipFamily must be one of {sorted(CHIP_FAMILIES)} (got {chip!r})"
        )
        chip = ""
    elif chip != TARGET_CHIP:
        rep.error(
            f"{rel}/package.json: chipFamily '{chip}' is not supported by the current webui "
            f"flasher (it targets {TARGET_CHIP} with 4 MB flash)"
        )
        chip = ""

    status = meta.get("status", "active")
    if status not in STATUSES:
        rep.error(f"{rel}/package.json: status must be 'active' or 'draft' (got {status!r})")
        status = "active"

    tags_raw = meta.get("tags", [])
    tags: list[str] = []
    if not isinstance(tags_raw, list) or any(
        not isinstance(t, str) or not t.strip() for t in tags_raw
    ):
        rep.error(f"{rel}/package.json: tags must be an array of non-empty strings")
    else:
        tags = [t.strip() for t in tags_raw]

    flash_mb = meta.get("flashSizeMB")
    if flash_mb in (None, 0):
        flash_mb = None
    elif isinstance(flash_mb, bool) or not isinstance(flash_mb, (int, float)) or flash_mb <= 0:
        rep.error(f"{rel}/package.json: flashSizeMB must be a positive number when set")
        flash_mb = None
    elif flash_mb > MAX_FLASH_BYTES // (1024 * 1024):
        rep.error(
            f"{rel}/package.json: flashSizeMB cannot exceed 4 (the current webui flasher "
            "targets 4 MB flash)"
        )
        flash_mb = 4

    updated = meta.get("updated")
    if updated is not None and (not isinstance(updated, str) or not DATE_RE.match(updated)):
        rep.error(f"{rel}/package.json: updated must be a YYYY-MM-DD string when set")
        updated = None

    if not (pkg_dir / "README.md").is_file():
        rep.warn(f"{rel}: README.md is missing")

    if status == "draft":
        rep.warn(f"{rel}: status is 'draft' — skipped from the site until set to 'active'")
        return None, rep

    firmware = meta.get("firmware")
    if not isinstance(firmware, str) or not firmware.strip():
        rep.error(f"{rel}/package.json: firmware must point to a ZIP inside the package folder")
        return None, rep
    firmware = firmware.strip()
    rel_zip = f"{rel}/{firmware}"
    pkg_root = pkg_dir.resolve()
    zip_path = (pkg_dir / firmware).resolve()
    try:
        zip_path.relative_to(pkg_root)
    except ValueError:
        rep.error(f"{rel}/package.json: firmware path escapes the package folder")
        return None, rep
    if PurePosixPath(firmware).suffix.lower() != ".zip":
        rep.error(f"{rel}/package.json: firmware must be a .zip archive (got {firmware!r})")
        return None, rep

    sha256 = None
    if version and chip:
        sha256 = validate_firmware_zip(zip_path, rel_zip, version, chip, flash_mb, rep)
    if rep.errors or sha256 is None:
        return None, rep

    entry = {
        "id": pid,
        "name": {"zh": name_zh, "en": name_en},
        "description": {"zh": desc_zh, "en": desc_en},
        "version": version,
        "chipFamily": chip,
        "tags": tags,
        "updated": updated or dt.date.today().isoformat(),
        "firmware": f"packages/{pid}/{firmware}",
        "firmwareSize": zip_path.stat().st_size,
        "firmwareSha256": sha256,
        "readme": (pkg_dir / "README.md").is_file(),
    }
    if flash_mb is not None:
        entry["flashSizeMB"] = flash_mb
    return entry, rep


def assemble_dist(entries: list[dict], dist: Path) -> None:
    resolved_root = ROOT.resolve()
    resolved_dist = dist.resolve()
    if resolved_dist in {Path("/"), Path.home().resolve(), resolved_root}:
        raise SystemExit(f"refusing to clean unsafe output directory: {resolved_dist}")

    if resolved_dist.exists():
        shutil.rmtree(resolved_dist)
    resolved_dist.mkdir(parents=True)

    # 1. Static flasher page
    shutil.copytree(WEBUI_DIR, resolved_dist, dirs_exist_ok=True)

    # 2. Firmware ZIPs of active packages
    for entry in entries:
        src = ROOT / entry["firmware"]
        dst = resolved_dist / entry["firmware"]
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)

    # 3. Index consumed by the page's hosted-package loader
    payload = {
        "schemaVersion": 2,
        "generatedAt": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "packages": entries,
    }
    (resolved_dist / "packages.json").write_text(
        json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate packages and build dist/")
    parser.add_argument("--out", default=str(DEFAULT_DIST), help="output directory (default: dist/)")
    args = parser.parse_args()

    if not WEBUI_DIR.is_dir() or not (WEBUI_DIR / "index.html").is_file():
        print("error: webui/index.html is missing", file=sys.stderr)
        return 1
    if not PACKAGES_DIR.is_dir():
        print("error: packages/ directory is missing", file=sys.stderr)
        return 1

    entries: list[dict] = []
    all_errors: list[str] = []
    all_warnings: list[str] = []
    scanned = 0

    for pkg_dir in sorted(PACKAGES_DIR.iterdir()):
        if not pkg_dir.is_dir() or pkg_dir.name.startswith(("_", ".")):
            continue
        if not (pkg_dir / "package.json").is_file():
            continue
        scanned += 1
        entry, rep = validate_package(pkg_dir)
        all_errors.extend(rep.errors)
        all_warnings.extend(rep.warnings)
        if entry is not None:
            entries.append(entry)

    for warning in all_warnings:
        print(f"warning: {warning}")
    if all_errors:
        for error in all_errors:
            print(f"error: {error}", file=sys.stderr)
        print(
            f"\nBuild failed: {len(all_errors)} error(s) in {scanned} package(s).",
            file=sys.stderr,
        )
        return 1

    dist = Path(args.out)
    if not dist.is_absolute():
        dist = ROOT / dist

    assemble_dist(entries, dist)

    names = ", ".join(f"{e['id']}@{e['version']}" for e in entries) or "(none)"
    print(
        f"Scanned {scanned} package(s); {len(entries)} active, "
        f"{scanned - len(entries)} skipped (draft)."
    )
    print(f"Active packages: {names}")
    print(f"Built site -> {dist}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
