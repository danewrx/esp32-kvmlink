"""Embed the OTA download source and public verification key in the firmware."""
import os
import re
from pathlib import Path

Import("env")

repo = os.getenv("KVMLINK_OTA_REPO", "")
key_file = os.getenv("KVMLINK_OTA_PUBLIC_KEY_FILE", "")
version = os.getenv("KVMLINK_RELEASE_VERSION", "")
if any((repo, key_file, version)):
    if not re.fullmatch(r"[A-Za-z0-9-]+/[A-Za-z0-9_.-]+", repo) or repo.split("/")[1] in (".", ".."):
        raise ValueError("KVMLINK_OTA_REPO must name a GitHub repository as owner/repo")
    if not re.fullmatch(r"(?:0|[1-9][0-9]{0,6})(?:\.(?:0|[1-9][0-9]{0,6})){2}", version) or any(
        int(part) > 1_000_000 for part in version.split(".")
    ):
        raise ValueError("KVMLINK_RELEASE_VERSION must be a numeric major.minor.patch version")
    if not key_file:
        raise ValueError("Set KVMLINK_OTA_PUBLIC_KEY_FILE to the release verification public key")
    key = Path(key_file).read_text(encoding="ascii").strip()
    if len(key) > 512 or not re.fullmatch(r"-----BEGIN PUBLIC KEY-----\n[A-Za-z0-9+/=\n]+\n-----END PUBLIC KEY-----", key):
        raise ValueError("Use a PEM public key for OTA verification")
    content = f'''#pragma once
static constexpr char OTA_REPO[] = "{repo}";
static constexpr char OTA_VERSION[] = "{version}";
static constexpr char OTA_PUBLIC_KEY[] = R"PEM({key}
)PEM";
'''
else:
    content = '''#pragma once
static constexpr char OTA_REPO[] = "";
static constexpr char OTA_VERSION[] = "";
static constexpr char OTA_PUBLIC_KEY[] = "";
'''

generated = Path(env.subst("$BUILD_DIR")) / "generated"
generated.mkdir(parents=True, exist_ok=True)
header = generated / "ota_config.h"
if not header.exists() or header.read_text() != content:
    header.write_text(content)
env.AppendUnique(CPPPATH=[str(generated)])
