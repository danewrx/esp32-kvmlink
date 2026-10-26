import os
from urllib.parse import urlsplit
from SCons.Errors import UserError

Import("env")

url = os.environ.get("KVM_CATALOG_URL", "").strip()
try:
    parsed = urlsplit(url)
    valid = (parsed.scheme == "http" and parsed.hostname and parsed.port != 0
             and not parsed.username and not parsed.password and not parsed.query and not parsed.fragment)
except ValueError:
    valid = False
if not valid:
    raise UserError("Set KVM_CATALOG_URL to the local catalogue server, for example http://192.168.1.10:8081/")

env.Append(CPPDEFINES=[
    ("KVM_CATALOG_ALLOW_HTTP", 1),
    ("KVM_CATALOG_BASE_URL", env.StringifyMacro(url.rstrip("/") + "/")),
])
