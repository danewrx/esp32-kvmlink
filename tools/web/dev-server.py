#!/usr/bin/env python3
"""Local server for working on the web UI without flashing the board.

It serves firmware/web/ straight from disk, so a browser refresh shows your edits, and answers the API either
by passing requests through to a real board or with fake data:

    tools/web/dev-server.py --mock
    tools/web/dev-server.py --board http://192.168.10.199

It restarts itself when the server or firmware profile code changes. Catalogue edits appear without restarting.

In mock mode, open /__dev to switch scenarios (keyboard unplugged, clock not set, empty or full log,
setup page states). Sign in with the mock account from the README or supply your own with --user and --password.
"""

import argparse
import importlib.util
from pathlib import Path
import http.client
import hashlib
import json
import os
import re
import secrets
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse
from urllib.request import urlopen

ROOT = str(Path(__file__).resolve().parents[2])
FIRMWARE = Path(ROOT) / "firmware"
WEB = str(FIRMWARE / "web")
SRC = str(FIRMWARE / "src")
CATALOG = Path(ROOT) / "catalog"
DEFAULT_CATALOG_URL = re.search(r'#define KVM_CATALOG_BASE_URL "([^"]+)"',
                              (FIRMWARE / "src/net/catalog_client.h").read_text()).group(1)
_spec = importlib.util.spec_from_file_location("catalog_builder", Path(ROOT) / "tools/catalog/build.py")
catalog_builder = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(catalog_builder)

PAGES = {"/": "index.html", "/login": "login.html", "/setup": "setup.html", "/docs": "docs.html"}
TYPES = {".html": "text/html", ".css": "text/css", ".js": "text/javascript", ".jpg": "image/jpeg", ".png": "image/png", ".svg": "image/svg+xml"}
CATALOG_TYPES = {".json": "application/json", ".jpg": TYPES[".jpg"], ".png": TYPES[".png"]}

# What the board sends with every page, so a change the real device would block is blocked here too.
SECURITY_HEADERS = {
    "Content-Security-Policy": "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self' https://api.github.com; img-src 'self' https: http:; "
                               "base-uri 'none'; form-action 'none'; frame-ancestors 'none'",
    "X-Content-Type-Options": "nosniff",
    "Referrer-Policy": "no-referrer",
    "Cache-Control": "no-store",
}


def json_error(error, message=None):
    """Same shape as jsonError() in firmware/src/core/json_util.cpp."""
    if message is None:
        message = error[:1].upper() + error[1:]
        if message[-1:] not in ".!?":
            message += "."
    return {"error": error, "message": message}


def normalize_catalog_url(value):
    value = value.strip(" \t\r\n\v\f")
    error = "Enter a valid HTTP or HTTPS URL for the catalogue directory or index.json."
    try:
        parsed = urlparse(value)
        host = parsed.netloc.split(":")[0]
        valid = (0 < len(value) <= 512 and value.startswith(("http://", "https://"))
                 and len(host) <= 253 and all(re.fullmatch(r"[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?", label) for label in host.split("."))
                 and all(32 < ord(c) < 127 and c not in '\\"<>?#@' for c in value)
                 and not re.search(r"%(?![A-Fa-f0-9]{2})", value)
                 and (":" not in parsed.netloc or parsed.netloc.split(":", 1)[1].isdigit() and 1 <= parsed.port <= 65535)
                 and not any(part in (".", "..") for part in parsed.path.split("/")))
    except (ValueError, TypeError):
        valid = False
    if not valid:
        raise ValueError(error)
    if value.endswith("/index.json"):
        value = value[:-10]
    if not value.endswith("/"):
        value += "/"
    if len(value) > 512:
        raise ValueError(error)
    return value


def catalog_path_valid(path):
    return isinstance(path, str) and bool(re.fullmatch(r"[A-Za-z0-9_./-]+", path)) and not path.startswith("/") and ".." not in path


# ---------------------------------------------------------------------------------------------
# The firmware's own tables, read from the source so the fake data cannot drift from it
# ---------------------------------------------------------------------------------------------

def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def profile_files():
    """The files of the KVM profiles the firmware lists in firmware/src/kvm/profiles.cpp, in order (the first is the default)."""
    registry = read(os.path.join(SRC, "kvm", "profiles.cpp"))
    listed = re.findall(r"&([A-Z0-9_]+),", registry.split("profiles[KVM_MAX_PROFILES]", 1)[-1].split("};", 1)[0])
    if not listed:
        sys.exit("dev-server: could not find the list of KVM profiles in firmware/src/kvm/profiles.cpp. "
                 "Update profile_files() in tools/web/dev-server.py.")
    folder = os.path.join(SRC, "kvm", "profiles")
    paths = []
    for symbol in listed:
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if name.endswith(".cpp") and ("const KvmProfile %s =" % symbol) in read(path):
                paths.append(path)
                break
        else:
            sys.exit("dev-server: no file under firmware/src/kvm/profiles/ defines %s." % symbol)
    return paths


def build_groups(actions, group_defs):
    return [{"scope": "actions:" + gid, "label": label, "actions": [
        {"scope": "actions:" + a["id"], "id": a["id"], "label": a["label"]} for a in actions if a["group_id"] == gid]}
        for gid, label in group_defs]


def load_profiles():
    """Every profile the firmware lists, read from its source, so the fake data cannot drift from it."""
    profiles = [load_firmware_profile(path) for path in profile_files()]
    for path in sorted(CATALOG.glob("brands/*/models/*/manifest.json")):
        manifest = catalog_builder.validate(json.loads(path.read_text()))
        profile = manifest_profile(manifest)
        existing = next((i for i, p in enumerate(profiles) if p["id"] == profile["id"]), None)
        if existing is None:
            profiles.append(profile)
        else:
            profiles[existing] = profile
    return profiles


def manifest_profile(manifest):
    labels = {g["id"]: g["label"] for g in manifest["groups"]}
    actions = [{"id": a["id"], "label": a["label"], "group_id": a["group"],
                "group": labels[a["group"]], "confirm": a.get("confirm")} for a in manifest["actions"]]
    index = json.loads(catalog_builder.build())
    metadata = next((p for p in index["profiles"] if p["id"] == manifest["id"]), {})
    return {**manifest, "manifest": manifest, "actions": actions,
            "image": "/catalog/" + metadata["image"] if metadata.get("image") else "",
            "brandLogo": "/catalog/" + metadata["brandLogo"] if metadata.get("brandLogo") else "",
            "groups": build_groups(actions, list(labels.items()))}


def load_firmware_profile(path):
    text = read(path)
    header = re.search(r'const KvmProfile \w+ = \{\s*"([^"]+)",\s*"([^"]+)"', text)
    group_block = text.split("KvmGroup GROUPS[]", 1)[-1].split("};", 1)[0]
    group_defs = re.findall(r'\{"([a-z0-9-]+)",\s*"([^"]+)"\}', group_block)

    labels = dict(group_defs)
    actions = []
    for m in re.finditer(r'^\s*\{"([^"]+)",\s*"([^"]+)",\s*"([^"]+)",\s*\w+,\s*\{[^}]*\},\s*KVM_SCOPE\(\d+\)'
                         r'(?:,\s*"([^"]*)")?\},', text, re.M):
        actions.append({"id": m.group(1), "label": m.group(2), "group_id": m.group(3),
                        "group": labels.get(m.group(3), m.group(3)), "confirm": m.group(4)})

    groups = build_groups(actions, group_defs)

    if not header or not actions or not groups or sum(len(g["actions"]) for g in groups) != len(actions):
        sys.exit("dev-server: could not read the KVM profile in %s. " % path +
                 "Update load_firmware_profile() in tools/web/dev-server.py.")
    return {"id": header.group(1), "name": header.group(2), "actions": actions, "groups": groups}


