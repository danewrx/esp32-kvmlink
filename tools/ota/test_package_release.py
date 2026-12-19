import base64
import hashlib
import io
import json
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

from package_release import STEM, package, release_version, usb_bundle_name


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

    def test_usb_bundle_holds_each_image_at_its_offset_and_is_signed(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            private = root / 'private.pem'
            subprocess.run(['openssl', 'genpkey', '-algorithm', 'EC', '-pkeyopt', 'ec_paramgen_curve:prime256v1', '-out', str(private)], check=True)
            data = bytearray(128)
            data[0], data[12] = 0xe9, 9
            image = root / 'firmware.bin'
            image.write_bytes(data)
            (root / 'bootloader.bin').write_bytes(b'boot')
            (root / 'partitions.bin').write_bytes(b'table')
            layout = root / 'flash.json'
            layout.write_text(json.dumps({
                'chip': 'esp32s3', 'flashMode': 'dio', 'flashFreq': '80m', 'flashSize': '16MB',
                'images': [{'offset': '0x0000', 'path': str(root / 'bootloader.bin')}, {'offset': '0x8000', 'path': str(root / 'partitions.bin')}],
                'application': {'offset': '0x10000', 'path': str(image)},
            }))
            output = root / 'release'
            package(image, '1.2.3', private, output, layout)
            bundle = (output / usb_bundle_name('1.2.3')).read_bytes()
            manifest = json.loads(base64.b64decode(json.loads((output / f'{STEM}-update.json').read_text())['payload']))
            self.assertEqual('kvmlink-esp32-s3-devkitc-1-v1.2.3-usb.zip', usb_bundle_name('1.2.3'))
            self.assertEqual(hashlib.sha256(bundle).hexdigest(), manifest['usbSha256'])
            with zipfile.ZipFile(io.BytesIO(bundle)) as archive:
                flash = json.loads(archive.read('firmware/flash.json'))
                self.assertEqual([('0x0', 'bootloader.bin'), ('0x8000', 'partitions.bin'), ('0x10000', 'kvmlink.bin')],
                                 [(entry['offset'], entry['file']) for entry in flash['images']])
                self.assertEqual(bytes(data), archive.read('firmware/kvmlink.bin'))
                self.assertEqual(b'boot', archive.read('firmware/bootloader.bin'))
            package(image, '1.2.3', private, root / 'again', layout)
            self.assertEqual(bundle, (root / 'again' / usb_bundle_name('1.2.3')).read_bytes(), 'the zip should be reproducible')

    def test_only_numeric_stable_tags_can_be_published(self):
        for invalid in ('1.2.3', 'v1.2.3-rc.1', 'v1.02.3', 'v1000001.2.3'):
            with self.subTest(tag=invalid), self.assertRaises(ValueError):
                release_version(invalid)
