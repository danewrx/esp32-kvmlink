#!/usr/bin/env python3
"""Package an ESP32-S3 application image and its signed OTA manifest."""
import argparse
import base64
import hashlib
import json
import re
import struct
import subprocess
from pathlib import Path

TARGET = "esp32-s3-devkitc-1"
STEM = f"kvmlink-{TARGET}"
MAX_SIZE = 0x640000


def release_version(tag):
    if not re.fullmatch(r"v(?:0|[1-9][0-9]{0,6})(?:\.(?:0|[1-9][0-9]{0,6})){2}", tag):
        raise ValueError("The release tag must be vMAJOR.MINOR.PATCH.")
    version = tag[1:]
    if any(int(part) > 1_000_000 for part in version.split(".")):
        raise ValueError("Version components must be at most 1,000,000.")
    return version


def package(image, version, signing_key, output):
    data = image.read_bytes()
    # ESP image header magic and chip ID. A merged serial flash image has a different layout.
    if not 24 <= len(data) <= MAX_SIZE or data[0] != 0xe9 or struct.unpack_from("<H", data, 12)[0] != 9:
        raise ValueError("Use the ESP32-S3 firmware.bin application image from PlatformIO.")
    key_details = subprocess.check_output(["openssl", "pkey", "-in", str(signing_key), "-pubout", "-text_pub", "-noout"])
    if b"ASN1 OID: prime256v1" not in key_details:
        raise ValueError("The release signing key must use ECDSA P-256 (prime256v1).")
    payload = json.dumps({"schemaVersion": 1, "target": TARGET, "version": version, "bytes": len(data),
                          "sha256": hashlib.sha256(data).hexdigest()}, separators=(",", ":")).encode("ascii")
    signature = subprocess.check_output(["openssl", "dgst", "-sha256", "-sign", str(signing_key)], input=payload)
    envelope = {"payload": base64.b64encode(payload).decode("ascii"), "signature": base64.b64encode(signature).decode("ascii")}
    output.mkdir(parents=True, exist_ok=True)
    (output / f"{STEM}.bin").write_bytes(data)
    (output / f"{STEM}-update.json").write_text(json.dumps(envelope, separators=(",", ":")) + "\n", encoding="ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--signing-key", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        package(args.image, release_version(args.tag), args.signing_key, args.output)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"OTA release: {error}\n")


if __name__ == "__main__":
    main()
