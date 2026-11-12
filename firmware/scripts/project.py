# Embed the root project settings without maintaining a second source copy.
import json
from pathlib import Path

Import("env")

source = Path(env.subst("$PROJECT_DIR")).parent / "project.json"
generated = Path(env.subst("$BUILD_DIR")) / "generated"
generated.mkdir(parents=True, exist_ok=True)
header = generated / "project_asset.h"
content = "#pragma once\n#include <stdint.h>\nstatic const uint8_t PROJECT_MANIFEST[] = {\n"
manifest = json.loads(source.read_text())
if manifest.get("schemaVersion") != 1:
    raise ValueError("Unsupported project manifest schemaVersion")
data = json.dumps(manifest, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
for offset in range(0, len(data), 24):
    content += ",".join(str(value) for value in data[offset:offset + 24]) + ",\n"
content += "};\n"
if not header.exists() or header.read_text() != content:
    header.write_text(content)
env.Append(CPPPATH=[str(generated)])
