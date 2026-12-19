#!/usr/bin/env python3
"""Install a stable KVMLink release over USB with future OTA updates enabled."""

import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile
from urllib.request import Request, urlopen
import venv

REPOSITORY = "danewrx/esp32-kvmlink"
BOARD = "esp32-s3-devkitc-1"
STEM = "kvmlink-" + BOARD
PACKAGES = {"platformio": "6.2.0", "esptool": "4.11.0"}
FLASH_SIZE = 16 * 1024 * 1024


def fetch(url, limit):
    request = Request(url, headers={"User-Agent": "KVMLink-USB-installer"})
    with urlopen(request, timeout=60) as response:
        body = response.read(limit + 1)
    if len(body) > limit:
        raise ValueError("Download exceeds the expected size.")
    return body


def tool_python(cache):
    environment = cache / "python"
    python = environment / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    if not python.is_file():
        print("Preparing the flashing tools. The first run needs an internet connection.", flush=True)
        venv.EnvBuilder(with_pip=True).create(environment)
    check = (
        "import importlib.metadata as m; "
        f"assert all(m.version(k) == v for k, v in {PACKAGES!r}.items())"
    )
    installed = subprocess.run([str(python), "-c", check], capture_output=True)
    if installed.returncode:
        subprocess.run(
            [str(python), "-m", "pip", "install", "--disable-pip-version-check",
             *(f"{name}=={version}" for name, version in PACKAGES.items())],
            check=True,
        )
    return python


def choose_port(selected, unattended):
    from serial.tools import list_ports

    ports = sorted(
        (port for port in list_ports.comports() if port.vid is not None),
        key=lambda port: port.device,
    )
    for index, port in enumerate(ports, 1):
        print(f"  {index}. {port.device} — {port.description}")
    if selected:
        return selected
    if unattended:
        raise ValueError("Supply --port when using --yes.")
    if not ports:
        raise ValueError("No USB serial ports found. Connect the board's USB-to-UART port with a data cable.")
    answer = input("Select the ESP32-S3 USB-to-UART port by number: ").strip()
    if not answer.isdigit() or not 1 <= int(answer) <= len(ports):
        raise ValueError("Choose a port number from the list.")
    return ports[int(answer) - 1].device


def check_board(port):
    result = subprocess.run(
        [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port, "flash_id"],
        capture_output=True, text=True,
    )
    print(result.stdout, end="")
    if result.returncode:
        print(result.stderr, file=sys.stderr, end="")
        result.check_returncode()
    if not re.search(r"Detected flash size:\s*16MB\b", result.stdout):
        raise ValueError("This installer requires the supported ESP32-S3 board with 16 MB flash.")


