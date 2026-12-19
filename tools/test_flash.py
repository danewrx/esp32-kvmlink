import base64
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import zipfile

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

import flash


class InstallerTests(unittest.TestCase):
    def setUp(self):
        self.key = ec.generate_private_key(ec.SECP256R1())
        self.public = self.key.public_key().public_bytes(
            serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo,
        )
        image = bytearray(64)
        image[0], image[12] = 0xE9, 9
        self.image = bytes(image)
        self.manifest = {
            "schemaVersion": 1, "target": flash.BOARD, "version": "1.0.0",
            "bytes": len(self.image), "sha256": hashlib.sha256(self.image).hexdigest(),
        }

    def envelope(self, key=None):
        payload = json.dumps(self.manifest).encode()
        signature = (key or self.key).sign(payload, ec.ECDSA(hashes.SHA256()))
        return json.dumps({
            "payload": base64.b64encode(payload).decode(),
            "signature": base64.b64encode(signature).decode(),
        }).encode()

    def test_signed_release_verifies(self):
        flash.verify_release(self.image, self.envelope(), self.public, "1.0.0")

    def test_changed_firmware_and_another_signing_key_are_rejected(self):
        with self.assertRaises(ValueError):
            flash.verify_release(self.image + b"changed", self.envelope(), self.public, "1.0.0")
        other_key = ec.generate_private_key(ec.SECP256R1())
        with self.assertRaisesRegex(ValueError, "signature"):
            flash.verify_release(self.image, self.envelope(other_key), self.public, "1.0.0")

    def test_signed_wrong_model_or_version_are_rejected(self):
        self.manifest["target"] = "esp32-c6"
        with self.assertRaises(ValueError):
            flash.verify_release(self.image, self.envelope(), self.public, "1.0.0")
        self.manifest["target"] = flash.BOARD
        self.manifest["version"] = "2.0.0"
        with self.assertRaises(ValueError):
            flash.verify_release(self.image, self.envelope(), self.public, "1.0.0")

    def test_smaller_flash_is_rejected_before_writing(self):
        result = subprocess.CompletedProcess([], 0, stdout="Detected flash size: 8MB\n")
        with patch.object(flash.subprocess, "run", return_value=result) as run:
            with self.assertRaisesRegex(ValueError, "16 MB"):
                flash.check_board("COM4")
        self.assertIn("esp32s3", run.call_args.args[0])
        self.assertEqual("flash_id", run.call_args.args[0][-1])

    def test_source_archive_cannot_extract_a_link(self):
        archive = io.BytesIO()
        with tarfile.open(fileobj=archive, mode="w:gz") as bundle:
            entry = tarfile.TarInfo("source/link")
            entry.type = tarfile.SYMTYPE
            entry.linkname = "/tmp"
            bundle.addfile(entry)
        release = {
            "tag_name": "v1.0.0", "draft": False, "prerelease": False,
            "assets": [{"name": name, "browser_download_url": "https://github.com/" + name}
                       for name in (flash.STEM + ".bin", flash.STEM + "-update.json", "kvmlink-ota-public.pem")],
        }
        downloads = [json.dumps(release).encode(), self.image, self.envelope(), self.public, archive.getvalue()]
        with tempfile.TemporaryDirectory() as temporary, patch.object(flash, "fetch", side_effect=downloads):
            with self.assertRaisesRegex(ValueError, "unsupported file entries"):
                flash.prepare_release("v1.0.0", Path(temporary))

    def usb_bundle(self, application=None, layout=None):
        layout = layout or {"chip": "esp32s3", "flashMode": "dio", "flashFreq": "80m", "flashSize": "16MB",
                            "images": [{"offset": "0x0", "file": "bootloader.bin"}, {"offset": "0x10000", "file": "kvmlink.bin"}]}
        archive = io.BytesIO()
        with zipfile.ZipFile(archive, "w") as bundle:
            bundle.writestr("firmware/flash.json", json.dumps(layout))
            bundle.writestr("firmware/bootloader.bin", b"boot")
            bundle.writestr("firmware/kvmlink.bin", self.image if application is None else application)
        return archive.getvalue()

    def release_with_bundle(self, bundle, signed_hash):
        self.manifest["usbSha256"] = signed_hash
        release = {
            "tag_name": "v1.0.0", "draft": False, "prerelease": False,
            "assets": [{"name": name, "browser_download_url": "https://github.com/" + name}
                       for name in (flash.STEM + ".bin", flash.STEM + "-update.json", "kvmlink-ota-public.pem", flash.usb_bundle_name("v1.0.0"))],
        }
        return [json.dumps(release).encode(), self.image, self.envelope(), self.public, bundle]

    def test_signed_usb_bundle_gives_esptool_arguments_without_a_source_build(self):
        bundle = self.usb_bundle()
        with tempfile.TemporaryDirectory() as temporary, \
                patch.object(flash, "fetch", side_effect=self.release_with_bundle(bundle, hashlib.sha256(bundle).hexdigest())):
            tag, source, _, _, arguments = flash.prepare_release("v1.0.0", Path(temporary))
            self.assertEqual(("v1.0.0", None), (tag, source))
            self.assertEqual(["--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "16MB"], arguments[:6])
            self.assertEqual(["0x0", "0x10000"], arguments[6::2])
            self.assertEqual(self.image, Path(arguments[-1]).read_bytes())

    def test_usb_bundle_must_match_the_signed_hash_and_firmware(self):
        bundle = self.usb_bundle()
        with tempfile.TemporaryDirectory() as temporary, \
                patch.object(flash, "fetch", side_effect=self.release_with_bundle(bundle, "0" * 64)):
            with self.assertRaisesRegex(ValueError, "signed manifest"):
                flash.prepare_release("v1.0.0", Path(temporary))
        with tempfile.TemporaryDirectory() as temporary, self.assertRaisesRegex(ValueError, "signed firmware"):
            flash.read_usb_bundle(self.usb_bundle(application=b"other"), self.image, Path(temporary))
        unsafe = {"chip": "esp32s3", "flashMode": "dio", "flashFreq": "80m", "flashSize": "16MB",
                  "images": [{"offset": "0x0", "file": "../bootloader.bin"}]}
        with tempfile.TemporaryDirectory() as temporary, self.assertRaisesRegex(ValueError, "unexpected image"):
            flash.read_usb_bundle(self.usb_bundle(layout=unsafe), self.image, Path(temporary))


if __name__ == "__main__":
    unittest.main()