# ---------------------------------------------------------------------------------------------
# Mock board
# ---------------------------------------------------------------------------------------------

EXPIRY_PRESETS = (7, 30, 60, 90)
KEY_STATES = {"ready": "Ready", "expired": "Expired", "missing": "KVM not installed", "clock": "Clock not set"}
EXPIRY_DEFAULT = 30
MAX_KEYS = 16
MAX_USERS = 8
MAX_PROFILES = 8
MAX_EXPIRY_DAYS = 3650
LOG_CAPACITY = 100
RESULT_TEXT = {200: "ok", 401: "unauthorised", 403: "forbidden", 404: "unknown action", 503: "keyboard not connected"}
FAILED_LOGINS = 5
LOCK_SECONDS = 60

SAMPLE_NETWORKS = [
    {"ssid": "HomeNet", "rssi": -48, "open": False},
    {"ssid": "HomeNet 5G-guest", "rssi": -61, "open": False},
    {"ssid": "Cafe <Free> & \"Fast\"", "rssi": -74, "open": True},
    {"ssid": "Neighbour", "rssi": -83, "open": False},
]

DEFAULT_SCENARIO = {
    "keyboard": "connected",     # connected | disconnected
    "clock": "set",              # set | unset
    "log": "normal",             # empty | normal | full
    "keys": "some",              # none | some | full
    "setup": "full",             # full | claim | closed
    "setup_networks": "some",    # some | none
    "setup_outcome": "joined",   # joined | failed
    "kvm_models": "one",         # one | two
}
SCENARIO_CHOICES = {
    "keyboard": ["connected", "disconnected"],
    "clock": ["set", "unset"],
    "log": ["empty", "normal", "full"],
    "keys": ["none", "some", "full"],
    "setup": ["full", "claim", "closed"],
    "setup_networks": ["some", "none"],
    "setup_outcome": ["joined", "failed"],
    "kvm_models": ["one", "two"],
}


def setup_wifi_error(ssid, password):
    if not 1 <= len(ssid.encode()) <= 32:
        return "Choose a network, or type its name (up to 32 characters)."
    if len(password.encode()) > 63:
        return "The password is too long (up to 63 characters)."
    if 0 < len(password.encode()) < 8:
        return "A Wi-Fi password is at least 8 characters."
    return None


def setup_account_error(username, password, confirm):
    if not re.fullmatch(r"[A-Za-z0-9._-]{1,32}", username):
        return "The username must be 1 to 32 letters, numbers, dots, dashes or underscores."
    if not 8 <= len(password.encode()) <= 128:
        return "The account password must be 8 to 128 characters."
    if password != confirm:
        return "The two account passwords do not match."
    if password.lower() == username.lower():
        return "The account password must not be the same as the username."
    return None


