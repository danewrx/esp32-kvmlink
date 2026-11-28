# Compress static files once during the build; the ESP32 only transfers the bytes.
import gzip
import hashlib
import json
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
assets = []
for filename in env.GetProjectOption("board_build.embed_files").splitlines():
    filename = filename.strip()
    if not filename:
        continue
    source = project / filename
    relative = source.relative_to(project / "web").as_posix()
    path = {"index.html": "/", "login.html": "/login", "setup.html": "/setup", "docs.html": "/docs"}.get(relative, "/assets/" + relative)
    assets.append((path, source.read_bytes(), source.suffix in (".html", ".css", ".js")))
manifest = json.loads((project.parent / "project.json").read_text())
assets.append(("/project.json", json.dumps(manifest, ensure_ascii=False, separators=(",", ":")).encode("utf-8"), True))

openapi = (project.parent / "api/openapi.json").read_bytes()
assets.append(("/openapi.json", openapi, True))

content = "#pragma once\n#include <stdint.h>\n#include <stddef.h>\n"
content += "struct WebAssetCache { const char *path; const uint8_t *gzip; size_t size; const char *etag; };\n"
content += "static const uint8_t OPENAPI_JSON[] = {\n"
for offset in range(0, len(openapi), 24):
    content += ",".join(str(value) for value in openapi[offset:offset + 24]) + ",\n"
content += "};\n"
entries = []
for index, (path, raw, compress) in enumerate(assets):
    etag = 'W/"' + hashlib.sha256(raw).hexdigest()[:24] + '"'
    name = "WEB_GZIP_" + str(index)
    data = gzip.compress(raw, compresslevel=9, mtime=0) if compress else b""
    if data:
        content += "static const uint8_t " + name + "[] = {\n"
        for offset in range(0, len(data), 24):
            content += ",".join(str(value) for value in data[offset:offset + 24]) + ",\n"
        content += "};\n"
    entries.append("{" + json.dumps(path) + "," + (name if data else "nullptr") + "," + str(len(data)) + "," + json.dumps(etag) + "}")
content += "static const WebAssetCache WEB_ASSET_CACHE[] = {\n" + ",\n".join(entries) + "\n};\n"
header = Path(env.subst("$BUILD_DIR")) / "generated" / "web_asset_cache.h"
header.parent.mkdir(parents=True, exist_ok=True)
if not header.exists() or header.read_text() != content:
    header.write_text(content)
