import copy
import importlib.util
import json
import shutil
import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path
from urllib.parse import urlencode

import build


class CatalogueTests(unittest.TestCase):
    def setUp(self):
        self.profile = json.loads((build.CATALOG / "brands/tesmart/models/dks203-m24/manifest.json").read_text())

    def test_generated_index_matches_files(self):
        self.assertEqual((build.CATALOG / "index.json").read_text(), build.build())

    def test_versions_are_validated_and_compared_numerically(self):
        self.assertGreater(build.version_parts("1.10.0"), build.version_parts("1.9.99"))
        self.assertGreater(build.version_parts("2.0.0"), build.version_parts("1.99.99"))
        self.assertGreater(build.version_parts("1.0.10"), build.version_parts("1.0.9"))
        self.assertEqual("3.0.0", build.version_text(3))
        for value in ("1.0", "1.0.0.0", "01.0.0", "v1.0.0", "1.0.0-beta", "1.1000001.0", "1.-1.0", None, True, 1.5, 3):
            with self.subTest(value=value):
                self.profile["profileVersion"] = value
                with self.assertRaises(ValueError):
                    build.validate(self.profile)
        self.profile["profileVersion"] = 3
        build.validate(self.profile, allow_legacy=True)

    def test_published_versions_support_legacy_migration_and_numeric_ordering(self):
        with tempfile.TemporaryDirectory() as temporary:
            previous = Path(temporary) / "previous"
            current = Path(temporary) / "current"
            shutil.copytree(build.CATALOG, previous)
            shutil.copytree(build.CATALOG, current)
            relative = Path("brands/tesmart/models/dks203-m24/manifest.json")
            old, new = copy.deepcopy(self.profile), copy.deepcopy(self.profile)
            old["profileVersion"], new["profileVersion"] = 3, "3.0.1"
            (previous / relative).write_text(json.dumps(old))
            (current / relative).write_text(json.dumps(new))
            build.build(previous, current)
            old["profileVersion"], new["profileVersion"] = "3.9.0", "3.10.0"
            (previous / relative).write_text(json.dumps(old))
            (current / relative).write_text(json.dumps(new))
            build.build(previous, current)
            new["profileVersion"] = "3.8.99"
            (current / relative).write_text(json.dumps(new))
            with self.assertRaisesRegex(ValueError, "Version decreased"):
                build.build(previous, current)

    def test_optional_author_is_validated_and_included_in_index(self):
        self.assertTrue(all(p["author"] == "danewrx" for p in json.loads(build.build())["profiles"]))
        self.profile.pop("author")
        build.validate(self.profile)
        for author in ("", None, 42, "line\nbreak", "a" * 97, "é" * 49):
            with self.subTest(author=author):
                self.profile["author"] = author
                with self.assertRaises(ValueError):
                    build.validate(self.profile)

    def test_optional_description_is_validated_and_included_in_index(self):
        entry = next(p for p in json.loads(build.build())["profiles"] if p["id"] == self.profile["id"])
        self.assertEqual(self.profile["description"], entry["description"])
        self.profile.pop("description")
        build.validate(self.profile)
        for description in ("", None, 42, "line\nbreak", "a" * 257, "é" * 129):
            with self.subTest(description=description):
                self.profile["description"] = description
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
        major, minor, patch = build.version_parts(manifest["profileVersion"])
        manifest["profileVersion"] = f"{major}.{minor}.{patch + 1}"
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

    def test_metadata_is_available_for_installed_profiles(self):
        entry = next(p for p in self.request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertEqual("danewrx", entry["author"])
        self.assertEqual(200, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        installed = next(p for p in self.request("GET", "/api/kvm")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertEqual(entry["author"], installed["author"])
        self.assertEqual(entry["profileVersion"], installed["version"])
        self.assertTrue(entry["description"])
        self.assertEqual(entry["description"], installed["description"])

    def test_catalogue_update_replaces_the_installed_version_and_clears_update_status(self):
        manifest = copy.deepcopy(next(p for p in self.board.profiles if p["id"] == self.profile_id)["manifest"])
        manifest["profileVersion"] = "0.0.0"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        entry = next(p for p in self.request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertTrue(entry["updateAvailable"])
        self.assertTrue(entry["canUpdate"])
        self.assertEqual("Update", entry["installLabel"])
        self.assertEqual("0.0.0", entry["installedVersion"])
        self.assertIn(entry["profileVersion"], entry["updateSummary"])
        keys = copy.deepcopy(self.board.keys)
        status, result = self.request("POST", "/api/kvm/install", profile=self.profile_id)
        self.assertEqual(200, status)
        self.assertEqual("Profile updated.", result["message"])
        state = self.request("GET", "/api/kvm")[1]
        self.assertEqual("tesmart-dks202-m24", state["active"]["id"])
        self.assertEqual(2, len(state["profiles"]))
        self.assertEqual(entry["profileVersion"], next(p for p in state["profiles"] if p["id"] == self.profile_id)["version"])
        self.assertEqual(keys, self.board.keys)
        updated = next(p for p in self.request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertFalse(updated["updateAvailable"])
        self.assertFalse(updated["canUpdate"])
        self.assertEqual("", updated["updateSummary"])

    def test_catalogue_edits_do_not_restart_the_mock_or_replace_installed_versions(self):
        with tempfile.TemporaryDirectory() as temporary:
            catalog = Path(temporary) / "catalog"
            shutil.copytree(build.CATALOG, catalog)
            with patch.object(dev_server, "CATALOG", catalog), patch.object(dev_server.catalog_builder, "build", side_effect=lambda: build.build(catalog=catalog)):
                self.board = dev_server.MockBoard("admin", "password123")
                self.board.sessions["test"] = "admin"
                self.assertEqual(200, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
                before = self.request("GET", "/api/kvm")[1]
                stamp = dev_server.watch_stamp()
                path = catalog / "brands/tesmart/models/dks203-m24/manifest.json"
                manifest = json.loads(path.read_text())
                major, minor, patch_version = build.version_parts(manifest["profileVersion"])
                manifest["profileVersion"] = f"{major}.{minor}.{patch_version + 1}"
                path.write_text(json.dumps(manifest))
                (catalog / "index.json").write_text(build.build(catalog=catalog))
                self.assertEqual(stamp, dev_server.watch_stamp())
                status, state = self.request("GET", "/api/kvm")
                self.assertEqual(200, status)
                self.assertEqual(before, state)
                status, index = self.request("GET", "/api/kvm/catalog")
                self.assertEqual(200, status)
                entry = next(p for p in index["profiles"] if p["id"] == self.profile_id)
                self.assertTrue(entry["updateAvailable"])
                self.assertEqual(manifest["profileVersion"], entry["profileVersion"])

    def test_active_and_builtin_profiles_cannot_be_updated(self):
        manifest = copy.deepcopy(next(p for p in self.board.profiles if p["id"] == self.profile_id)["manifest"])
        manifest["profileVersion"] = "0.0.0"
        self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))
        self.request("PUT", "/api/kvm", profile=self.profile_id)
        entries = self.request("GET", "/api/kvm/catalog")[1]["profiles"]
        entry = next(p for p in entries if p["id"] == self.profile_id)
        self.assertTrue(entry["updateAvailable"])
        self.assertFalse(entry["canUpdate"])
        self.assertEqual("Update", entry["installLabel"])
        self.assertIn("Select another KVM", entry["notice"])
        before = self.request("GET", "/api/kvm")[1]
        self.assertEqual(400, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        self.assertEqual(before, self.request("GET", "/api/kvm")[1])
        builtin = next(p for p in entries if p["builtin"])
        self.assertFalse(builtin["updateAvailable"])
        self.assertFalse(builtin["canUpdate"])

    def test_older_catalogue_versions_are_not_offered_as_updates(self):
        manifest = copy.deepcopy(next(p for p in self.board.profiles if p["id"] == self.profile_id)["manifest"])
        manifest["profileVersion"] = "999.0.0"
        self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))
        entry = next(p for p in self.request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertFalse(entry["updateAvailable"])
        self.assertFalse(entry["canUpdate"])
        before = self.request("GET", "/api/kvm")[1]
        self.assertEqual(400, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        self.assertEqual(before, self.request("GET", "/api/kvm")[1])

    def test_incompatible_catalogue_update_leaves_the_installed_profile_unchanged(self):
        self.request("POST", "/api/kvm/install", profile=self.profile_id)
        before = self.request("GET", "/api/kvm")[1]
        manifest = copy.deepcopy(self.board.history[self.profile_id])
        manifest["profileVersion"] = "999.0.0"
        manifest["actions"][0]["scopeBit"] = 63
        raw = json.dumps(manifest).encode()
        index = json.loads(build.build())
        entry = next(p for p in index["profiles"] if p["id"] == self.profile_id)
        entry.update(profileVersion=manifest["profileVersion"], sha256=dev_server.hashlib.sha256(raw).hexdigest(), bytes=len(raw))
        with patch.object(self.board, "catalog_index", return_value=index), patch.object(self.board, "catalog_download", return_value=raw):
            self.assertEqual(400, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        self.assertEqual(before, self.request("GET", "/api/kvm")[1])

    def test_catalogue_source_can_be_saved_and_restored_without_changing_profiles(self):
        before = self.request("GET", "/api/kvm")[1]
        with patch.object(dev_server, "urlopen", side_effect=AssertionError("Saving must not fetch")):
            status, source = self.request("PUT", "/api/kvm/catalog/source", url=" http://192.168.1.10:8081/catalog/index.json ")
            self.assertEqual(200, status)
            self.assertEqual("http://192.168.1.10:8081/catalog/", source["url"])
            self.assertEqual(source["url"], self.request("GET", "/api/kvm/catalog/source")[1]["url"])
            self.assertEqual(before, self.request("GET", "/api/kvm")[1])
            self.assertEqual(dev_server.DEFAULT_CATALOG_URL, self.request("DELETE", "/api/kvm/catalog/source")[1]["url"])

    def test_catalogue_source_validation_preserves_previous_value(self):
        for url in ("", "example.com/catalog", "ftp://example.com/", "https:///catalog/", "https://user:pass@example.com/", "https://example.com/?token=x", "https://example.com/#fragment", "https://example.com/a b/", "https://example.com/a\nb/", "http://example.com:0/", "http://example.com:65536/", "http://example.com:/", "http://example.com:80x/", "http://-invalid.com/", "http://example..com/", "https://example.com/../catalog/", "https://example.com/./catalog/", "https://example.com/%ZZ/", "https://example.com/\"/", "https://example.com/\\/", "https://example.com/" + "a" * 493):
            with self.subTest(url=url):
                self.assertEqual(400, self.request("PUT", "/api/kvm/catalog/source", url=url)[0])
                self.assertEqual(dev_server.DEFAULT_CATALOG_URL, self.board.catalog_url)

    def test_catalogue_source_requires_a_session(self):
        self.headers = {}
        for method in ("GET", "PUT", "DELETE"):
            self.assertEqual(401, self.request(method, "/api/kvm/catalog/source", url="http://localhost:8081/")[0])

    def test_unavailable_custom_source_keeps_installed_profiles_usable(self):
        self.request("POST", "/api/kvm/install", profile=self.profile_id)
        before = self.request("GET", "/api/kvm")[1]
        self.request("PUT", "/api/kvm/catalog/source", url="http://localhost:8081/")
        with patch.object(dev_server, "urlopen", side_effect=OSError("offline")):
            self.assertEqual(502, self.request("GET", "/api/kvm/catalog")[0])
        self.assertEqual(before, self.request("GET", "/api/kvm")[1])

    def test_dotted_updates_and_downgrades(self):
        manifest = copy.deepcopy(next(p for p in self.board.profiles if p["id"] == self.profile_id)["manifest"])
        manifest["profileVersion"] = "1.9.0"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        manifest["profileVersion"] = "1.10.0"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        manifest["profileVersion"] = "1.9.99"
        self.assertEqual(400, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        manifest["profileVersion"] = "2.0.0"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        manifest["description"] = "Changed at the same version"
        self.assertEqual(400, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])

    def test_legacy_integer_profiles_remain_readable(self):
        manifest = copy.deepcopy(next(p for p in self.board.profiles if p["id"] == self.profile_id)["manifest"])
        manifest["profileVersion"] = 3
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        installed = next(p for p in self.request("GET", "/api/kvm")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertEqual("3.0.0", installed["version"])
        manifest["profileVersion"] = "3.0.1"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])


if __name__ == "__main__":
    unittest.main()