class MockBoard:
    def __init__(self, user, password):
        self.profiles = load_profiles()
        self.user, self.password = user, password
        self.started = time.time()
        self.lock = threading.Lock()
        self.scenario = dict(DEFAULT_SCENARIO)
        self.history = {}
        self.installed_ids = {self.profiles[0]["id"]}
        self.catalog_url = DEFAULT_CATALOG_URL
        self.reset_runtime()

    # -- state --------------------------------------------------------------------------------

    def use_profile(self, profile_id):
        self.profile = next(p for p in self.profiles if p["id"] == profile_id)
        self.actions, self.groups = self.profile["actions"], self.profile["groups"]

    def profile_name(self, profile_id):
        profile = next((p for p in self.profiles if p["id"] == profile_id), None)
        return profile["name"] if profile else profile_id

    def listed_profiles(self):
        return [p for p in self.profiles if p["id"] in self.installed_ids]

    def catalog_download(self, path, maximum):
        if not catalog_path_valid(path):
            raise ValueError("A catalogue entry is invalid.")
        try:
            if self.catalog_url == DEFAULT_CATALOG_URL:
                raw = (CATALOG / path).read_bytes()
            else:
                with urlopen(self.catalog_url + path, timeout=12) as response:
                    raw = response.read(maximum + 1)
        except OSError as error:
            raise ValueError("The catalogue could not be downloaded. Installed profiles still work offline.") from error
        if not raw or len(raw) > maximum:
            raise ValueError("The catalogue download was incomplete or exceeded its size limit.")
        return raw

    def catalog_index(self):
        if self.catalog_url == DEFAULT_CATALOG_URL:
            return json.loads(catalog_builder.build())
        index = json.loads(self.catalog_download("index.json", 65536), object_pairs_hook=catalog_builder.unique_object)
        if not isinstance(index, dict) or type(index.get("schemaVersion")) is not int or index["schemaVersion"] != 1 or not isinstance(index.get("profiles"), list) or len(index["profiles"]) > 128:
            raise ValueError("The catalogue format is not supported by this firmware.")
        for entry in index["profiles"]:
            if not isinstance(entry, dict) or not catalog_builder.identifier(entry.get("id"), 40) or not catalog_path_valid(entry.get("manifest")) or not isinstance(entry.get("sha256"), str) or not re.fullmatch(r"[A-Fa-f0-9]{64}", entry["sha256"]) or not catalog_builder.integer(entry.get("bytes"), 1, catalog_builder.MAX_BYTES):
                raise ValueError("A catalogue entry is invalid.")
            catalog_builder.version_parts(entry.get("profileVersion"))
        return index

    def catalog_asset_url(self, path):
        if not catalog_path_valid(path):
            return ""
        return ("/catalog/" if self.catalog_url == DEFAULT_CATALOG_URL else self.catalog_url) + path

    def reset_runtime(self):
        self.use_profile(self.profiles[0]["id"])
        self.sessions = {}
        self.multiple_accounts = False
        self.operators = {}
        self.firmware = {"configured": True, "currentVersion": "1.0.0", "automatic": False,
                         "state": "idle", "availableVersion": "", "progress": 0, "message": ""}
        self.firmware_started = 0.0
        self.key_tokens = {}
        self.failures = 0
        self.locked_until = 0
        self.seq = 0
        self.log = []
        self.keys = []
        self.setup = {"phase": "idle", "polls": 0, "scan": 2, "ssid": "", "user": "", "reason": ""}
        self.setup_pending_account = None
        self.setup_network_only = False
        self.setup_wifi_credentials = None
        self.seed_log()
        self.seed_keys()

    def now(self):
        return int(time.time())

    def uptime(self, at=None):
        return 10800 + int((at or time.time()) - self.started)

    def clock_set(self):
        return self.scenario["clock"] == "set"

    # -- log ----------------------------------------------------------------------------------

    def add_log(self, client, action, status, who="", kind="none", took=3, at=None, count=1):
        at = at or self.now()
        if status != 200 and self.log:
            last = self.log[0]
            if (last["status"], last["client"], last["whoType"], last["who"], last["action"]) == \
                    (status, client, kind, who, action):
                last["count"] += 1
                last["last"], last["uptime"], last["ms"] = at, self.uptime(at), took
                return
        self.seq += 1
        who_text = "-"
        if kind != "none" and who:
            who_text = {"key": "key: ", "attempt": "tried: "}.get(kind, "") + who
        self.log.insert(0, {
            "seq": self.seq, "count": count, "first": at, "last": at, "uptime": self.uptime(at), "client": client,
            "action": action, "who": who, "whoType": kind, "status": status, "result": RESULT_TEXT.get(status, "error"),
            "ok": status == 200, "whoText": who_text, "ms": took})
        del self.log[LOG_CAPACITY:]

    def seed_log(self):
        self.log = []
        mode = self.scenario["log"]
        if mode == "empty":
            return
        now = self.now()
        if mode == "full":
            ids = [a["id"] for a in self.actions]
            for i in range(LOG_CAPACITY):
                status = 200 if i % 7 else 503
                self.add_log("192.168.10.%d" % (20 + i % 5), ids[i % len(ids)], status, "admin", "user",
                             took=100 + i, at=now - (LOG_CAPACITY - i) * 90)
            return
        events = [
            (7200, "192.168.10.50", "login", 200, "admin", "user", 480, 1),
            (7100, "192.168.10.50", "pc1", 200, "admin", "user", 262, 1),
            (6900, "192.168.10.50", "focus", 200, "admin", "user", 260, 1),
            (5400, "192.168.10.77", "pc2", 200, "rofi menu", "key", 261, 1),
            (3000, "10.0.0.9", "login", 401, "root", "attempt", 489, 4),
            (1200, "192.168.10.50", "pc1", 503, "admin", "user", 2, 1),
            (600, "192.168.10.50", "nope", 404, "admin", "user", 1, 1),
            (300, "192.168.10.50", "focus", 200, "admin", "user", 258, 1),
        ]
        for ago, client, action, status, who, kind, took, count in events:
            self.add_log(client, action, status, who, kind, took, now - ago)
            self.log[0]["count"] = count

    # -- keys ---------------------------------------------------------------------------------

    def scope_catalogue(self, profile=None):
        groups = self.groups if profile is None else profile["groups"]
        return {a["scope"]: a["id"] for g in groups for a in g["actions"]}

    def seed_keys(self):
        self.keys = []
        mode = self.scenario["keys"]
        if mode == "none":
            return
        now, day = self.now(), 86400
        every = [a["scope"] for g in self.groups for a in g["actions"]]
        sets = [
            ("rofi menu", [a["scope"] for a in self.groups[0]["actions"]] + ["log:read"], now - 9 * day, now + 21 * day, now - 600),
            ("stream deck", every, now - 40 * day, 0, 0),
            ("old script", [self.groups[1]["actions"][0]["scope"]], now - 120 * day, now - 30 * day, 0),
        ]
        for name, scopes, created, expires, used in sets:
            self.keys.append(self.new_key(name, scopes, created, expires, used))
        other = [p for p in self.listed_profiles() if p["id"] != self.profile["id"]]
        if other:
            scopes = [a["scope"] for g in other[0]["groups"] for a in g["actions"]]
            self.keys.append(self.new_key("other KVM remote", scopes, now - 5 * day, 0, 0, other[0]["id"]))
        if mode == "full":
            for i in range(MAX_KEYS - len(self.keys)):
                self.keys.append(self.new_key("key %d" % (i + 4), ["log:read"], now - day, 0, 0))

    def new_key(self, name, scopes, created, expires, used, kvm=None):
        return {"id": secrets.token_hex(4), "name": name, "owner": self.user, "scopes": scopes,
                "created": created, "expires": expires, "lastUsed": used, "kvm": kvm or self.profile["id"]}

    def access_text(self, scopes, profile=None):
        groups = self.groups if profile is None else profile["groups"]
        have = set(scopes)
        total = sum(len(g["actions"]) for g in groups)
        held = [sum(1 for a in g["actions"] if a["scope"] in have) for g in groups]
        parts = []
        if total and sum(held) == total:
            parts.append("All actions")
        else:
            for g, n in zip(groups, held):
                if n:
                    parts.append(g["label"] + (" (%d of %d)" % (n, len(g["actions"])) if n < len(g["actions"]) else ""))
        if "log:read" in have:
            parts.append("Read log")
        return ", ".join(parts)

    def key_json(self, k):
        expired = bool(k["expires"] and self.clock_set() and self.now() >= k["expires"])
        profile = next((p for p in self.listed_profiles() if p["id"] == k["kvm"]), None)
        access = self.access_text(k["scopes"], profile) if profile else "Permissions are unavailable until this KVM profile is installed."
        state = "expired" if expired else "missing" if profile is None else "clock" if k["expires"] and not self.clock_set() else "ready"
        return {"id": k["id"], "name": k["name"], "owner": k["owner"], "scopes": k["scopes"] if profile else [],
                "access": access, "kvm": k["kvm"], "kvmName": profile["name"] if profile else k["kvm"], "active": state == "ready",
                "state": state, "stateLabel": KEY_STATES[state],
                "created": k["created"], "expires": k["expires"], "lastUsed": k["lastUsed"], "expired": expired}

    def expiry_json(self):
        never = {"id": "never", "label": "No expiration", "days": 0,
                 "warning": "A key that never expires stays valid until you revoke it."}
        if not self.clock_set():
            return {"default": "never", "options": [dict(never, label="No expiration (the clock is not set)")]}
        options = [{"id": str(d), "label": "%d days" % d, "days": d} for d in EXPIRY_PRESETS]
        options.append({"id": "custom", "label": "Custom", "custom": True,
                        "placeholder": "Days (1 to %d)" % MAX_EXPIRY_DAYS})
        options.append(never)
        return {"default": str(EXPIRY_DEFAULT), "options": options}

    def parse_scopes(self, text, profile=None):
        groups = self.groups if profile is None else profile["groups"]
        mask, catalogue = set(), self.scope_catalogue(profile)
        for name in (n.strip() for n in text.split(",")):
            if not name:
                continue
            if name == "actions":
                mask.update(catalogue)
            elif name == "log:read":
                mask.add(name)
            elif any(g["scope"] == name for g in groups):
                mask.update(a["scope"] for g in groups if g["scope"] == name for a in g["actions"])
            elif name in catalogue:
                mask.add(name)
            else:
                return None, name
        return mask, None

    # -- request handling ---------------------------------------------------------------------

    def handle(self, method, path, query, headers, body):
        with self.lock:
            return self.route(method, path, query, headers, body)

    def authed(self, headers):
        auth = headers.get("Authorization", "")
        token = auth[7:] if auth.startswith("Bearer ") else ""
        return self.sessions.get(token)

    def authenticated_key(self, headers):
        auth = headers.get("Authorization", "")
        token = auth[7:] if auth.startswith("Bearer ") else ""
        key_id = self.key_tokens.get(token)
        key = next((k for k in self.keys if k["id"] == key_id), None)
        if not key or self.key_json(key)["state"] != "ready":
            return None
        key["lastUsed"] = self.now() if self.clock_set() else 0
        return key

    def route(self, method, path, query, headers, body):
        form = {k: v[0] for k, v in parse_qs(body.decode("utf-8", "replace"), keep_blank_values=True).items()}
        user = self.authed(headers)
        admin = user == self.user
        key = self.authenticated_key(headers)
        profile = next(p for p in self.listed_profiles() if p["id"] == key["kvm"]) if key else self.profile

        def deny():
            return (403, json_error("forbidden")) if user or key else (401, json_error("unauthorised"))

        if path == "/api/firmware" or path.startswith("/api/firmware/"):
            if not admin:
                return deny()
            return self.firmware_route(method, path, form)

        if path == "/api/account-mode":
            if method == "PUT":
                if not admin:
                    return deny()
                enabled = form.get("enabled")
                if enabled not in ("true", "false"):
                    return 400, json_error("invalid setting", "Set enabled to true or false.")
                self.multiple_accounts = enabled == "true"
                if not self.multiple_accounts:
                    self.sessions = {token: name for token, name in self.sessions.items() if name == self.user}
            if method in ("GET", "PUT"):
                return 200, {"multipleAccounts": self.multiple_accounts}

        if path == "/api/users" or path.startswith("/api/users/"):
            if not admin:
                return deny()
            if not self.multiple_accounts:
                return 409, json_error("multiple accounts are disabled", "Enable multiple accounts in Settings first.")
            return self.manage_users(method, path, form, user)

        if path == "/health" and method == "GET":
            keyboard = self.scenario["keyboard"] == "connected"
            return 200, {"ok": True, "keyboard": keyboard, "ip": "192.168.10.99", "rssi": -58,
                         "uptime": self.uptime(), "version": "dev-mock",
                         "kvm": {"id": self.profile["id"], "name": self.profile["name"]}}

        if path.startswith("/api/kvm/"):
            if not admin:
                return deny()
            if path == "/api/kvm/catalog/source" and method in ("GET", "PUT", "DELETE"):
                if method == "PUT":
                    try:
                        self.catalog_url = normalize_catalog_url(form.get("url", ""))
                    except ValueError as error:
                        return 400, json_error("invalid catalogue URL", str(error))
                elif method == "DELETE":
                    self.catalog_url = DEFAULT_CATALOG_URL
                result = {"url": self.catalog_url, "defaultUrl": DEFAULT_CATALOG_URL,
                          "help": "Use the HTTP or HTTPS URL of the directory containing index.json, or index.json itself.",
                          "warning": "Only use a catalogue source you trust or host yourself. We recommend leaving the default source unchanged unless you know what you're doing."}
                if method != "GET":
                    self.add_log("127.0.0.1", "catalog:source", 200, user, "user")
                    result["message"] = "Default catalogue source restored." if method == "DELETE" else "Catalogue source saved."
                return 200, result
            if path == "/api/kvm/catalog" and method == "GET":
                try:
                    index = self.catalog_index()
                except (ValueError, KeyError, TypeError) as error:
                    return 502, json_error("catalogue unavailable", str(error))
                for entry in index["profiles"]:
                    existing = next((p for p in self.listed_profiles() if p["id"] == entry["id"]), None)
                    builtin = entry["id"] == self.profiles[0]["id"]
                    version = catalog_builder.version_text(existing["profileVersion"]) if existing else None
                    update = bool(existing and not builtin and catalog_builder.version_parts(entry["profileVersion"]) > catalog_builder.version_parts(version))
                    active = entry["id"] == self.profile["id"]
                    full = not existing and len(self.installed_ids) >= MAX_PROFILES
                    can_install = not builtin and (not existing or update) and not active and not full
                    entry.update(installed=bool(existing), builtin=builtin, installedVersion=version,
                                 canInstall=can_install, updateAvailable=update, canUpdate=update and can_install,
                                 updateSummary="Update available: v" + catalog_builder.version_text(entry["profileVersion"]) if update else "",
                                 installLabel="Built in" if builtin else "Update" if update else "Installed" if existing else "Install",
                                 notice="Select another KVM before updating this profile." if update and active else
                                        "Remove an unused profile to make room." if full and not builtin else "")
                    for key in ("image", "brandLogo"):
                        if key in entry:
                            entry[key] = self.catalog_asset_url(entry[key])
                    entry.pop("manifest", None)
                    entry.pop("sha256", None)
                return 200, index
            if method == "POST" and path in ("/api/kvm/install", "/api/kvm/import"):
                try:
                    if path.endswith("/install"):
                        index = self.catalog_index()
                        entry = next(e for e in index["profiles"] if e["id"] == form.get("profile"))
                        download = self.catalog_download(entry["manifest"], catalog_builder.MAX_BYTES)
                        if len(download) != entry["bytes"] or hashlib.sha256(download).hexdigest().lower() != entry["sha256"].lower():
                            raise ValueError("The profile does not match the catalogue checksum. Nothing was installed.")
                        raw = download.decode("utf-8")
                    else:
                        raw = form.get("manifest", "")
                    if not raw or len(raw.encode()) > catalog_builder.MAX_BYTES:
                        raise ValueError("Manifest size is outside the supported range.")
                    manifest = catalog_builder.validate(json.loads(raw, object_pairs_hook=catalog_builder.unique_object), allow_legacy=True)
                    if path.endswith("/install") and (manifest["id"] != entry["id"] or catalog_builder.version_parts(manifest["profileVersion"]) != catalog_builder.version_parts(entry["profileVersion"])):
                        raise ValueError("The downloaded profile identity does not match the catalogue.")
                    profile_id = manifest["id"]
                    updating = profile_id in self.installed_ids
                    if profile_id == self.profiles[0]["id"]:
                        raise ValueError("The built-in recovery profile cannot be replaced.")
                    if profile_id == self.profile["id"]:
                        raise ValueError("Select another KVM before updating the active profile.")
                    if profile_id not in self.installed_ids and len(self.installed_ids) >= MAX_PROFILES:
                        raise ValueError("Profile storage is full. Remove an unused profile first.")
                    if profile_id in self.history:
                        old = self.history[profile_id]
                        catalog_builder.compatible(old, manifest)
                        version = catalog_builder.version_parts(manifest["profileVersion"])
                        old_version = catalog_builder.version_parts(old["profileVersion"])
                        if version < old_version or (manifest != old and version == old_version):
                            raise ValueError("Install a newer profile version. Existing versions cannot change contents.")
                    self.history[profile_id] = manifest
                    profile = manifest_profile(manifest)
                    if path.endswith("/install"):
                        for key in ("image", "brandLogo"):
                            profile[key] = self.catalog_asset_url(entry.get(key, ""))
                    self.profiles = [p for p in self.profiles if p["id"] != profile_id] + [profile]
                    self.installed_ids.add(profile_id)
                    self.add_log("127.0.0.1", "kvm:install", 200, user, "user")
                    return 200, {"ok": True, "message": "Profile updated." if updating else "Profile installed. Select it when you are ready to use it."}
                except (ValueError, KeyError, TypeError, StopIteration) as error:
                    return 400, json_error("profile install failed", str(error) or "This KVM is not in the catalogue.")
            match = re.fullmatch(r"/api/kvm/profiles/([a-z0-9-]+)", path)
            if match and method == "DELETE":
                profile_id = match.group(1)
                if profile_id not in self.installed_ids or profile_id == self.profiles[0]["id"]:
                    return 400, json_error("profile removal failed", "Only downloaded profiles can be removed.")
                if profile_id == self.profile["id"]:
                    return 400, json_error("profile removal failed", "Select another KVM before removing this profile.")
                revoked = {k["id"] for k in self.keys if k["kvm"] == profile_id}
                self.keys = [k for k in self.keys if k["id"] not in revoked]
                self.key_tokens = {token: key_id for token, key_id in self.key_tokens.items() if key_id not in revoked}
                self.installed_ids.remove(profile_id)
                self.add_log("127.0.0.1", "kvm:remove", 200, user, "user")
                return 200, {"ok": True, "message": "Profile removed and its API keys revoked."}

        if path == "/api/kvm" and method in ("GET", "PUT"):
            if (method == "PUT" and not admin) or (method == "GET" and not user and not key):
                return deny()
            if method == "PUT":
                wanted = form.get("profile", "").strip()
                if wanted not in [p["id"] for p in self.listed_profiles()]:
                    return 404, json_error("no such KVM")
                if wanted != self.profile["id"]:
                    self.use_profile(wanted)
                    self.add_log("127.0.0.1", "kvm:select", 200, user, "user")
            payload = {"active": {"id": self.profile["id"], "name": self.profile["name"]},
                         "storageReady": True, "maxManifestBytes": catalog_builder.MAX_BYTES,
                         "profileSlots": {"used": len(self.listed_profiles()), "max": MAX_PROFILES,
                                          "message": f"{len(self.listed_profiles())} of {MAX_PROFILES} profile slots in use",
                                          "help": "Includes the built-in recovery profile."},
                         "profiles": [{"id": p["id"], "name": p["name"], "brand": p["brand"], "model": p["model"],
                                       "image": p.get("image", ""), "brandLogo": p.get("brandLogo", ""),
                                       "author": p.get("author", "Unknown"),
                                       "description": p.get("description", ""),
                                       "version": catalog_builder.version_text(p["profileVersion"]),
                                       "builtin": p == self.profiles[0],
                                       "removeConfirm": "Uninstall " + p["name"] + "? All API keys created for this KVM will be permanently revoked. Reinstalling it will require new keys.",
                                       "canRemove": p != self.profiles[0] and p["id"] != self.profile["id"]} for p in self.listed_profiles()]}
            payload["active"] = next(p for p in payload["profiles"] if p["id"] == self.profile["id"])
            return 200, payload

        if path == "/actions" and method == "GET":
            out = []
            for a in profile["actions"]:
                item = {"id": a["id"], "label": a["label"], "group": a["group"]}
                if a["confirm"]:
                    item["confirm"] = a["confirm"]
                last = next((e for e in self.log if e["action"] == a["id"] and e["status"] == 200), None) if user or key else None
                if last:
                    item["last"] = {"epoch": last["last"] if self.clock_set() else 0, "uptime": last["uptime"]}
                out.append(item)
            return 200, out

        m = re.fullmatch(r"/action/([^/]+)", path)
        if m and method == "POST":
            time.sleep(0.25)
            action = next((a for a in profile["actions"] if a["id"] == m.group(1)), None)
            if not user and not key:
                self.add_log("127.0.0.1", "", 401)
                return deny()
            actor, kind = (key["name"], "key") if key else (user, "user")
            if not action:
                self.add_log("127.0.0.1", m.group(1)[:31], 404, actor, kind)
                return 404, json_error("unknown action " + m.group(1), "Unknown action")
            if key and "actions:" + action["id"] not in key["scopes"]:
                self.add_log("127.0.0.1", action["id"], 403, actor, kind)
                return 403, json_error("forbidden", "Your account is not allowed to do that")
            if self.scenario["keyboard"] != "connected":
                self.add_log("127.0.0.1", action["id"], 503, actor, kind)
                return 503, json_error("keyboard not connected", "Keyboard not connected")
            self.add_log("127.0.0.1", action["id"], 200, actor, kind, took=262)
            return 200, {"ok": True, "action": action["id"], "message": "Sent: " + action["label"]}

        if path == "/log" and method == "GET":
            if not admin and not key:
                return deny()
            if key and "log:read" not in key["scopes"]:
                return 403, json_error("forbidden")
            limit = max(1, min(LOG_CAPACITY, int((query.get("limit") or ["50"])[0] or 50)))
            return 200, {"total": len(self.log), "entries": self.log[:limit]}

        if path == "/api/login" and method == "POST":
            now = time.time()
            if now < self.locked_until:
                wait = int(self.locked_until - now) + 1
                return 429, dict(json_error("too many attempts", "Too many attempts. Try again in %d seconds." % wait),
                                 retryAfter=wait)
            username, password = form.get("username", "").strip().lower(), form.get("password", "")
            if not self.multiple_accounts and not username:
                username = self.user
            if not username or not password:
                return 400, json_error("username and password are required" if self.multiple_accounts else "password is required")
            is_admin = username == self.user
            expected = self.password if is_admin else self.operators.get(username) if self.multiple_accounts else None
            if password != expected:
                self.failures += 1
                if self.failures >= FAILED_LOGINS:
                    self.failures, self.locked_until = 0, now + LOCK_SECONDS
                return 401, json_error("invalid username or password")
            self.failures = 0
            token = secrets.token_hex(32)
            self.sessions[token] = username
            self.add_log("127.0.0.1", "login", 200, username, "user", took=480)
            return 200, {"token": token, "user": username, "role": "admin" if is_admin else "operator", "expiresIn": 1800}

        if path == "/api/recovery" and method == "GET":
            setup_network = json.loads((Path(ROOT) / "project.json").read_text())["setupNetworkName"] + "-C0E8"
            return 200, {
                "title": "Forgot your password?",
                "intro": "Passwords cannot be recovered, but you can reset the accounts from the KVM itself. "
                         "You need to be next to it.",
                "options": [
                    {"title": "Reset the accounts",
                     "steps": "Hold the BOOT button for 3 seconds until the LED turns amber, then let go.",
                     "effect": "Removes all accounts and API keys. The Wi-Fi settings are kept."},
                    {"title": "Reset everything",
                     "steps": "Hold the BOOT button for 10 seconds until the LED turns red, then let go.",
                     "effect": "Removes all accounts, API keys and the Wi-Fi settings."},
                ],
                "after": f"The KVM restarts after the LED flashes green. Join the Wi-Fi network called {setup_network} "
                         "and create a new admin account on the page that opens.",
            }

        if path == "/api/logout" and method == "POST":
            if not user:
                return deny()
            token = headers.get("Authorization", "")[7:]
            self.sessions.pop(token, None)
            return 204, None

        if path == "/api/session" and method == "GET":
            if key:
                return 200, {"type": "key", "user": key["name"], "role": "user", "admin": False,
                             "keyId": key["id"], "scopes": key["scopes"]}
            if not user:
                return deny()
            return 200, {"type": "session", "user": user, "role": "admin" if admin else "operator", "admin": admin,
                         "multipleAccounts": self.multiple_accounts, "scopes": list(self.scope_catalogue()) + (["log:read"] if admin else [])}

        if path == "/api/password" and method == "POST":
            if not user:
                return deny()
            current, new, confirm = form.get("current_password", ""), form.get("new_password", ""), form.get("confirm_password")
            if not current or not new:
                return 400, json_error("current and new password are required")
            if confirm is not None and confirm != new:
                return 400, json_error("the two new passwords do not match")
            if current != (self.password if admin else self.operators.get(user)):
                return 400, json_error("the current password is incorrect")
            if not 8 <= len(new.encode()) <= 128:
                return 400, json_error("the new password must be 8 to 128 characters")
            if new == current:
                return 400, json_error("the new password must be different from the current one")
            if new.lower() == user:
                return 400, json_error("the new password must not be the same as the username")
            if admin:
                self.password = new
            else:
                self.operators[user] = new
            keep = headers.get("Authorization", "")[7:]
            self.sessions = {token: name for token, name in self.sessions.items() if token == keep or name != user}
            self.add_log("127.0.0.1", "password", 200, user, "user")
            return 200, {"ok": True}

        if path == "/api/scopes" and method == "GET":
            if not admin:
                return deny()
            profile_id = query.get("kvm", [self.profile["id"]])[0]
            profile = next((p for p in self.listed_profiles() if p["id"] == profile_id), None)
            if profile is None:
                return 404, json_error("no such KVM")
            return 200, {"kvm": profile["id"], "profiles": [{"id": p["id"], "name": p["name"]} for p in self.listed_profiles()],
                         "profileHelp": "The key uses this KVM's actions and permissions, regardless of the dashboard selection.",
                         "groups": profile["groups"], "all": "actions", "allLabel": "All actions", "log": "log:read",
                         "logLabel": "Read the action log"}

        if path == "/api/keys" and method == "GET":
            if not admin:
                return deny()
            body_ = {"max": MAX_KEYS, "clockSet": self.clock_set(), "expiry": self.expiry_json(),
                     "keys": [self.key_json(k) for k in self.keys],
                     "states": [{"id": state, "label": label} for state, label in KEY_STATES.items()]}
            if not self.clock_set():
                body_["notice"] = ("The board's clock is not set yet, so keys with an expiry cannot be created "
                                   "or used until it is.")
            return 200, body_

        if path == "/api/keys" and method == "POST":
            if not admin:
                return deny()
            return self.create_key(user, form)

        m = re.fullmatch(r"/api/keys/([0-9a-f]+)", path)
        if m and method == "DELETE":
            if not admin:
                return deny()
            before = len(self.keys)
            self.keys = [k for k in self.keys if k["id"] != m.group(1)]
            if len(self.keys) == before:
                return 404, json_error("no such key")
            self.key_tokens = {token: key_id for token, key_id in self.key_tokens.items() if key_id != m.group(1)}
            self.add_log("127.0.0.1", "key:revoke", 200, user, "user")
            return 204, None

        if path.startswith("/setup/api/"):
            return self.setup_route(method, path[len("/setup/api/"):], form)

        return 404, json_error("not found")

    def firmware_route(self, method, path, form):
        status = self.firmware
        now = time.monotonic()
        elapsed = now - self.firmware_started
        latest = "1.0.1"
        if status["state"] == "checking" and elapsed >= 1:
            if status["currentVersion"] == latest:
                status.update(state="current", availableVersion="", message="The board is up to date.")
            else:
                status.update(state="available", availableVersion=latest, message="Verified firmware is available.")
        if status["state"] == "installing":
            status["progress"] = min(100, int(elapsed * 25))
            if status["progress"] == 100:
                status.update(state="restarting", message="Update verified. The board is restarting.")
                self.firmware_started = now
        elif status["state"] == "restarting" and elapsed >= 3:
            status.update(state="current", currentVersion=latest, availableVersion="", message="The board is up to date.")
        elif status["automatic"] and status["currentVersion"] != latest and status["state"] in ("idle", "available") and elapsed >= 10:
            status.update(state="installing", availableVersion=latest, progress=0, message="")
            self.firmware_started = now

        if method == "GET" and path == "/api/firmware":
            return 200, dict(status)
        if status["state"] in ("checking", "installing", "restarting"):
            return 409, json_error("firmware operation unavailable", "Wait for the current operation to finish.")
        if method == "POST" and path == "/api/firmware/check":
            status.update(state="checking", availableVersion="", progress=0, message="")
            self.firmware_started = now
            return 202, dict(status)
        if method == "POST" and path == "/api/firmware/install":
            if not status["availableVersion"] or form.get("version") != status["availableVersion"]:
                return 409, json_error("firmware operation unavailable", "Select the verified version before installing.")
            status.update(state="installing", progress=0, message="")
            self.firmware_started = now
            return 202, dict(status)
        if method == "PUT" and path == "/api/firmware/automatic":
            enabled = form.get("enabled")
            if enabled not in ("true", "false"):
                return 400, json_error("invalid preference", "Set enabled to true or false.")
            status["automatic"] = enabled == "true"
            self.firmware_started = now
            return 200, dict(status)
        return 404, json_error("not found")

    def manage_users(self, method, path, form, actor):
        if path == "/api/users" and method == "GET":
            users = [{"username": self.user, "role": "admin"}]
            users.extend({"username": name, "role": "operator"} for name in self.operators)
            return 200, {"max": MAX_USERS, "users": users}

        creating = path == "/api/users" and method == "POST"
        match = re.fullmatch(r"/api/users/([^/]+)", path)
        if not creating and (not match or method not in ("PUT", "DELETE")):
            return 404, json_error("not found")
        original = match.group(1).lower() if match else ""
        if not creating:
            if original == self.user:
                return 403, json_error("the administrator account is protected")
            if original not in self.operators:
                return 404, json_error("no such user")
        if method != "DELETE":
            username = form.get("username", original).strip().lower()
            password = form.get("password", "")
            if not re.fullmatch(r"[a-z0-9._-]{1,32}", username):
                return 400, json_error("invalid username", "Use 1 to 32 letters, numbers, dots, dashes or underscores.")
            if (creating or password) and (not 8 <= len(password.encode()) <= 128 or password.lower() == username):
                return 400, json_error("invalid password", "Use 8 to 128 UTF-8 bytes and a password different from the username.")
            if username != original and (username == self.user or username in self.operators):
                return 409, json_error("that username is already in use")
            if creating and len(self.operators) + 1 >= MAX_USERS:
                return 409, json_error("the account limit has been reached")
            if username == original and not password:
                return 200, {"ok": True}
            self.operators[username] = password or self.operators[original]
            if original and original != username:
                del self.operators[original]
        else:
            del self.operators[original]
        if original:
            self.sessions = {token: name for token, name in self.sessions.items() if name != original}
        status = 201 if creating else 200
        action = "user:create" if creating else "user:delete" if method == "DELETE" else "user:update"
        self.add_log("127.0.0.1", action, status, actor, "user")
        return status, {"ok": True}

    def create_key(self, user, form):
        profile_id = form.get("kvm", self.profile["id"])
        profile = next((p for p in self.listed_profiles() if p["id"] == profile_id), None)
        if profile is None:
            return 404, json_error("no such KVM")
        name = form.get("name", "").strip()
        if not 1 <= len(name) <= 32 or len(name.encode()) > 64 or any(ord(c) < 32 or ord(c) == 127 for c in name):
            return 400, json_error("the name must be 1 to 32 characters")
        scopes, bad = self.parse_scopes(form.get("scopes", ""), profile)
        if scopes is None:
            return 400, json_error("unknown scope: " + bad)
        if not scopes:
            return 400, json_error("choose at least one scope")
        days = form.get("expires_in_days", "")
        if days and (not days.isdigit() or len(days) > 5 or int(days) > MAX_EXPIRY_DAYS):
            return 400, json_error("the expiry must be a whole number of days, from 0 (never) to %d" % MAX_EXPIRY_DAYS)
        days = int(days or 0)
        if days and not self.clock_set():
            return 409, json_error("the board's clock is not set yet, so a key with an expiry cannot be created; "
                                   "create one that never expires, or try again once the board is online")
        if len(self.keys) >= MAX_KEYS:
            return 409, json_error("the key limit has been reached; revoke a key first")
        now = self.now() if self.clock_set() else 0
        key = self.new_key(name, sorted(scopes), now, now + days * 86400 if days else 0, 0, profile["id"])
        self.keys.append(key)
        token = "kvm_%s_%s" % (key["id"], secrets.token_hex(32))
        self.key_tokens[token] = key["id"]
        self.add_log("127.0.0.1", "key:create", 201, user, "user")
        return 201, {"key": token, "info": self.key_json(key)}

    # -- setup page ---------------------------------------------------------------------------

    def setup_route(self, method, name, form):
        if self.scenario["setup"] == "closed":
            return 404, json_error("setup is closed", "Setup is closed. Restart the KVM to open it again.")
        claim = self.scenario["setup"] == "claim"
        s = self.setup

        if name == "state" and method == "GET":
            scanning = not claim and s["scan"] > 0
            if scanning:
                s["scan"] -= 1
            if s["phase"] == "connecting":
                s["polls"] -= 1
                if s["polls"] <= 0:
                    failed = self.scenario["setup_outcome"] == "failed"
                    s["phase"] = "failed" if failed else "wifi_connected" if self.setup_network_only else "connected"
                    s["reason"] = "the password was not accepted." if failed else ""
                    if not failed and not self.setup_network_only:
                        self.finish_setup_account()
                    if failed:
                        self.setup_wifi_credentials = None
                    self.setup_pending_account = None
            networks = [] if claim or scanning or self.scenario["setup_networks"] == "none" else SAMPLE_NETWORKS
            connected = s["phase"] == "connected"
            return 200, {"mode": "claim" if claim else "full", "state": s["phase"], "scanning": scanning,
                         "networks": networks, "ssid": s["ssid"], "user": s["user"],
                         "wifiConnected": s["phase"] in ("wifi_connected", "connected"),
                         "username": s["user"] or "admin", "url": "http://192.168.10.99/" if connected else "",
                         "reason": s["reason"],
                         "wifiHelp": "Choose the Wi-Fi network your KVM should join. Only 2.4 GHz networks are supported.",
                         "wifiPasswordHelp": "Leave the password empty if this network does not require one."}

        if name == "scan" and method == "POST":
            if s["phase"] in ("connecting", "connected"):
                return 409, json_error("Setup is already in progress.")
            s["scan"] = 2
            return 202, {}

        if name == "retry" and method == "POST":
            if s["phase"] == "failed":
                s["phase"] = "idle"
            return 204, None

        if name == "connect" and method == "POST":
            if claim or s["phase"] in ("connecting", "connected"):
                return 409, dict(json_error("A network connection cannot be started right now."), step="wifi")
            ssid = form.get("ssid_manual") or form.get("ssid", "")
            password = form.get("password", "")
            error = setup_wifi_error(ssid, password)
            if error:
                return 400, dict(json_error(error), step="wifi")
            self.setup_network_only = True
            self.setup_wifi_credentials = (ssid, password)
            self.setup_pending_account = None
            s.update(ssid=ssid, reason="", phase="connecting", polls=3)
            return 202, {}

        if name in ("validate", "save") and method == "POST":
            if s["phase"] in ("connecting", "connected"):
                return 409, json_error("Setup is already in progress.")
            ssid = form.get("ssid_manual") or form.get("ssid", "")
            wifi_password, username = form.get("password", ""), form.get("username", "").strip() or "admin"
            password, confirm = form.get("account_password", ""), form.get("account_confirm", "")
            step = form.get("step")
            if name == "validate":
                if step == "wifi" and not claim:
                    error = setup_wifi_error(ssid, wifi_password)
                elif step == "account":
                    error = setup_account_error(username, password, confirm)
                else:
                    return 400, json_error("Unknown setup step.")
                if error:
                    return 400, dict(json_error(error), step=step)
                return 200, {"ok": True, "ssid": ssid} if step == "wifi" else {"ok": True, "username": username.lower()}
            if self.setup_network_only and s["phase"] != "wifi_connected":
                return 409, dict(json_error("Connect to your Wi-Fi network before continuing."), step="wifi")
            error = None if claim else setup_wifi_error(ssid, wifi_password)
            if error:
                return 400, dict(json_error(error), step="wifi")
            error = setup_account_error(username, password, confirm)
            if error:
                return 400, dict(json_error(error), step="account")
            if s["phase"] == "wifi_connected" and (not self.setup_wifi_credentials or self.setup_wifi_credentials[0] != ssid):
                return 409, dict(json_error("Connect to your Wi-Fi network before continuing."), step="wifi")
            ready = s["phase"] == "wifi_connected"
            s.update(ssid=ssid, user=username.lower(), reason="", polls=3,
                     phase="connected" if claim or ready else "connecting")
            self.setup_network_only = False
            self.setup_pending_account = (username.lower(), password)
            if claim or ready:
                self.finish_setup_account()
                self.setup_pending_account = None
                self.setup_wifi_credentials = None
            return 202, {}

        return 404, json_error("not found")

    def finish_setup_account(self):
        if self.setup_pending_account:
            self.user, self.password = self.setup_pending_account
            self.multiple_accounts = False
            self.operators.clear()
            self.sessions.clear()
            self.keys.clear()
            self.key_tokens.clear()


