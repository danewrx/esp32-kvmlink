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
