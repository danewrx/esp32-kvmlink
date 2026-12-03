import hashlib
import http.client
import json
import shutil
import tempfile
import threading
import unittest
from pathlib import Path

import build
from test_catalog import dev_server
from server import CatalogueServer
from urllib.parse import urlencode


class ServerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory()
        cls.directory = Path(cls.temporary.name) / "catalog"
        shutil.copytree(build.CATALOG, cls.directory)
        cls.server = CatalogueServer(("127.0.0.1", 0), cls.directory)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.thread.join()
        cls.server.server_close()
        cls.temporary.cleanup()

    def request(self, path, method="GET"):
        connection = http.client.HTTPConnection(*self.server.server_address, timeout=5)
        try:
            connection.request(method, path)
            response = connection.getresponse()
            return response.status, dict(response.getheaders()), response.read()
        finally:
            connection.close()

    def test_index_and_every_download_match_checksums(self):
        status, headers, body = self.request("/index.json")
        self.assertEqual(200, status)
        self.assertEqual("no-store", headers["Cache-Control"])
        for profile in json.loads(body)["profiles"]:
            status, headers, raw = self.request("/" + profile["manifest"])
            self.assertEqual(200, status)
            self.assertEqual("application/json", headers["Content-Type"])
            self.assertEqual(profile["bytes"], len(raw))
            self.assertEqual(profile["sha256"], hashlib.sha256(raw).hexdigest())
            for field, mime in [("image", "image/jpeg"), ("brandLogo", "image/png")]:
                status, headers, image = self.request("/" + profile[field])
                self.assertEqual(200, status)
                self.assertEqual(mime, headers["Content-Type"])
                self.assertGreater(len(image), 0)

    def test_head_and_root_alias(self):
        status, headers, body = self.request("/index.json", "HEAD")
        self.assertEqual(200, status)
        self.assertEqual(b"", body)
        self.assertGreater(int(headers["Content-Length"]), 0)
        self.assertEqual(self.request("/index.json")[2], self.request("/")[2])

    def test_changes_are_available_without_index_rebuild(self):
        path = self.directory / "brands/tesmart/models/dks203-m24/manifest.json"
        original = path.read_bytes()
        try:
            manifest = json.loads(original)
            major, minor, patch = build.version_parts(manifest["profileVersion"])
            manifest["profileVersion"] = f"{major}.{minor}.{patch + 1}"
            path.write_text(json.dumps(manifest))
            index = json.loads(self.request("/index.json")[2])
            entry = next(p for p in index["profiles"] if p["id"] == manifest["id"])
            self.assertEqual(manifest["profileVersion"], entry["profileVersion"])
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), entry["sha256"])
        finally:
            path.write_bytes(original)

    def test_invalid_edit_returns_error_and_recovers(self):
        path = self.directory / "brands/tesmart/models/dks203-m24/manifest.json"
        original = path.read_bytes()
        try:
            path.write_text("{}")
            status, _, body = self.request("/index.json")
            self.assertEqual(503, status)
            self.assertIn("validation failed", json.loads(body)["message"])
        finally:
            path.write_bytes(original)
        self.assertEqual(200, self.request("/index.json")[0])

    def test_only_catalogue_files_are_exposed(self):
        for path in ("/../firmware/include/secrets.h", "/%2e%2e/README.md", "/.git/config", "/brands/", "/missing.json"):
            self.assertEqual(404, self.request(path)[0], path)
        outside = Path(self.temporary.name) / "outside.json"
        outside.write_text('{"outside": true}')
        link = self.directory / "escape.json"
        link.symlink_to(outside)
        try:
            self.assertEqual(404, self.request("/escape.json")[0])
        finally:
            link.unlink()

    def test_requests_cannot_modify_catalogue(self):
        self.assertEqual(501, self.request("/index.json", "POST")[0])

    def test_mock_uses_the_selected_server_for_browsing_and_installing(self):
        board = dev_server.MockBoard("admin", "password123")
        board.sessions["test"] = "admin"
        headers = {"Authorization": "Bearer test"}
        base = "http://%s:%s/" % self.server.server_address
        def request(method, path, **form):
            return board.handle(method, path, {}, headers, urlencode(form).encode())
        self.assertEqual(200, request("PUT", "/api/kvm/catalog/source", url=base)[0])
        status, index = request("GET", "/api/kvm/catalog")
        self.assertEqual(200, status)
        entry = next(p for p in index["profiles"] if p["id"] == "tesmart-dks203-m24")
        self.assertTrue(entry["image"].startswith(base))
        self.assertEqual(200, request("POST", "/api/kvm/install", profile=entry["id"])[0])
        state = request("GET", "/api/kvm")[1]
        self.assertEqual(2, len(state["profiles"]))
        self.assertEqual("tesmart-dks202-m24", state["active"]["id"])
        self.assertEqual(entry["profileVersion"], state["profiles"][1]["version"])

    def test_live_catalogue_version_change_can_be_installed_as_an_update(self):
        board = dev_server.MockBoard("admin", "password123")
        board.sessions["test"] = "admin"
        headers = {"Authorization": "Bearer test"}
        def request(method, path, **form):
            return board.handle(method, path, {}, headers, urlencode(form).encode())
        request("PUT", "/api/kvm/catalog/source", url="http://%s:%s/" % self.server.server_address)
        profile_id = "tesmart-dks203-m24"
        self.assertEqual(200, request("POST", "/api/kvm/install", profile=profile_id)[0])
        path = self.directory / "brands/tesmart/models/dks203-m24/manifest.json"
        original = path.read_bytes()
        try:
            manifest = json.loads(original)
            major, minor, patch = build.version_parts(manifest["profileVersion"])
            manifest["profileVersion"] = f"{major}.{minor}.{patch + 1}"
            path.write_text(json.dumps(manifest))
            entry = next(p for p in request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == profile_id)
            self.assertTrue(entry["updateAvailable"])
            self.assertTrue(entry["canUpdate"])
            self.assertEqual("Update", entry["installLabel"])
            self.assertEqual(200, request("POST", "/api/kvm/install", profile=profile_id)[0])
            state = request("GET", "/api/kvm")[1]
            self.assertEqual(2, len(state["profiles"]))
            self.assertEqual(manifest["profileVersion"], state["profiles"][1]["version"])
            entry = next(p for p in request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == profile_id)
            self.assertFalse(entry["updateAvailable"])
            self.assertFalse(entry["canUpdate"])
        finally:
            path.write_bytes(original)


if __name__ == "__main__":
    unittest.main()