DEV_PAGE = """<!doctype html>
<meta charset="utf-8"><title>Dev scenarios</title>
<style>body{font:16px system-ui;max-width:40rem;margin:2rem auto;padding:0 1rem}
label{display:block;margin:.8rem 0 .2rem;font-weight:600}select,button{font:inherit;padding:.4rem}
button{margin-top:1rem}code{background:#8882;padding:.1rem .3rem}</style>
<h1>Mock scenarios</h1>
<p>Open <a href="/">the dashboard</a> or <a href="/setup">the setup page</a>. Changes apply to the next request.</p>
<form id="f"></form>
<button id="reset">Reset everything (also signs everyone out)</button>
<script>
const choices = %CHOICES%;
const labels = {keyboard: 'Keyboard', clock: 'Board clock', log: 'Log', keys: 'API keys', setup: 'Setup page',
  setup_networks: 'Setup: Wi-Fi networks found', setup_outcome: 'Setup: result of joining Wi-Fi', kvm_models: 'KVM models available'};
const form = document.getElementById('f');
async function load() {
  const state = await (await fetch('/__dev/state')).json();
  form.replaceChildren();
  for (const [key, options] of Object.entries(choices)) {
    const label = document.createElement('label'); label.textContent = labels[key] || key;
    const select = document.createElement('select');
    options.forEach((o) => select.add(new Option(o, o)));
    select.value = state[key];
    select.onchange = async () => { await fetch('/__dev/state', {method: 'POST', body: JSON.stringify({[key]: select.value})}); load(); };
    label.append(document.createElement('br'), select);
    form.append(label);
  }
}
document.getElementById('reset').onclick = async () => { await fetch('/__dev/state', {method: 'POST', body: '{"reset":true}'}); load(); };
load();
</script>
"""


