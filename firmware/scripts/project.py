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
network_name = manifest.get("setupNetworkName")
if (not isinstance(network_name, str) or not network_name.strip()
        or len(network_name.encode("utf-8")) > 27
        or any(ord(char) < 32 or ord(char) == 127 for char in network_name)):
    raise ValueError("setupNetworkName must be a non-empty name of at most 27 UTF-8 bytes without control characters")
network_literal = "".join("\\x%02x" % byte for byte in network_name.encode("utf-8"))
config = '#pragma once\nstatic constexpr char SETUP_NETWORK_NAME[] = "' + network_literal + '";\n'
config_header = generated / "project_config.h"
if not config_header.exists() or config_header.read_text() != config:
    config_header.write_text(config)
data = json.dumps(manifest, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
for offset in range(0, len(data), 24):
    content += ",".join(str(value) for value in data[offset:offset + 24]) + ",\n"
content += "};\n"
if not header.exists() or header.read_text() != content:
    header.write_text(content)
env.Append(CPPPATH=[str(generated)])
