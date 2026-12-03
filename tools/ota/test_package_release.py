import base64
import hashlib
import json
import subprocess
import tempfile
import unittest
from pathlib import Path

from package_release import STEM, package, release_version


class ReleasePackageTests(unittest.TestCase):
    def test_manifest_signature_binds_the_exact_firmware_and_version(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            private = root / 'private.pem'
            public = root / 'public.pem'
            image = root / 'firmware.bin'
            output = root / 'release'
            signature = root / 'signature'
            data = bytearray(128)
            data[0], data[12] = 0xe9, 9
            image.write_bytes(data)
            subprocess.run(['openssl', 'genpkey', '-algorithm', 'EC', '-pkeyopt', 'ec_paramgen_curve:prime256v1', '-out', str(private)], check=True)
            subprocess.run(['openssl', 'pkey', '-in', str(private), '-pubout', '-out', str(public)], check=True)
            package(image, release_version('v1.2.3'), private, output)
            envelope = json.loads((output / f'{STEM}-update.json').read_text())
            payload = base64.b64decode(envelope['payload'])
            signature.write_bytes(base64.b64decode(envelope['signature']))
            verify = ['openssl', 'dgst', '-sha256', '-verify', str(public), '-signature', str(signature)]
            self.assertEqual(0, subprocess.run(verify, input=payload, capture_output=True).returncode)
            self.assertNotEqual(0, subprocess.run(verify, input=payload.replace(b'1.2.3', b'1.2.4'), capture_output=True).returncode)
            copied = (output / f'{STEM}.bin').read_bytes()
            self.assertEqual(data, copied)
            manifest = json.loads(payload)
            self.assertEqual('1.2.3', manifest['version'])
            self.assertEqual('esp32-s3-devkitc-1', manifest['target'])
            self.assertEqual(len(copied), manifest['bytes'])
            self.assertEqual(hashlib.sha256(copied).hexdigest(), manifest['sha256'])
            data[12] = 13  # ESP32-C6
            image.write_bytes(data)
            with self.assertRaisesRegex(ValueError, 'ESP32-S3'):
                package(image, '1.2.3', private, output)

    def test_only_numeric_stable_tags_can_be_published(self):
        for invalid in ('1.2.3', 'v1.2.3-rc.1', 'v1.02.3', 'v1000001.2.3'):
            with self.subTest(tag=invalid), self.assertRaises(ValueError):
                release_version(invalid)
