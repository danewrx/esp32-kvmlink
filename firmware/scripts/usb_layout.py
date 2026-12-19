# Record how PlatformIO's upload would write this build over USB (images, offsets, flash settings),
# so releases can ship a USB bundle that flashes without PlatformIO.
import json
from pathlib import Path

Import("env")


def write_layout(target, source, env):
    layout = {
        "chip": env.subst("$BOARD_MCU"),
        # The same expressions the platform's upload command passes to esptool.
        "flashMode": env.subst("${__get_board_flash_mode(__env__)}"),
        "flashFreq": env.subst("${__get_board_f_image(__env__)}"),
        "flashSize": env.BoardConfig().get("upload.flash_size", "detect"),
        "images": [{"offset": env.subst(offset), "path": env.subst(path)} for offset, path in env.get("FLASH_EXTRA_IMAGES", [])],
        "application": {"offset": env.subst("$ESP32_APP_OFFSET"), "path": str(target[0])},
    }
    Path(env.subst("$BUILD_DIR"), "flash.json").write_text(json.dumps(layout, indent=2) + "\n")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", write_layout)