# ---------------------------------------------------------------------------------------------
# HTTP
# ---------------------------------------------------------------------------------------------

def read_static_file(directory, name, content_types):
    root = os.path.realpath(directory)
    try:
        asset = os.path.realpath(os.path.join(root, name), strict=True)
        if not asset.startswith(root.rstrip(os.sep) + os.sep):
            return None
        content_type = content_types.get(os.path.splitext(asset)[1])
        if not content_type or not os.path.isfile(asset):
            return None
        with open(asset, "rb") as file:
            return file.read(), content_type
    except (OSError, ValueError):
        return None


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    mock = None      # MockBoard, in mock mode
    board = None     # (host, port), in board mode
    board_lock = threading.Lock()

    def log_message(self, fmt, *args):
        sys.stderr.write("%s %s\n" % (self.address_string(), fmt % args))

    def send(self, status, body=b"", content_type=None, extra=None):
        self.send_response(status)
        if content_type:
            self.send_header("Content-Type", content_type)
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def static(self, path):
        if path in ("/docs/", "/swagger"):
            self.send(302, b"", None, {**SECURITY_HEADERS, "Location": "/docs"})
            return True
        if path == "/openapi.json":
            self.send(200, (Path(ROOT) / "api/openapi.json").read_bytes(),
                      "application/json; charset=utf-8", SECURITY_HEADERS)
            return True
        if path == "/project.json":
            self.send(200, (Path(ROOT) / "project.json").read_bytes(),
                      "application/json; charset=utf-8", SECURITY_HEADERS)
            return True
        if self.mock and path.startswith("/catalog/"):
            asset = read_static_file(CATALOG, path.removeprefix("/catalog/"), CATALOG_TYPES)
            if asset is None:
                return False
            body, content_type = asset
            self.send(200, body, content_type, SECURITY_HEADERS)
            return True
        name = PAGES.get(path)
        if not name and path.startswith("/assets/") and path.endswith((".css", ".js", ".jpg", ".png", ".svg")):
            name = path.removeprefix("/assets/")
            if ".." in name.split("/"):
                return False
        if not name:
            return False
        asset = read_static_file(WEB, name, TYPES)
        if asset is None:
            return False
        body, content_type = asset
        self.send(200, body, content_type + "; charset=utf-8", SECURITY_HEADERS)
        return True

    def handle_request(self):
        url = urlparse(self.path)
        if self.command in ("GET", "HEAD") and self.static(url.path):
            return

        length = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(length) if length else b""

        if self.mock:
            if url.path == "/__dev" and self.command == "GET":
                page = DEV_PAGE.replace("%CHOICES%", json.dumps(SCENARIO_CHOICES))
                return self.send(200, page.encode(), "text/html; charset=utf-8", {"Cache-Control": "no-store"})
            if url.path == "/__dev/state":
                return self.dev_state(body)
            status, payload = self.mock.handle(self.command, url.path, parse_qs(url.query, keep_blank_values=True), self.headers, body)
            extra = {"Cache-Control": "no-store"}
            if status == 429:
                extra["Retry-After"] = str(payload["retryAfter"])
            if payload is None:
                return self.send(status, b"", None, extra)
            return self.send(status, json.dumps(payload).encode(), "application/json; charset=utf-8", extra)

        self.proxy(url, body)

    def dev_state(self, body):
        mock = self.mock
        with mock.lock:
            if self.command == "POST":
                change = json.loads(body or b"{}")
                if change.get("reset"):
                    mock.scenario = dict(DEFAULT_SCENARIO)
                    mock.reset_runtime()
                for key, value in change.items():
                    if value in SCENARIO_CHOICES.get(key, []):
                        mock.scenario[key] = value
                        if key == "log":
                            mock.seq = 0
                            mock.seed_log()
                        if key == "keys":
                            mock.seed_keys()
                        if key == "kvm_models":
                            mock.installed_ids = {p["id"] for p in (mock.profiles[:1] if value == "one" else mock.profiles)}
                            if mock.profile["id"] not in mock.installed_ids:
                                mock.use_profile(mock.profiles[0]["id"])
                        if key.startswith("setup"):
                            mock.setup.update(phase="idle", scan=2, polls=0)
            payload = json.dumps(mock.scenario).encode()
        self.send(200, payload, "application/json", {"Cache-Control": "no-store"})

    def proxy(self, url, body):
        host, port = self.board
        headers = {k: v for k, v in self.headers.items() if k.lower() in ("authorization", "content-type")}
        headers["Connection"] = "close"
        target = url.path + ("?" + url.query if url.query else "")
        response = None
        with self.board_lock:   # the board handles one request at a time
            for attempt in range(3):
                try:
                    conn = http.client.HTTPConnection(host, port, timeout=45)
                    conn.request(self.command, target, body or None, headers)
                    response = conn.getresponse()
                    data = response.read()
                    break
                except (OSError, http.client.HTTPException):
                    time.sleep(0.4)
        if response is None:
            message = json.dumps(json_error("board unreachable", "Cannot reach the board.")).encode()
            return self.send(502, message, "application/json; charset=utf-8")
        extra = {k: v for k, v in response.getheaders() if k.lower() in ("retry-after", "cache-control")}
        self.send(response.status, data, response.getheader("Content-Type"), extra)

    do_GET = do_POST = do_PUT = do_DELETE = do_HEAD = handle_request


