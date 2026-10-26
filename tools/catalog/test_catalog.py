import copy
import importlib.util
import json
import unittest
from pathlib import Path
from urllib.parse import urlencode

import build


class CatalogueTests(unittest.TestCase):
    def setUp(self):
        self.profile = json.loads((build.CATALOG / "brands/tesmart/models/dks203-m24/manifest.json").read_text())

    def test_generated_index_matches_files(self):
        self.assertEqual((build.CATALOG / "index.json").read_text(), build.build())

    def test_optional_author_is_validated_and_included_in_index(self):
        self.assertTrue(all(p["author"] == "danewrx" for p in json.loads(build.build())["profiles"]))
        self.profile.pop("author")
        build.validate(self.profile)
        for author in ("", None, 42, "line\nbreak", "a" * 97, "é" * 49):
            with self.subTest(author=author):
                self.profile["author"] = author
                with self.assertRaises(ValueError):
                    build.validate(self.profile)

    def test_reserved_and_reused_permissions_rejected(self):
        for bit in (18, self.profile["actions"][1]["scopeBit"], -1, 64, True):
            self.profile["actions"][0]["scopeBit"] = bit
            with self.assertRaises(ValueError):
                build.validate(self.profile)

    def test_action_group_collision_rejected(self):
        self.profile["actions"][0]["id"] = self.profile["groups"][0]["id"]
        with self.assertRaises(ValueError):
            build.validate(self.profile)

    def test_permission_history_preserved(self):
        changed = copy.deepcopy(self.profile)
        changed["actions"][0]["scopeBit"] = 63
        with self.assertRaises(ValueError):
            build.compatible(self.profile, changed)
        changed = copy.deepcopy(self.profile)
        changed["actions"].pop()
        with self.assertRaises(ValueError):
            build.compatible(self.profile, changed)

    def test_duplicate_json_keys_rejected(self):
        with self.assertRaises(ValueError):
            json.loads('{"id":"one", "id":"two"}', object_pairs_hook=build.unique_object)


_spec = importlib.util.spec_from_file_location("dev_server", build.ROOT / "tools/web/dev-server.py")
dev_server = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(dev_server)


class MockProfileApiTests(unittest.TestCase):
    def setUp(self):
        self.board = dev_server.MockBoard("admin", "password123")
        self.board.sessions["test"] = "admin"
        self.headers = {"Authorization": "Bearer test"}
        self.profile_id = "tesmart-dks203-m24"

    def request(self, method, path, **form):
        return self.board.handle(method, path, {}, self.headers, urlencode(form).encode())

    def test_install_is_separate_from_select_and_active_remove_is_rejected(self):
        self.assertEqual(1, len(self.request("GET", "/api/kvm")[1]["profiles"]))
        status, _ = self.request("POST", "/api/kvm/install", profile=self.profile_id)
        self.assertEqual(200, status)
        state = self.request("GET", "/api/kvm")[1]
        self.assertEqual(2, len(state["profiles"]))
        self.assertEqual("tesmart-dks202-m24", state["active"]["id"])
        self.assertEqual(200, self.request("PUT", "/api/kvm", profile=self.profile_id)[0])
        self.assertEqual(400, self.request("DELETE", "/api/kvm/profiles/" + self.profile_id)[0])

    def test_remove_retains_permission_history_for_reinstall(self):
        self.assertEqual(200, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        self.assertEqual(200, self.request("DELETE", "/api/kvm/profiles/" + self.profile_id)[0])
        manifest = copy.deepcopy(self.board.history[self.profile_id])
        manifest["profileVersion"] += 1
        manifest["actions"][0]["scopeBit"] = 63
        self.assertEqual(400, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        manifest["actions"][0]["scopeBit"] = 0
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])

    def test_mutations_require_a_session(self):
        self.headers = {}
        for path, form in [("/api/kvm/install", {"profile": self.profile_id}), ("/api/kvm/import", {"manifest": "{}"})]:
            self.assertEqual(401, self.request("POST", path, **form)[0])

    def test_invalid_import_does_not_change_installed_profiles(self):
        before = self.request("GET", "/api/kvm")[1]
        self.assertEqual(400, self.request("POST", "/api/kvm/import", manifest="{}")[0])
        self.assertEqual(before, self.request("GET", "/api/kvm")[1])

    def test_author_and_version_are_available_for_installed_profiles(self):
        entry = next(p for p in self.request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertEqual("danewrx", entry["author"])
        self.assertEqual(200, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        installed = next(p for p in self.request("GET", "/api/kvm")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertEqual(entry["author"], installed["author"])
        self.assertEqual(entry["profileVersion"], installed["version"])


if __name__ == "__main__":
    unittest.main()
