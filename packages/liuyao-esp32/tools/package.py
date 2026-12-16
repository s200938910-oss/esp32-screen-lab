#!/usr/bin/env python3
"""Build and package firmware for the board's offline web flasher."""

import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
ENVIRONMENT = 'esp32-c3-devkitm-1'
SECTOR = 4096
FLASH_BYTES = 4 * 1024 * 1024


def images_from_build(pio):
    command = [pio, 'run', '-e', ENVIRONMENT]
    subprocess.run(command, cwd=ROOT, check=True)
    env = subprocess.check_output(command + ['-t', 'envdump'], cwd=ROOT, text=True)
    extras = re.search(r"'FLASH_EXTRA_IMAGES':\s*(\[.*?\]),", env, re.S)
    app = re.search(r"'ESP32_APP_OFFSET':\s*'(0x[0-9a-fA-F]+)'", env)
    if not extras or not app:
        raise ValueError('Could not read the flash offsets from PlatformIO')
    images = [(int(offset, 0), Path(path)) for offset, path in ast.literal_eval(extras[1])]
    if {path.name for _, path in images} != {'bootloader.bin', 'partitions.bin', 'boot_app0.bin'}:
        raise ValueError('Unexpected auxiliary flash images')
    built = next(path.parent for _, path in images if path.name == 'partitions.bin')
    images.append((int(app[1], 0), built / 'firmware.bin'))
    return sorted(images)


def validate_app_partition(table, app_offset, bin_size):
    for i in range(0, len(table) - 31, 32):
        magic, kind, _, offset, size = struct.unpack_from('<HBBII', table, i)
        if magic != 0x50aa:
            break
        if kind == 0 and offset == app_offset and bin_size <= size:
            return
    raise ValueError('The application does not fit in the configured app partition')


def package(pio):
    images = images_from_build(pio)
    manifest = {
        'name': '六爻',
        'version': '1.0.0',
        'builds': [{'chipFamily': 'ESP32-C3', 'parts': []}],
        'fontLicense': (ROOT / 'data/OFL-Noto-Sans-CJK.txt').read_text(encoding='utf-8'),
    }
    parts = manifest['builds'][0]['parts']
    blobs = {}
    previous_end = 0
    for address, path in images:
        data = path.read_bytes()
        if not data or address % SECTOR or address < previous_end or address + len(data) > FLASH_BYTES:
            raise ValueError(f'{path.name} has an invalid flash interval')
        previous_end = (address + len(data) + SECTOR - 1) // SECTOR * SECTOR
        if path.name == 'firmware.bin':
            validate_app_partition(blobs['partitions.bin'], address, len(data))
        blobs[path.name] = data
        parts.append({'path': path.name, 'offset': address, 'sha256': hashlib.sha256(data).hexdigest()})

    output = ROOT / 'firmware' / '六爻-ESP32-C3-烧录包.zip'
    output.parent.mkdir(exist_ok=True)
    with ZipFile(output, 'w', ZIP_DEFLATED) as archive:
        archive.writestr('manifest.json', json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')
        for name, data in blobs.items():
            archive.writestr(name, data)
    with ZipFile(output) as archive:
        if archive.testzip() or json.loads(archive.read('manifest.json')) != manifest:
            raise ValueError('Invalid ZIP or manifest')
        for part in parts:
            if hashlib.sha256(archive.read(part['path'])).hexdigest() != part['sha256']:
                raise ValueError(f"Invalid SHA-256 for {part['path']}")
    print(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pio', default='pio', help='path to the PlatformIO command')
    package(parser.parse_args().pio)
