#!/usr/bin/env python3
"""Validate firmware packages, generate packages.json and assemble dist/.

Pipeline:
  1. Validate every packages/<id>/ (package.json + manifest.json + binaries).
  2. Skip packages whose status is "draft".
  3. Copy webui/ -> dist/, copy referenced firmware files -> dist/packages/<id>/.
  4. Write dist/packages.json.

Exit code is non-zero when any package fails validation (CI uses this).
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
SEMVER_RE = re.compile(r"^\d+\.\d+\.\d+(?:[-+][0-9A-Za-z.-]+)?$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
STATUSES = {"active", "draft"}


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
        return json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        rep.error(f"{rel}: invalid JSON ({exc})")
        return None


def require_text(value: object, field: str, rep: Reporter) -> str:
    if not isinstance(value, str) or not value.strip():
        rep.error(f"{field}: must be a non-empty string")
        return ""
    return value.strip()


def validate_package(pkg_dir: Path) -> tuple[dict | None, Reporter]:
    """Validate one package. Returns (index entry or None, reporter)."""
    rep = Reporter()
    pid = pkg_dir.name
    rel = f"packages/{pid}"

    if not ID_RE.match(pid):
        rep.error(f"{rel}: invalid package folder name (lowercase letters, digits, dashes only)")

    meta = load_json(pkg_dir / "package.json", f"{rel}/package.json", rep)
    manifest = load_json(pkg_dir / "manifest.json", f"{rel}/manifest.json", rep)
    if meta is None or manifest is None:
        return None, rep
    if not isinstance(meta, dict) or not isinstance(manifest, dict):
        rep.error(f"{rel}: package.json and manifest.json must be JSON objects")
        return None, rep

    # ---- package.json -----------------------------------------------------
    if meta.get("id") != pid:
        rep.error(f"{rel}/package.json: id '{meta.get('id')}' must equal folder name '{pid}'")

    name = meta.get("name") if isinstance(meta.get("name"), dict) else {}
    desc = meta.get("description") if isinstance(meta.get("description"), dict) else {}
    name_zh = require_text(name.get("zh"), f"{rel}/package.json: name.zh", rep)
    name_en = require_text(name.get("en"), f"{rel}/package.json: name.en", rep)
    desc_zh = require_text(desc.get("zh"), f"{rel}/package.json: description.zh", rep)
    desc_en = require_text(desc.get("en"), f"{rel}/package.json: description.en", rep)

    version = meta.get("version")
    if not isinstance(version, str) or not SEMVER_RE.match(version):
        rep.error(f"{rel}/package.json: version must look like 0.1.0 (got {version!r})")
        version = ""

    chip = meta.get("chipFamily")
    if chip not in CHIP_FAMILIES:
        rep.error(
            f"{rel}/package.json: chipFamily must be one of {sorted(CHIP_FAMILIES)} (got {chip!r})"
        )
        chip = ""

    status = meta.get("status", "active")
    if status not in STATUSES:
        rep.error(f"{rel}/package.json: status must be 'active' or 'draft' (got {status!r})")
        status = "active"

    tags_raw = meta.get("tags", [])
    tags: list[str] = []
    if not isinstance(tags_raw, list) or any(not isinstance(t, str) or not t.strip() for t in tags_raw):
        rep.error(f"{rel}/package.json: tags must be an array of non-empty strings")
    else:
        tags = [t.strip() for t in tags_raw]

    flash_mb = meta.get("flashSizeMB")
    if flash_mb in (None, 0):
        flash_mb = None
    elif isinstance(flash_mb, bool) or not isinstance(flash_mb, (int, float)) or flash_mb <= 0:
        rep.error(f"{rel}/package.json: flashSizeMB must be a positive number when set")
        flash_mb = None

    updated = meta.get("updated")
    if updated is not None and (not isinstance(updated, str) or not DATE_RE.match(updated)):
        rep.error(f"{rel}/package.json: updated must be a YYYY-MM-DD string when set")
        updated = None

    readme_path = pkg_dir / "README.md"
    if not readme_path.is_file():
        rep.warn(f"{rel}: README.md is missing")

    # ---- manifest.json (ESP Web Tools) ------------------------------------
    if manifest.get("version") != version or not isinstance(manifest.get("version"), str):
        rep.error(
            f"{rel}/manifest.json: version '{manifest.get('version')}' must match "
            f"package.json version '{version}'"
        )

    raw_builds = manifest.get("builds")
    if not isinstance(raw_builds, list):
        rep.error(f"{rel}/manifest.json: builds must be an array")
        raw_builds = []

    if status == "draft":
        rep.warn(f"{rel}: status is 'draft' — skipped from the site until set to 'active'")
        return None, rep

    if not raw_builds:
        rep.error(f"{rel}/manifest.json: active package needs at least one entry in builds[]")
        return None, rep

    pkg_root = pkg_dir.resolve()
    index_builds: list[dict] = []
    seen_chips: list[str] = []
    seen_paths: list[str] = []

    for i, build in enumerate(raw_builds):
        where = f"{rel}/manifest.json: builds[{i}]"
        if not isinstance(build, dict):
            rep.error(f"{where}: must be an object")
            continue
        build_chip = build.get("chipFamily")
        if build_chip not in CHIP_FAMILIES:
            rep.error(f"{where}.chipFamily must be one of {sorted(CHIP_FAMILIES)} (got {build_chip!r})")
        else:
            seen_chips.append(build_chip)

        parts = build.get("parts")
        if not isinstance(parts, list) or not parts:
            rep.error(f"{where}.parts: must be a non-empty array")
            continue

        files: list[dict] = []
        for j, part in enumerate(parts):
            pwhere = f"{where}.parts[{j}]"
            if not isinstance(part, dict):
                rep.error(f"{pwhere}: must be an object")
                continue
            path = part.get("path")
            offset = part.get("offset")
            if not isinstance(path, str) or not path.startswith("firmware/"):
                rep.error(f"{pwhere}.path: must be a relative path under firmware/ (got {path!r})")
                continue
            if isinstance(offset, bool) or not isinstance(offset, int) or offset < 0:
                rep.error(f"{pwhere}.offset: must be a non-negative integer (got {offset!r})")
                continue

            file_path = (pkg_dir / path).resolve()
            try:
                file_path.relative_to(pkg_root)
            except ValueError:
                rep.error(f"{pwhere}.path: escapes the package folder")
                continue
            if not file_path.is_file():
                rep.error(f"{pwhere}.path: file not found: {rel}/{path}")
                continue
            size = file_path.stat().st_size
            if size == 0:
                rep.error(f"{pwhere}.path: file is empty: {rel}/{path}")
                continue
            if path not in seen_paths:
                seen_paths.append(path)
            files.append({"path": path, "offset": offset, "size": size})

        if files:
            index_builds.append({"chipFamily": build_chip or chip, "files": files})

    if chip and chip not in seen_chips:
        rep.error(
            f"{rel}/package.json: chipFamily '{chip}' is not covered by manifest builds "
            f"({', '.join(seen_chips) or 'none'})"
        )

    if rep.errors:
        return None, rep

    entry = {
        "id": pid,
        "name": {"zh": name_zh, "en": name_en},
        "description": {"zh": desc_zh, "en": desc_en},
        "version": version,
        "chipFamily": chip,
        "tags": tags,
        "updated": updated or dt.date.today().isoformat(),
        "manifest": f"packages/{pid}/manifest.json",
        "readme": readme_path.is_file(),
        "builds": index_builds,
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

    # 1. Static WebUI
    shutil.copytree(WEBUI_DIR, resolved_dist, dirs_exist_ok=True)

    # 2. Referenced firmware files only
    for entry in entries:
        pid = entry["id"]
        src_pkg = PACKAGES_DIR / pid
        dest_pkg = resolved_dist / "packages" / pid
        dest_pkg.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src_pkg / "manifest.json", dest_pkg / "manifest.json")
        for build in entry["builds"]:
            for file in build["files"]:
                src = src_pkg / file["path"]
                dst = resolved_dist / "packages" / pid / file["path"]
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, dst)

    # 3. Index consumed by the WebUI
    payload = {
        "schemaVersion": 1,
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

    if not WEBUI_DIR.is_dir():
        print("error: webui/ directory is missing", file=sys.stderr)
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
        scanned += 1
        entry, rep = validate_package(pkg_dir)
        all_errors.extend(rep.errors)
        all_warnings.extend(rep.warnings)
        if entry is not None:
            entries.append(entry)

    for w in all_warnings:
        print(f"warning: {w}")
    if all_errors:
        for e in all_errors:
            print(f"error: {e}", file=sys.stderr)
        print(
            f"\nBuild failed: {len(all_errors)} error(s) in {scanned} package(s).",
            file=sys.stderr,
        )
        return 1

    dist = Path(args.out)
    if not dist.is_absolute():
        dist = ROOT / dist

    assemble_dist(entries, dist)

    names = ", ".join(e["id"] for e in entries) or "(none)"
    print(f"Scanned {scanned} package(s); {len(entries)} active, {scanned - len(entries)} skipped (draft).")
    print(f"Active packages: {names}")
    print(f"Built site -> {dist}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
