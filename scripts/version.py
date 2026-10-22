# PlatformIO pre-build script: embeds `git describe` as FW_VERSION (falls back to "dev").
import subprocess

Import("env")


def git_version():
    try:
        return subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"],
            cwd=env.subst("$PROJECT_DIR"),
            stderr=subprocess.DEVNULL,
            text=True,
        ).strip()
    except Exception:
        return "dev"


env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(git_version()))])

## Review notes
## Review notes

- Because the move is mostly renames, review it with rename detection on (`git diff -M`, or GitHub's default view). The only files with real changes are `src/core/config.h`, `src/http/api_server.h`, `src/http/api_server.cpp`, `src/net/net_services.cpp`, `src/net/provisioning.cpp`, `platformio.ini` and `CONTRIBUTING.md`.
- Suggested follow-ups: versioned stored records and an API reference.

🤖 Generated with [Claude Code](https://claude.com/claude-code)


- Because the move is mostly renames, review it with rename detection on (`git diff -M`, or GitHub's default view). The only files with real changes are `src/core/config.h`, `src/http/api_server.h`, `src/http/api_server.cpp`, `src/net/net_services.cpp`, `src/net/provisioning.cpp`, `platformio.ini` and `CONTRIBUTING.md`.
- Suggested follow-ups: versioned stored records and an API reference.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
