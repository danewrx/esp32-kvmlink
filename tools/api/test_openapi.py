import importlib.util
import json
import re
import unittest
from pathlib import Path

from jsonschema import Draft202012Validator
from openapi_spec_validator import validate

ROOT = Path(__file__).resolve().parents[2]
SPEC = json.loads((ROOT / "api/openapi.json").read_text())


class OpenApiTests(unittest.TestCase):
    def test_definition_is_valid_openapi(self):
        validate(SPEC)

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
                if path.startswith("/setup/api/") or path in ("/health", "/api/login", "/api/recovery"):
                    self.assertEqual([], operation["security"], (path, method))
                elif path.startswith("/api/keys") or path == "/api/scopes" or (path.startswith("/api/kvm") and not (path == "/api/kvm" and method == "get")) or path in ("/api/password", "/api/logout"):
                    self.assertEqual([{"SessionBearer": []}], operation["security"], (path, method))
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
            self.assertIn(b'id="swagger-ui"', body)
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
                 "/api/scopes", "/api/kvm", "/api/kvm/catalog", "/api/kvm/catalog/source"]
        for path in paths:
            with self.subTest(path=path):
                status, payload = board.handle("GET", path, {}, {"Authorization": "Bearer docs-test"}, b"")
                self.assertEqual(200, status)
                schema = SPEC["paths"][path]["get"]["responses"]["200"]["content"]["application/json"]["schema"]
                Draft202012Validator({**SPEC, **schema}).validate(payload)

    def test_documentation_assets_are_local_and_available(self):
        page = (ROOT / "firmware/web/docs.html").read_text()
        paths = re.findall(r'(?:src|href)="(/assets/[^\"]+)"', page)
        self.assertTrue(paths)
        for path in paths:
            status, body, _, _ = self.static(path)
            self.assertEqual(200, status)
            self.assertTrue(body)
        self.assertNotRegex(page, r'<script[^>]*src="https?://')


if __name__ == "__main__":
    unittest.main()
