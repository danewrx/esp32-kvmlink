import importlib.util
import json
import re
import unittest
from pathlib import Path
from urllib.parse import urlencode

from jsonschema import Draft202012Validator
from openapi_spec_validator import validate

ROOT = Path(__file__).resolve().parents[2]
SPEC = json.loads((ROOT / "api/openapi.json").read_text())


class OpenApiTests(unittest.TestCase):
    def body_schema(self, path):
        return SPEC['paths'][path]['post']['requestBody']['content']['application/x-www-form-urlencoded']['schema']

    def test_definition_is_valid_openapi(self):
        validate(SPEC)

    def test_setup_conditional_required_fields(self):
        connect = Draft202012Validator(self.body_schema('/setup/api/connect'))
        for payload in ({}, {'ssid': ''}, {'ssid_manual': ''}):
            self.assertFalse(connect.is_valid(payload), payload)
        for payload in ({'ssid': 'HomeNet'}, {'ssid_manual': 'Hidden'}, {'ssid': 'HomeNet', 'ssid_manual': ''}):
            connect.validate(payload)
        validate_step = Draft202012Validator(self.body_schema('/setup/api/validate'))
        for payload in ({}, {'step': 'wifi'}, {'step': 'account'}, {'step': 'account', 'username': 'admin'}):
            self.assertFalse(validate_step.is_valid(payload), payload)
        validate_step.validate({'step': 'wifi', 'ssid': 'HomeNet'})
        validate_step.validate({'step': 'account', 'account_password': 'password123', 'account_confirm': 'password123'})
        save = Draft202012Validator(self.body_schema('/setup/api/save'))
        self.assertFalse(save.is_valid({}))
        # Claim mode requires no Wi-Fi fields; full-mode requirements depend on device state.
        save.validate({'account_password': 'password123', 'account_confirm': 'password123'})

    def test_import_reference_matches_canonical_manifest_schema(self):
        def without_annotations(value):
            if isinstance(value, dict):
                return {key: without_annotations(child) for key, child in value.items() if not key.startswith('x-')}
            if isinstance(value, list):
                return [without_annotations(child) for child in value]
            return value
        canonical = json.loads((ROOT / 'catalog/manifest.schema.json').read_text())
        self.assertEqual(canonical, without_annotations(SPEC['components']['schemas']['ProfileManifest']))
        manifest = self.body_schema('/api/kvm/import')['properties']['manifest']
        Draft202012Validator(canonical).validate(manifest['x-content-example'])

    def test_documented_validation_limits_follow_firmware_constants(self):
        constants = dict(re.findall(r'static const size_t (\w+) = (\d+);', (ROOT / 'firmware/src/core/validation.h').read_text()))
        password = self.body_schema('/api/password')['properties']['new_password']
        key_name = self.body_schema('/api/keys')['properties']['name']
        username = self.body_schema('/setup/api/save')['properties']['username']
        for actual, constant in ((password['x-minBytes'], 'PASSWORD_MIN'), (password['x-maxBytes'], 'PASSWORD_MAX'),
                                 (key_name['maxLength'], 'KEY_NAME_MAX_CHARS'), (key_name['x-maxBytes'], 'KEY_NAME_MAX_BYTES'),
                                 (username['maxLength'], 'USER_NAME_MAX')):
            self.assertEqual(int(constants[constant]), actual, constant)

    def test_every_registered_api_operation_is_documented(self):
        registered = set()
        files = list((ROOT / "firmware/src/http").glob("*.cpp"))
        files.append(ROOT / "firmware/src/net/provisioning.cpp")
        pattern = r'server\.on\((?:UriBraces\()?"([^\"]+)"\)?,\s*HTTP_(GET|POST|PUT|DELETE)'
        for source in files:
            for path, method in re.findall(pattern, source.read_text()):
                if path.startswith(("/api/", "/action/", "/setup/api/")) or path in ("/health", "/actions", "/log"):
                    registered.add((path.replace("{}", "{id}"), method.lower()))
        documented = {(path, method) for path, item in SPEC["paths"].items() for method in item}
        self.assertEqual(registered, documented)

    def test_references_resolve_and_operation_ids_are_unique(self):
        def check(value):
            if isinstance(value, dict):
                if "$ref" in value:
                    self.assertTrue(value["$ref"].startswith("#/"))
                    target = SPEC
                    for part in value["$ref"][2:].split("/"):
                        target = target[part]
                for child in value.values():
                    check(child)
            elif isinstance(value, list):
                for child in value:
                    check(child)
        check(SPEC)
        ids = [op["operationId"] for item in SPEC["paths"].values() for op in item.values()]
        self.assertEqual(len(ids), len(set(ids)))

    def test_management_requires_sessions_and_setup_is_explicitly_public(self):
        for path, item in SPEC["paths"].items():
            for method, operation in item.items():
                if path.startswith("/setup/api/") or path in ("/health", "/api/login", "/api/recovery") or (path, method) == ("/api/account-mode", "get"):
                    self.assertEqual([], operation["security"], (path, method))
                elif path.startswith("/api/keys") or path == "/api/scopes" or (path.startswith("/api/kvm") and not (path == "/api/kvm" and method == "get")) or path in ("/api/password", "/api/logout"):
                    self.assertEqual([{"SessionBearer": []}], operation["security"], (path, method))
                if path.startswith(("/api/users", "/api/firmware")) or (path, method) == ("/api/account-mode", "put"):
                    self.assertEqual([{"SessionBearer": []}], operation["security"], (path, method))
                    self.assertTrue(operation["x-admin-session"])
                if "requestBody" in operation:
                    self.assertEqual({"application/x-www-form-urlencoded"}, set(operation["requestBody"]["content"]))
                if path.startswith("/setup/api/"):
                    self.assertIn("404", operation["responses"])
        self.assertEqual("log:read", SPEC["paths"]["/log"]["get"]["x-required-scope"])
        self.assertEqual([{"url": "/", "description": "This device or local mock server"}], SPEC["servers"])


class DocumentationServingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location("api_docs_dev_server", ROOT / "tools/web/dev-server.py")
        cls.server = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.server)

    def static(self, path):
        captured = []
        class Request:
            mock = None
            def send(self, *args):
                captured.append(args)
        self.assertTrue(self.server.Handler.static(Request(), path), path)
        self.assertEqual(1, len(captured))
        return captured[0]

    def test_documentation_and_definition_are_served_without_authentication(self):
        for path in ("/docs",):
            status, body, mime, headers = self.static(path)
            self.assertEqual(200, status)
            self.assertIn(b'id="api-explorer"', body)
            self.assertIn("text/html", mime)
            self.assertNotIn("unsafe-inline", headers["Content-Security-Policy"])
        status, body, mime, _ = self.static("/openapi.json")
        self.assertEqual(200, status)
        self.assertIn("application/json", mime)
        self.assertEqual(SPEC, json.loads(body))

    def test_documentation_aliases_redirect_to_the_canonical_url(self):
        for path in ("/docs/", "/swagger"):
            status, _, _, headers = self.static(path)
            self.assertEqual(302, status)
            self.assertEqual("/docs", headers["Location"])

    def test_mock_success_payloads_follow_the_documented_schemas(self):
        board = self.server.MockBoard("admin", "password123")
        board.sessions["docs-test"] = "admin"
        paths = ["/health", "/actions", "/log", "/api/session", "/api/recovery", "/api/keys",
                 "/api/scopes", "/api/kvm", "/api/kvm/catalog", "/api/kvm/catalog/source", "/api/firmware"]
        for path in paths:
            with self.subTest(path=path):
                status, payload = board.handle("GET", path, {}, {"Authorization": "Bearer docs-test"}, b"")
                self.assertEqual(200, status)
                schema = SPEC["paths"][path]["get"]["responses"]["200"]["content"]["application/json"]["schema"]
                Draft202012Validator({**SPEC, **schema}).validate(payload)

    def test_mock_firmware_update_checks_permissions_and_the_selected_version(self):
        board = self.server.MockBoard("admin", "password123")
        board.sessions.update({"admin-token": "admin", "operator-token": "guest"})

        def request(method, suffix="", token="admin-token", **form):
            headers = {"Authorization": "Bearer " + token} if token else {}
            return board.handle(method, "/api/firmware" + suffix, {}, headers, urlencode(form).encode())

        self.assertEqual(401, request("POST", "/check", token=None)[0])
        self.assertEqual(403, request("PUT", "/automatic", token="operator-token", enabled="true")[0])
        self.assertFalse(request("GET")[1]["automatic"])
        self.assertEqual(409, request("POST", "/install", version="1.0.1")[0])
        self.assertEqual(202, request("POST", "/check")[0])
        board.firmware_started -= 2
        self.assertEqual("available", request("GET")[1]["state"])
        self.assertEqual(409, request("POST", "/install", version="1.0.2")[0])
        self.assertEqual(202, request("POST", "/install", version="1.0.1")[0])
        board.firmware_started -= 5
        self.assertEqual("restarting", request("GET")[1]["state"])
        board.firmware_started -= 4
        self.assertEqual("1.0.1", request("GET")[1]["currentVersion"])

    def test_documentation_assets_are_local_and_available(self):
        page = (ROOT / "firmware/web/docs.html").read_text()
        paths = re.findall(r'(?:src|href)="(/assets/[^\"]+)"', page)
        self.assertTrue(paths)
        for path in paths:
            status, body, _, _ = self.static(path)
            self.assertEqual(200, status)
            self.assertTrue(body)
        self.assertNotRegex(page, r'<script[^>]*src="https?://')
        self.assertNotIn('swagger-ui', page)
        self.assertTrue((ROOT / 'firmware/web/js/docs/docs-core.js').is_file())


if __name__ == "__main__":
    unittest.main()
