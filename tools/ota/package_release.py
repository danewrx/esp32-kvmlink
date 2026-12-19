#!/usr/bin/env python3
"""Package an ESP32-S3 application image, its signed OTA manifest and a USB flashing bundle."""
import argparse
import base64
import hashlib
import io
import json
import re
import struct
import subprocess
import zipfile
from pathlib import Path

TARGET = "esp32-s3-devkitc-1"
STEM = f"kvmlink-{TARGET}"
MAX_SIZE = 0x640000
APPLICATION = "kvmlink.bin"
SAFE_NAME = re.compile(r"[A-Za-z0-9_.-]+")


def release_version(tag):
    if not re.fullmatch(r"v(?:0|[1-9][0-9]{0,6})(?:\.(?:0|[1-9][0-9]{0,6})){2}", tag):
        raise ValueError("The release tag must be vMAJOR.MINOR.PATCH.")
    version = tag[1:]
    if any(int(part) > 1_000_000 for part in version.split(".")):
        raise ValueError("Version components must be at most 1,000,000.")
    return version


def usb_bundle_name(version):
    # Versioned, unlike the OTA assets: boards find those by fixed name, people keep this one as a download.
    return f"{STEM}-v{version}-usb.zip"


def usb_bundle(layout_path, application):
    """Zip the bootloader, partition table and other images PlatformIO would flash, plus the signed
    application, under firmware/ with a flash.json giving each file's offset and the esptool flash settings."""
    layout = json.loads(layout_path.read_text())
    if layout["chip"] != "esp32s3":
        raise ValueError("The USB layout is not for an ESP32-S3.")
    files = {}
    images = []
    for image in layout["images"]:
        path = Path(image["path"])
        if not SAFE_NAME.fullmatch(path.name) or path.name in files or path.name == APPLICATION:
            raise ValueError(f"Unexpected USB image name: {path.name}")
        files[path.name] = path.read_bytes()
        images.append({"offset": hex(int(image["offset"], 0)), "file": path.name})
    files[APPLICATION] = application
    images.append({"offset": hex(int(layout["application"]["offset"], 0)), "file": APPLICATION})
    flash = {key: layout[key] for key in ("chip", "flashMode", "flashFreq", "flashSize")}
    files["flash.json"] = (json.dumps({**flash, "images": images}, indent=2) + "\n").encode()
    archive = io.BytesIO()
    with zipfile.ZipFile(archive, "w") as bundle:
        for name, content in files.items():
            entry = zipfile.ZipInfo("firmware/" + name, date_time=(1980, 1, 1, 0, 0, 0))  # fixed time: reproducible zip
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            bundle.writestr(entry, content)
    return archive.getvalue()


def package(image, version, signing_key, output, layout=None):
    data = image.read_bytes()
    # ESP image header magic and chip ID. A merged serial flash image has a different layout.
    if not 24 <= len(data) <= MAX_SIZE or data[0] != 0xe9 or struct.unpack_from("<H", data, 12)[0] != 9:
        raise ValueError("Use the ESP32-S3 firmware.bin application image from PlatformIO.")
    key_details = subprocess.check_output(["openssl", "pkey", "-in", str(signing_key), "-pubout", "-text_pub", "-noout"])
    if b"ASN1 OID: prime256v1" not in key_details:
        raise ValueError("The release signing key must use ECDSA P-256 (prime256v1).")
    manifest = {"schemaVersion": 1, "target": TARGET, "version": version, "bytes": len(data),
                "sha256": hashlib.sha256(data).hexdigest()}
    bundle = usb_bundle(layout, data) if layout else None
    if bundle:
        # Signed with the rest, so the USB installer can trust the bootloader and partition table too. Boards ignore it.
        manifest["usbSha256"] = hashlib.sha256(bundle).hexdigest()
    payload = json.dumps(manifest, separators=(",", ":")).encode("ascii")
    signature = subprocess.check_output(["openssl", "dgst", "-sha256", "-sign", str(signing_key)], input=payload)
    envelope = {"payload": base64.b64encode(payload).decode("ascii"), "signature": base64.b64encode(signature).decode("ascii")}
    output.mkdir(parents=True, exist_ok=True)
    (output / f"{STEM}.bin").write_bytes(data)
    (output / f"{STEM}-update.json").write_text(json.dumps(envelope, separators=(",", ":")) + "\n", encoding="ascii")
    if bundle:
        (output / usb_bundle_name(version)).write_bytes(bundle)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--signing-key", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--flash-layout", type=Path, help="flash.json written by the build; adds the USB bundle")
    args = parser.parse_args()
    try:
        package(args.image, release_version(args.tag), args.signing_key, args.output, args.flash_layout)
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"OTA release: {error}\n")


if __name__ == "__main__":
    main()
