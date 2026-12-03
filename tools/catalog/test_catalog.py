import copy
import importlib.util
import json
import secrets
import shutil
import tempfile
import unittest
from unittest.mock import Mock, patch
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


class MockServerTests(unittest.TestCase):
    def test_static_assets_stay_within_their_served_directory(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            request = Mock(mock=True)
            for root_name, prefix, extension in (("web", "/assets/", ".css"),
                                                  ("catalog", "/catalog/", ".json")):
                with self.subTest(root=root_name):
                    root = directory / root_name
                    root.mkdir()
                    (root / ("valid" + extension)).write_bytes(b"public asset")
                    sibling = directory / (root_name + "-private")
                    sibling.mkdir()
                    private_file = sibling / ("private" + extension)
                    private_file.write_bytes(b"outside directory")
                    (root / ("linked" + extension)).symlink_to(private_file)
                    attribute = "WEB" if root_name == "web" else "CATALOG"
                    with patch.object(dev_server, attribute, root):
                        self.assertTrue(dev_server.Handler.static(request, prefix + "valid" + extension))
                        self.assertEqual((200, b"public asset"), request.send.call_args.args[:2])
                        request.send.reset_mock()
                        self.assertFalse(dev_server.Handler.static(request, prefix + "linked" + extension))
                        request.send.assert_not_called()

    def test_mock_startup_does_not_print_the_password(self):
        password = secrets.token_urlsafe(16)
        arguments = ["dev-server.py", "--mock", "--user", "tester", "--password", password]
        with (
            patch.object(dev_server.sys, "argv", arguments),
            patch.object(dev_server.Handler, "mock"),
            patch.object(dev_server, "watch_for_changes"),
            patch.object(dev_server, "ThreadingHTTPServer"),
            patch("builtins.print") as log,
        ):
            dev_server.main()
            self.assertEqual(password, dev_server.Handler.mock.password)
        startup_messages = "\n".join(call.args[0] for call in log.call_args_list)
        self.assertIn("Sign in as tester", startup_messages)
        self.assertNotIn(password, startup_messages)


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

    def test_profile_slot_usage_includes_builtin_and_tracks_install_update_and_uninstall(self):
        def slots():
            state = self.request("GET", "/api/kvm")[1]
            self.assertEqual(len(state["profiles"]), state["profileSlots"]["used"])
            return state["profileSlots"]

        initial = slots()
        self.assertEqual(1, initial["used"])
        self.assertEqual(8, initial["max"])
        self.assertEqual("1 of 8 profile slots in use", initial["message"])
        self.assertIn("built-in", initial["help"])
        self.assertEqual(200, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        self.assertEqual(2, slots()["used"])
        manifest = copy.deepcopy(self.board.history[self.profile_id])
        major, minor, patch = build.version_parts(manifest["profileVersion"])
        manifest["profileVersion"] = f"{major}.{minor}.{patch + 1}"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        self.assertEqual(2, slots()["used"])
        self.assertEqual(200, self.request("DELETE", "/api/kvm/profiles/" + self.profile_id)[0])
        self.assertEqual(initial, slots())

    def test_reported_profile_capacity_matches_install_limit(self):
        maximum = self.request("GET", "/api/kvm")[1]["profileSlots"]["max"]
        base = copy.deepcopy(next(p for p in self.board.profiles if p["id"] == self.profile_id)["manifest"])
        for i in range(maximum - 1):
            manifest = dict(base, id=f"capacity-test-{i}")
            self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        full = self.request("GET", "/api/kvm")[1]["profileSlots"]
        self.assertEqual(maximum, full["used"])
        self.assertEqual(f"{maximum} of {maximum} profile slots in use", full["message"])
        entry = next(p for p in self.request("GET", "/api/kvm/catalog")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertFalse(entry["canInstall"])
        self.assertEqual(400, self.request("POST", "/api/kvm/install", profile=self.profile_id)[0])
        self.assertEqual(full, self.request("GET", "/api/kvm")[1]["profileSlots"])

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


class MockKeyProfileTests(unittest.TestCase):
    def setUp(self):
        self.board = dev_server.MockBoard("admin", "password123")
        self.board.sessions["test"] = "admin"
        self.headers = {"Authorization": "Bearer test"}
        self.active_id = self.board.profile["id"]
        self.profile_id = "key-target-kvm"
        manifest = json.loads((build.CATALOG / "brands/tesmart/models/dks203-m24/manifest.json").read_text())
        manifest.update(id=self.profile_id, name="Key target KVM", model="Key target",
                        groups=[{"id": "ports", "label": "Ports"}],
                        actions=[{"id": "pc1", "label": "Target PC 1", "group": "ports", "prefix": 228, "keys": [30], "scopeBit": 40},
                                 {"id": "target-only", "label": "Target only", "group": "ports", "prefix": 228, "keys": [31], "scopeBit": 41}])
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])

    def request(self, method, path, query=None, **form):
        return self.board.handle(method, path, query or {}, self.headers, urlencode(form).encode())

    def test_scope_choices_follow_the_requested_profile_without_selecting_it(self):
        status, scopes = self.request("GET", "/api/scopes", query={"kvm": [self.profile_id]})
        self.assertEqual(200, status)
        self.assertEqual(self.profile_id, scopes["kvm"])
        self.assertEqual({"actions:pc1", "actions:target-only"}, {a["scope"] for g in scopes["groups"] for a in g["actions"]})
        self.assertEqual("Ports", scopes["groups"][0]["label"])
        self.assertEqual({self.active_id, self.profile_id}, {p["id"] for p in scopes["profiles"]})
        self.assertEqual(self.active_id, self.board.profile["id"])
        self.assertEqual(self.active_id, self.request("GET", "/api/scopes")[1]["kvm"])

    def test_key_for_another_profile_is_ready_without_selecting_it(self):
        status, created = self.request("POST", "/api/keys", name="Target remote", kvm=self.profile_id,
                                       scopes="actions:ports,log:read", expires_in_days="0")
        self.assertEqual(201, status)
        self.assertEqual(self.profile_id, created["info"]["kvm"])
        self.assertEqual("Key target KVM", created["info"]["kvmName"])
        self.assertTrue(created["info"]["active"])
        self.assertEqual("ready", created["info"]["state"])
        self.assertEqual("Ready", created["info"]["stateLabel"])
        self.assertEqual("All actions, Read log", created["info"]["access"])
        self.assertEqual({"actions:pc1", "actions:target-only", "log:read"}, set(created["info"]["scopes"]))
        self.assertEqual(self.active_id, self.board.profile["id"])
        record = next(k for k in self.board.keys if k["id"] == created["info"]["id"])
        self.assertEqual({"actions:pc1", "actions:target-only", "log:read"}, set(record["scopes"]))
        self.request("PUT", "/api/kvm", profile=self.profile_id)
        info = next(k for k in self.request("GET", "/api/keys")[1]["keys"] if k["id"] == record["id"])
        self.assertTrue(info["active"])
        self.assertEqual("ready", info["state"])
        self.assertEqual(set(record["scopes"]), set(info["scopes"]))

    def create_target_key(self, scopes="actions:pc1", expires_in_days="0"):
        status, created = self.request("POST", "/api/keys", name="Target remote", kvm=self.profile_id,
                                       scopes=scopes, expires_in_days=expires_in_days)
        self.assertEqual(201, status)
        return created

    def key_request(self, token, method, path):
        return self.board.handle(method, path, {}, {"Authorization": "Bearer " + token}, b"")

    def test_key_actions_and_session_metadata_use_bound_profile(self):
        created = self.create_target_key()
        token = created["key"]
        status, actions = self.key_request(token, "GET", "/actions")
        self.assertEqual(200, status)
        self.assertEqual({"pc1", "target-only"}, {a["id"] for a in actions})
        self.assertEqual("Target PC 1", next(a["label"] for a in actions if a["id"] == "pc1"))
        status, result = self.key_request(token, "POST", "/action/pc1")
        self.assertEqual(200, status)
        self.assertEqual("Sent: Target PC 1", result["message"])
        self.assertEqual("key", self.board.log[0]["whoType"])
        self.assertEqual("Target remote", self.board.log[0]["who"])
        status, session = self.key_request(token, "GET", "/api/session")
        self.assertEqual(200, status)
        self.assertEqual("key", session["type"])
        self.assertFalse(session["admin"])
        self.assertEqual(["actions:pc1"], session["scopes"])
        self.assertEqual(self.active_id, self.board.profile["id"])

    def test_key_scope_checks_and_session_only_routes_are_preserved(self):
        token = self.create_target_key()["key"]
        self.assertEqual(403, self.key_request(token, "POST", "/action/target-only")[0])
        self.assertEqual(404, self.key_request(token, "POST", "/action/mon1")[0])
        self.assertEqual(403, self.key_request(token, "GET", "/log")[0])
        for method, path in (("GET", "/api/keys"), ("POST", "/api/keys"), ("GET", "/api/scopes"),
                             ("PUT", "/api/kvm"), ("GET", "/api/kvm/catalog"),
                             ("POST", "/api/password"), ("POST", "/api/logout")):
            with self.subTest(path=path):
                self.assertEqual(403, self.key_request(token, method, path)[0])
        log_token = self.create_target_key("log:read")["key"]
        self.assertEqual(200, self.key_request(log_token, "GET", "/log")[0])
        self.assertEqual(403, self.key_request(log_token, "POST", "/action/pc1")[0])

    def test_expired_revoked_and_missing_profile_keys_cannot_execute(self):
        created = self.create_target_key(expires_in_days="7")
        token = created["key"]
        record = next(k for k in self.board.keys if k["id"] == created["info"]["id"])
        self.board.scenario["clock"] = "unset"
        self.assertEqual(401, self.key_request(token, "POST", "/action/pc1")[0])
        self.board.scenario["clock"] = "set"
        record["expires"] = self.board.now() - 1
        self.assertEqual(401, self.key_request(token, "POST", "/action/pc1")[0])
        record["expires"] = self.board.now() + 86400
        self.assertEqual(200, self.key_request(token, "POST", "/action/pc1")[0])
        self.assertEqual(204, self.request("DELETE", "/api/keys/" + record["id"])[0])
        self.assertEqual(401, self.key_request(token, "POST", "/action/pc1")[0])
        token = self.create_target_key()["key"]
        self.assertEqual(200, self.request("DELETE", "/api/kvm/profiles/" + self.profile_id)[0])
        self.assertEqual(401, self.key_request(token, "POST", "/action/pc1")[0])
        self.assertEqual(self.active_id, self.board.profile["id"])

    def test_scopes_from_the_active_profile_are_rejected_for_another_profile(self):
        before = len(self.board.keys)
        status, error = self.request("POST", "/api/keys", name="Wrong permission", kvm=self.profile_id, scopes="actions:mon1")
        self.assertEqual(400, status)
        self.assertIn("actions:mon1", error["message"])
        self.assertEqual(before, len(self.board.keys))

    def test_missing_and_uninstalled_profiles_do_not_fall_back_to_active(self):
        before = len(self.board.keys)
        for profile_id in ("", "missing-kvm", "tesmart-dks203-m24"):
            with self.subTest(profile_id=profile_id):
                self.assertEqual(404, self.request("GET", "/api/scopes", query={"kvm": [profile_id]})[0])
                self.assertEqual(404, self.request("POST", "/api/keys", name="Invalid target", kvm=profile_id, scopes="actions")[0])
        self.assertEqual(before, len(self.board.keys))
        self.request("DELETE", "/api/kvm/profiles/" + self.profile_id)
        self.assertEqual(404, self.request("POST", "/api/keys", name="Removed target", kvm=self.profile_id, scopes="actions")[0])

    def test_omitting_profile_keeps_existing_api_behavior(self):
        status, created = self.request("POST", "/api/keys", name="Current remote", scopes="actions:mon1")
        self.assertEqual(201, status)
        self.assertEqual(self.active_id, created["info"]["kvm"])
        self.assertTrue(created["info"]["active"])

    def test_selecting_profiles_for_keys_requires_a_session(self):
        self.headers = {}
        self.assertEqual(401, self.request("GET", "/api/scopes", query={"kvm": [self.profile_id]})[0])
        self.assertEqual(401, self.request("POST", "/api/keys", name="No session", kvm=self.profile_id, scopes="actions")[0])

    def test_expiry_and_unset_clock_have_distinct_key_states(self):
        now = self.board.now()
        key = self.board.new_key("Expiring", ["log:read"], now, now + 86400, 0)
        self.assertEqual("ready", self.board.key_json(key)["state"])
        self.board.scenario["clock"] = "unset"
        self.assertEqual("clock", self.board.key_json(key)["state"])
        self.assertEqual("Clock not set", self.board.key_json(key)["stateLabel"])
        self.board.scenario["clock"] = "set"
        key["expires"] = now - 1
        self.assertEqual("expired", self.board.key_json(key)["state"])
        self.assertEqual("Expired", self.board.key_json(key)["stateLabel"])
        self.assertTrue(self.board.key_json(key)["expired"])

    def test_uninstall_revokes_only_keys_for_that_profile_and_reinstall_does_not_restore_them(self):
        created = self.create_target_key()
        second = self.create_target_key("log:read")
        status, other = self.request("POST", "/api/keys", name="Other remote", scopes="actions:pc1")
        self.assertEqual(201, status)
        remaining = {k["id"] for k in self.board.keys if k["kvm"] != self.profile_id}
        manifest = json.dumps(self.board.history[self.profile_id])
        self.assertEqual(200, self.request("DELETE", "/api/kvm/profiles/" + self.profile_id)[0])
        self.assertEqual(remaining, {k["id"] for k in self.request("GET", "/api/keys")[1]["keys"]})
        for token in (created["key"], second["key"]):
            self.assertNotIn(token, self.board.key_tokens)
            self.assertEqual(401, self.key_request(token, "GET", "/api/session")[0])
        self.assertEqual(200, self.key_request(other["key"], "POST", "/action/pc1")[0])
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=manifest)[0])
        self.assertEqual(401, self.key_request(created["key"], "POST", "/action/pc1")[0])
        replacement = self.create_target_key()
        self.assertEqual(200, self.key_request(replacement["key"], "POST", "/action/pc1")[0])

    def test_failed_uninstall_and_profile_updates_preserve_keys(self):
        created = self.create_target_key()
        self.assertEqual(200, self.request("PUT", "/api/kvm", profile=self.profile_id)[0])
        before = copy.deepcopy(self.board.keys)
        for profile_id in (self.profile_id, self.active_id, "missing-profile"):
            self.assertEqual(400, self.request("DELETE", "/api/kvm/profiles/" + profile_id)[0])
            self.assertEqual(before, self.board.keys)
        self.assertEqual(200, self.request("PUT", "/api/kvm", profile=self.active_id)[0])
        manifest = copy.deepcopy(self.board.history[self.profile_id])
        major, minor, patch = build.version_parts(manifest["profileVersion"])
        manifest["profileVersion"] = f"{major}.{minor}.{patch + 1}"
        self.assertEqual(200, self.request("POST", "/api/kvm/import", manifest=json.dumps(manifest))[0])
        self.assertEqual(before, self.board.keys)
        self.assertEqual(200, self.key_request(created["key"], "POST", "/action/pc1")[0])

    def test_uninstall_confirmation_describes_key_revocation(self):
        profile = next(p for p in self.request("GET", "/api/kvm")[1]["profiles"] if p["id"] == self.profile_id)
        self.assertIn("Key target KVM", profile["removeConfirm"])
        self.assertIn("API keys", profile["removeConfirm"])
        self.assertIn("permanently revoked", profile["removeConfirm"])

    def test_mock_sample_keys_only_target_installed_profiles(self):
        installed = {p["id"] for p in self.board.listed_profiles()}
        self.assertTrue(all(k["kvm"] in installed for k in self.board.keys))

    def test_temporarily_missing_profile_does_not_delete_keys(self):
        created = self.create_target_key()
        self.board.installed_ids.remove(self.profile_id)
        key = next(k for k in self.request("GET", "/api/keys")[1]["keys"] if k["id"] == created["info"]["id"])
        self.assertEqual("missing", key["state"])
        self.assertEqual(401, self.key_request(created["key"], "POST", "/action/pc1")[0])
        self.board.installed_ids.add(self.profile_id)
        self.assertEqual(200, self.key_request(created["key"], "POST", "/action/pc1")[0])