def watch_stamp():
    profiles = os.path.join(SRC, "kvm", "profiles")
    files = [os.path.abspath(__file__), os.path.join(SRC, "kvm", "profiles.cpp"), str(Path(ROOT) / "tools/catalog/build.py")] + [
        os.path.join(profiles, f) for f in sorted(os.listdir(profiles))]
    return [(f, os.stat(f).st_mtime_ns) for f in files if os.path.isfile(f)]


def watch_for_changes():
    """Catalogue requests read files directly; only code changes need a restart."""
    def loop():
        seen = watch_stamp()
        while True:
            time.sleep(1)
            if watch_stamp() != seen:
                print("\nChanged on disk, restarting...", flush=True)
                os.execv(sys.executable, [sys.executable] + sys.argv)

    threading.Thread(target=loop, daemon=True).start()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--mock", action="store_true", help="answer the API with fake data (default)")
    mode.add_argument("--board", metavar="URL", help="pass API requests through to this board, e.g. http://192.168.10.199")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--host", default="127.0.0.1", help="address to listen on (default: this computer only)")
    parser.add_argument("--user", default="admin", help="mock account name")
    parser.add_argument("--password", default="password123", help="mock account password")
    args = parser.parse_args()

    if args.board:
        target = urlparse(args.board if "//" in args.board else "http://" + args.board)
        if not target.hostname:
            parser.error("--board needs a URL such as http://192.168.10.199")
        Handler.board = (target.hostname, target.port or 80)
        print("Passing the API through to %s:%d. Actions you run really type on the KVM." % Handler.board)
    else:
        Handler.mock = MockBoard(args.user.lower(), args.password)
        print("Mock board. Sign in as %s. Scenarios: http://%s:%d/__dev" % (
            args.user.lower(), args.host, args.port))

    watch_for_changes()
    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print("Serving firmware/web/ at http://%s:%d/  (sign-in: /login, setup page: /setup)" % (args.host, args.port))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print()


if __name__ == "__main__":
    main()