def verify_release(firmware, envelope, key_pem, version):
    import base64
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec

    signed = json.loads(envelope)
    payload = base64.b64decode(signed["payload"], validate=True)
    signature = base64.b64decode(signed["signature"], validate=True)
    key = serialization.load_pem_public_key(key_pem)
    if not isinstance(key, ec.EllipticCurvePublicKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ValueError("The release verification key must use ECDSA P-256.")
    try:
        key.verify(signature, payload, ec.ECDSA(hashes.SHA256()))
    except InvalidSignature as error:
        raise ValueError("The firmware update signature is invalid.") from error
    manifest = json.loads(payload)
    if (manifest["schemaVersion"] != 1 or manifest["target"] != BOARD
            or manifest["version"] != version or manifest["bytes"] != len(firmware)
            or manifest["sha256"] != hashlib.sha256(firmware).hexdigest()):
        raise ValueError("The signed manifest does not match the requested firmware.")
    if len(firmware) < 24 or firmware[0] != 0xE9 or firmware[12:14] != b"\x09\x00":
        raise ValueError("The release image is not an ESP32-S3 application.")
    return manifest


def usb_bundle_name(tag):
    return f"{STEM}-{tag}-usb.zip"


def read_usb_bundle(archive, firmware, directory):
    """Unpack the release's USB bundle and return esptool's write_flash arguments.
    The archive's checksum is already verified against the signed manifest."""
    with zipfile.ZipFile(io.BytesIO(archive)) as bundle:
        layout = json.loads(bundle.read("firmware/flash.json"))
        if (layout["chip"] != "esp32s3" or layout["flashMode"] not in ("qio", "qout", "dio", "dout")
                or not re.fullmatch(r"\d{2,3}m", layout["flashFreq"]) or layout["flashSize"] != "16MB"):
            raise ValueError("The USB bundle's flash settings are not for this board.")
        arguments = ["--flash_mode", layout["flashMode"], "--flash_freq", layout["flashFreq"], "--flash_size", layout["flashSize"]]
        for image in layout["images"]:
            name, offset = image["file"], image["offset"]
            if not re.fullmatch(r"[A-Za-z0-9_.-]+", name) or not re.fullmatch(r"0x[0-9a-f]+", offset) or int(offset, 16) >= FLASH_SIZE:
                raise ValueError("The USB bundle lists an unexpected image.")
            content = bundle.read("firmware/" + name)
            if name == "kvmlink.bin" and content != firmware:
                raise ValueError("The USB bundle's application does not match the signed firmware.")
            path = directory / name
            path.write_bytes(content)
            arguments += [offset, str(path)]
    if "kvmlink.bin" not in (image["file"] for image in layout["images"]):
        raise ValueError("The USB bundle does not include the application.")
    return arguments


def prepare_release(tag, directory):
    endpoint = "latest" if tag is None else "tags/" + tag
    release = json.loads(fetch(f"https://api.github.com/repos/{REPOSITORY}/releases/{endpoint}", 1024 * 1024))
    tag = release["tag_name"]
    if release["draft"] or release["prerelease"] or not re.fullmatch(r"v\d+\.\d+\.\d+", tag):
        raise ValueError("Choose a stable release tag such as v1.0.0.")
    assets = {asset["name"]: asset["browser_download_url"] for asset in release["assets"]}
    required = (STEM + ".bin", STEM + "-update.json", "kvmlink-ota-public.pem")
    for name in required:
        if name not in assets:
            raise ValueError(f"Release {tag} is missing {name}.")
    print(f"Downloading KVMLink {tag}.", flush=True)
    firmware = fetch(assets[STEM + ".bin"], 0x640000)
    envelope = fetch(assets[STEM + "-update.json"], 4096)
    key = fetch(assets["kvmlink-ota-public.pem"], 1024)
    manifest = verify_release(firmware, envelope, key, tag[1:])
    image = directory / (STEM + ".bin")
    image.write_bytes(firmware)
    public_key = directory / "kvmlink-ota-public.pem"
    public_key.write_bytes(key)
    bundle = usb_bundle_name(tag)
    if bundle in assets:
        # Newer releases ship the bootloader and partition files, so nothing needs building.
        archive = fetch(assets[bundle], 16 * 1024 * 1024)
        if manifest.get("usbSha256") != hashlib.sha256(archive).hexdigest():
            raise ValueError("The USB bundle does not match the signed manifest.")
        usb = directory / "usb"
        usb.mkdir()
        arguments = read_usb_bundle(archive, firmware, usb)
        print("Firmware signature and checksum verified.", flush=True)
        return tag, None, image, public_key, arguments
    archive = directory / "source.tar.gz"
    archive.write_bytes(fetch(f"https://codeload.github.com/{REPOSITORY}/tar.gz/refs/tags/{tag}", 32 * 1024 * 1024))
    source = directory / "source"
    with tarfile.open(archive) as bundle:
        members = bundle.getmembers()
        if any(not (member.isfile() or member.isdir()) for member in members):
            raise ValueError("The release source archive contains unsupported file entries.")
        bundle.extractall(source, filter="data")
    roots = list(source.iterdir())
    if len(roots) != 1 or not (roots[0] / "firmware/platformio.ini").is_file():
        raise ValueError("The release source archive has an unexpected layout.")
    print("Firmware signature and checksum verified.", flush=True)
    return tag, roots[0], image, public_key, None


def install(args, cache):
    port = None
    if not args.prepare_only:
        port = choose_port(args.port, args.yes)
        if not args.yes:
            consent = input(f"Install KVMLink on {port}? Type yes to continue: ").strip().lower()
            if consent != "yes":
                print("Installation cancelled.")
                return
        check_board(port)

    with tempfile.TemporaryDirectory(prefix="kvmlink-flash-") as temporary:
        tag, source, image, public_key, usb = prepare_release(args.version, Path(temporary))
        if usb:
            if args.prepare_only:
                print(f"KVMLink {tag} verified and prepared successfully.")
                return
            subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", port, "--baud", "460800",
                            "--before", "default_reset", "--after", "hard_reset", "write_flash", "-z", *usb], check=True)
            print(f"KVMLink {tag} installed with OTA updates enabled.")
            print("Join the board's setup Wi-Fi to configure a new device. Existing devices keep their saved settings.")
            return
        # Older releases: build the USB files from the tagged source with PlatformIO.
        environment = dict(
            os.environ,
            PLATFORMIO_CORE_DIR=str(cache / "platformio"),
            KVMLINK_OTA_REPO=REPOSITORY,
            KVMLINK_OTA_PUBLIC_KEY_FILE=str(public_key),
            KVMLINK_RELEASE_VERSION=tag[1:],
        )
        command = [sys.executable, "-m", "platformio", "run", "-d", str(source / "firmware"), "-e", BOARD]
        print("Preparing the USB bootloader and partition files. The first build can take several minutes.", flush=True)
        subprocess.run(command, env=environment, check=True)
        # Use the signed release application with the USB files built from its tag.
        application = source / "firmware/.pio/build" / BOARD / "firmware.bin"
        shutil.copyfile(image, application)
        if args.prepare_only:
            print(f"KVMLink {tag} verified and prepared successfully.")
            return
        subprocess.run(command + ["-t", "nobuild", "-t", "upload", "--upload-port", port],
                       env=environment, check=True)
    print(f"KVMLink {tag} installed with OTA updates enabled.")
    print("Join the board's setup Wi-Fi to configure a new device. Existing devices keep their saved settings.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="USB-to-UART port, for example COM4 or /dev/ttyUSB0")
    parser.add_argument("--version", help="stable release tag; defaults to the latest release")
    parser.add_argument("--yes", action="store_true", help="confirm installation on the specified --port")
    parser.add_argument("--prepare-only", action="store_true", help="verify and prepare the release without accessing a board")
    parser.add_argument("--cache-dir", type=Path, default=Path.home() / ".kvmlink" / "flasher",
                        help="directory for downloaded flashing tools")
    args = parser.parse_args()
    if sys.version_info < (3, 12):
        parser.error("Install Python 3.12 or newer to use this script.")
    if args.version and not re.fullmatch(r"v\d+\.\d+\.\d+", args.version):
        parser.error("--version must be a stable tag such as v1.0.0.")
    if args.yes and not args.port and not args.prepare_only:
        parser.error("--yes requires --port.")
    cache = args.cache_dir.expanduser().resolve()
    python = tool_python(cache)
    if Path(sys.prefix).resolve() != python.parent.parent.resolve():
        return subprocess.call([str(python), str(Path(__file__).resolve()), *sys.argv[1:]])
    install(args, cache)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\nInstallation interrupted.", file=sys.stderr)
        sys.exit(1)
    except (OSError, ValueError, KeyError, tarfile.TarError, subprocess.CalledProcessError) as error:
        print(f"Installation failed. {error}", file=sys.stderr)
        print("Check your connection and USB port. If the board will not connect, hold BOOT, press RESET, "
              "then release BOOT and retry.", file=sys.stderr)
        sys.exit(1)