class MockSetupInstallerTests(unittest.TestCase):
    def setUp(self):
        self.board = dev_server.MockBoard("admin", "password123")
        self.valid = {"ssid": "HomeNet", "password": "wifi-password", "username": "NewAdmin",
                      "account_password": "new-password123", "account_confirm": "new-password123"}

    def request(self, name, *, setup_code=dev_server.MOCK_SETUP_CODE, **form):
        method = "GET" if name == "state" else "POST"
        headers = {"X-KVMLink-Setup-Code": setup_code} if name == "save" and setup_code is not None else {}
        return self.board.handle(method, "/setup/api/" + name, {}, headers, urlencode(form).encode())

    def test_saving_setup_requires_the_code_in_both_modes(self):
        for mode in ("full", "claim"):
            with self.subTest(mode=mode):
                self.board.scenario["setup"] = mode
                before = copy.deepcopy((self.board.setup, self.board.keys, self.board.user, self.board.password))
                for code in (None, "wrong"):
                    status, data = self.request("save", setup_code=code, **self.valid)
                    self.assertEqual(403, status)
                    self.assertEqual("review", data["step"])
                self.assertEqual(before, (self.board.setup, self.board.keys, self.board.user, self.board.password))
                self.assertIsNone(self.board.setup_pending_account)

    def test_wifi_step_validates_without_saving_credentials_or_accounts(self):
        before = copy.deepcopy((self.board.setup, self.board.keys, self.board.user, self.board.password))
        status, data = self.request("validate", step="wifi", ssid="HomeNet", password="wifi-password")
        self.assertEqual(200, status)
        self.assertEqual({"ok": True, "ssid": "HomeNet"}, data)
        self.assertEqual(before, (self.board.setup, self.board.keys, self.board.user, self.board.password))
        self.assertIsNone(self.board.setup_pending_account)

    def test_account_step_validates_without_wifi_and_normalizes_username(self):
        status, data = self.request("validate", step="account", username="  NewAdmin  ",
                                    account_password="new-password123", account_confirm="new-password123")
        self.assertEqual(200, status)
        self.assertEqual({"ok": True, "username": "newadmin"}, data)
        self.assertEqual("admin", self.board.user)
        self.assertIsNone(self.board.setup_pending_account)

    def test_step_errors_identify_the_correct_screen(self):
        for step, form in (("wifi", {"ssid": "HomeNet", "password": "short"}),
                           ("wifi", {"ssid": "é" * 17}),
                           ("account", {"username": "bad user"}),
                           ("account", {"username": "admin", "account_password": "password123", "account_confirm": "different"})):
            with self.subTest(step=step, form=form):
                status, data = self.request("validate", step=step, **form)
                self.assertEqual(400, status)
                self.assertEqual(step, data["step"])
                self.assertTrue(data["message"])
                self.assertEqual("idle", self.board.setup["phase"])

    def test_open_and_manual_networks_are_supported(self):
        self.assertEqual(200, self.request("validate", step="wifi", ssid="Open network")[0])
        status, data = self.request("validate", step="wifi", ssid="Discovered", ssid_manual=" Hidden name ", password="wifi-password")
        self.assertEqual(200, status)
        self.assertEqual(" Hidden name ", data["ssid"])

    def test_final_save_revalidates_both_steps(self):
        status, data = self.request("save", **dict(self.valid, password="short"))
        self.assertEqual(400, status)
        self.assertEqual("wifi", data["step"])
        status, data = self.request("save", **dict(self.valid, account_confirm="different"))
        self.assertEqual(400, status)
        self.assertEqual("account", data["step"])
        self.assertEqual("idle", self.board.setup["phase"])

    def test_full_setup_creates_account_only_after_connection(self):
        self.assertEqual(202, self.request("save", **self.valid)[0])
        self.assertEqual("admin", self.board.user)
        for _ in range(3):
            status, state = self.request("state")
            self.assertEqual(200, status)
        self.assertEqual("connected", state["state"])
        self.assertEqual("newadmin", state["user"])
        self.assertNotIn("password", state)
        status, result = self.board.handle("POST", "/api/login", {}, {},
                                           urlencode({"username": "newadmin", "password": "new-password123"}).encode())
        self.assertEqual(200, status)
        self.assertTrue(result["token"])
        self.assertIsNone(self.board.setup_pending_account)

    def test_claim_mode_skips_wifi_and_creates_account(self):
        self.board.scenario["setup"] = "claim"
        account = {key: value for key, value in self.valid.items() if key not in ("ssid", "password")}
        self.assertEqual(200, self.request("validate", step="account", **account)[0])
        self.assertEqual(400, self.request("validate", step="wifi", ssid="HomeNet")[0])
        self.assertEqual(202, self.request("save", **account)[0])
        status, state = self.request("state")
        self.assertEqual(200, status)
        self.assertEqual("claim", state["mode"])
        self.assertEqual("connected", state["state"])
        self.assertEqual("newadmin", self.board.user)

    def test_failed_connection_keeps_existing_account_and_allows_retry(self):
        self.board.scenario["setup_outcome"] = "failed"
        self.assertEqual(202, self.request("save", **self.valid)[0])
        for _ in range(3):
            state = self.request("state")[1]
        self.assertEqual("failed", state["state"])
        self.assertEqual("admin", self.board.user)
        self.assertIsNone(self.board.setup_pending_account)
        self.assertEqual(204, self.request("retry")[0])
        self.assertEqual("idle", self.request("state")[1]["state"])
        self.assertEqual(200, self.request("validate", step="wifi", ssid="HomeNet", password="password123")[0])

    def test_validation_rejects_closed_in_progress_and_unknown_steps(self):
        self.assertEqual(400, self.request("validate", step="unknown")[0])
        self.assertEqual(202, self.request("save", **self.valid)[0])
        self.assertEqual(409, self.request("validate", step="wifi", **self.valid)[0])
        self.board.scenario["setup"] = "closed"
        self.assertEqual(404, self.request("validate", step="account", **self.valid)[0])

    def test_network_can_connect_before_an_account_is_created(self):
        before = copy.deepcopy((self.board.user, self.board.password, self.board.keys))
        self.assertEqual(202, self.request("connect", ssid="HomeNet", password="wifi-password")[0])
        self.assertEqual("connecting", self.request("state")[1]["state"])
        self.assertFalse(self.request("state")[1]["wifiConnected"])
        state = self.request("state")[1]
        self.assertEqual("wifi_connected", state["state"])
        self.assertTrue(state["wifiConnected"])
        self.assertEqual("HomeNet", state["ssid"])
        self.assertEqual(before, (self.board.user, self.board.password, self.board.keys))
        self.assertNotIn("password", state)

    def test_connected_network_is_kept_until_account_setup_is_finished(self):
        self.assertEqual(202, self.request("connect", ssid="HomeNet", password="wifi-password")[0])
        for _ in range(3):
            self.request("state")
        self.assertEqual(200, self.request("validate", step="account", **self.valid)[0])
        self.assertEqual("wifi_connected", self.request("state")[1]["state"])
        account = {key: value for key, value in self.valid.items() if key != "password"}
        self.assertEqual(202, self.request("save", **account)[0])
        state = self.request("state")[1]
        self.assertEqual("connected", state["state"])
        self.assertEqual("newadmin", self.board.user)
        self.assertIsNone(self.board.setup_wifi_credentials)

    def test_failed_network_attempt_can_be_retried_without_creating_account(self):
        self.board.scenario["setup_outcome"] = "failed"
        self.assertEqual(202, self.request("connect", ssid="HomeNet", password="wrong-password")[0])
        for _ in range(3):
            state = self.request("state")[1]
        self.assertEqual("failed", state["state"])
        self.assertFalse(state["wifiConnected"])
        self.assertEqual("admin", self.board.user)
        self.assertEqual(409, self.request("save", **self.valid)[0])
        self.board.scenario["setup_outcome"] = "joined"
        self.assertEqual(202, self.request("connect", ssid="Open network")[0])
        for _ in range(3):
            state = self.request("state")[1]
        self.assertTrue(state["wifiConnected"])
        self.assertEqual("Open network", state["ssid"])

    def test_network_connection_guards_and_final_network_identity(self):
        self.assertEqual(400, self.request("connect", ssid="HomeNet", password="short")[0])
        self.assertEqual(202, self.request("connect", ssid="HomeNet", password="wifi-password")[0])
        self.assertEqual(409, self.request("connect", ssid="Other network")[0])
        self.assertEqual(409, self.request("scan")[0])
        for _ in range(3):
            self.request("state")
        self.assertEqual(409, self.request("save", **dict(self.valid, ssid="Other network"))[0])
        self.assertEqual("admin", self.board.user)
        self.board.scenario["setup"] = "claim"
        self.assertEqual(409, self.request("connect", ssid="Other network")[0])
        self.board.scenario["setup"] = "closed"
        self.assertEqual(404, self.request("connect", ssid="Other network")[0])


if __name__ == "__main__":
    unittest.main()
