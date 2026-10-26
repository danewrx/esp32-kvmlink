#!/usr/bin/env python3
"""Validate profile manifests and build the static download catalogue."""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CATALOG = ROOT / "catalog"
MAX_BYTES = 24576


def require(condition, message):
    if not condition:
        raise ValueError(message)


def identifier(value, maximum):
    return isinstance(value, str) and len(value) <= maximum and re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", value)


def text(value, maximum):
    return isinstance(value, str) and 0 < len(value.encode()) <= maximum and all(ord(c) >= 32 for c in value)


def integer(value, minimum, maximum):
    return type(value) is int and minimum <= value <= maximum


def version_parts(value):
    if integer(value, 1, 1000000):
        return value, 0, 0
    require(isinstance(value, str) and re.fullmatch(r"(?:0|[1-9][0-9]{0,6})\.(?:0|[1-9][0-9]{0,6})\.(?:0|[1-9][0-9]{0,6})", value), "Invalid version")
    parts = tuple(map(int, value.split(".")))
    require(all(part <= 1000000 for part in parts), "Invalid version")
    return parts


def version_text(value):
    return ".".join(map(str, version_parts(value)))


def usage(value):
    return integer(value, 4, 0x73) or integer(value, 0xe0, 0xe7)


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate JSON key: {key}")
        result[key] = value
    return result


def validate(profile, allow_legacy=False):
    require(type(profile) is dict, "Manifest must be an object")
    require(integer(profile.get("schemaVersion"), 1, 1), "Unsupported schema")
    version = profile.get("profileVersion")
    require(allow_legacy or isinstance(version, str), "Version must use three dotted numbers")
    version_parts(version)
    require(profile.get("engine") == "usb-hotkeys-v1", "Unsupported engine")
    require(identifier(profile.get("id"), 40), "Invalid profile ID")
    for field, maximum in [("name", 96), ("brand", 48), ("model", 64)]:
        require(text(profile.get(field), maximum), f"Invalid {field}")
    if "author" in profile:
        require(text(profile["author"], 96), "Invalid author")
    if "description" in profile:
        require(text(profile["description"], 256), "Invalid description")
    hotkeys = profile.get("hotkeys", {})
    require(type(hotkeys) is dict, "Invalid hotkey settings")
    for field, maximum in [("prefixTaps", 8), ("holdMs", 250), ("gapMs", 250)]:
        require(integer(hotkeys.get(field), 1, maximum), f"Invalid {field}")
    groups, actions = profile.get("groups"), profile.get("actions")
    require(type(groups) is list and 1 <= len(groups) <= 16, "Invalid group count")
    require(type(actions) is list and 1 <= len(actions) <= 62, "Invalid action count")
    group_ids, action_ids, bits = set(), set(), set()
    for group in groups:
        require(type(group) is dict, "Invalid action group")
        gid = group.get("id")
        require(identifier(gid, 24) and gid != "actions" and gid not in group_ids, "Invalid or duplicate group ID")
        require(text(group.get("label"), 96), "Invalid group label")
        group_ids.add(gid)
    for action in actions:
        require(type(action) is dict, "Invalid action")
        aid, bit = action.get("id"), action.get("scopeBit")
        require(identifier(aid, 24) and aid != "actions" and aid not in action_ids | group_ids, "Invalid or duplicate action ID")
        require(text(action.get("label"), 96), "Invalid action label")
        require(action.get("group") in group_ids, "Unknown action group")
        require(integer(bit, 0, 63) and bit != 18 and bit not in bits, "Invalid, duplicate or reserved permission bit")
        require(usage(action.get("prefix")), "Invalid prefix usage")
        keys = action.get("keys")
        require(type(keys) is list and len(keys) <= 4 and all(usage(k) for k in keys), "Invalid key sequence")
        if "confirm" in action:
            require(text(action["confirm"], 256), "Invalid confirmation")
        bits.add(bit)
        action_ids.add(aid)
    require(group_ids == {a["group"] for a in actions}, "Empty action group")
    return profile


def compatible(previous, current):
    require(previous["id"] == current["id"], "Profile ID changed")
    old = {a["id"]: a["scopeBit"] for a in previous["actions"]}
    new = {a["id"]: a["scopeBit"] for a in current["actions"]}
    require(all(new.get(aid) == bit for aid, bit in old.items()), "Existing action IDs and permission bits must be preserved")


def build(previous=None, catalog=CATALOG):
    entries, ids = [], set()
    if previous:
        for old_path in previous.glob("brands/*/models/*/manifest.json"):
            require((catalog / old_path.relative_to(previous)).is_file(), "Published profile manifests must be retained to preserve their identity")
    for path in sorted(catalog.glob("brands/*/models/*/manifest.json")):
        raw = path.read_bytes()
        require(len(raw) <= MAX_BYTES, f"Manifest too large: {path}")
        profile = validate(json.loads(raw, object_pairs_hook=unique_object))
        require(profile["id"] not in ids, "Duplicate profile ID")
        ids.add(profile["id"])
        brand_dir = path.parents[2]
        brand = json.loads((brand_dir / "brand.json").read_text())
        require(profile["brand"] == brand["name"] and identifier(brand["id"], 40) and brand["id"] == brand_dir.name, "Invalid brand metadata")
        require(identifier(path.parent.name, 64), "Invalid model folder name")
        if previous:
            old_path = previous / path.relative_to(catalog)
            if old_path.exists():
                old_raw = old_path.read_bytes()
                old = validate(json.loads(old_raw), allow_legacy=True)
                compatible(old, profile)
                current_version, old_version = version_parts(profile["profileVersion"]), version_parts(old["profileVersion"])
                require(current_version >= old_version, "Version decreased")
                require(raw == old_raw or current_version > old_version, "Changed manifests require a version bump")
        entry = {k: profile[k] for k in ("id", "name", "brand", "model", "profileVersion", "engine")}
        entry["author"] = profile.get("author", "Unknown")
        entry["description"] = profile.get("description", "")
        entry.update(manifest=path.relative_to(catalog).as_posix(), sha256=hashlib.sha256(raw).hexdigest(), bytes=len(raw))
        for key, asset in [("image", path.parent / "photo.jpg"), ("brandLogo", brand_dir / "logo.png")]:
            if asset.exists():
                entry[key] = asset.relative_to(catalog).as_posix()
        entries.append(entry)
    require(1 <= len(entries) <= 128, "Catalogue must contain 1–128 profiles")
    output = json.dumps({"schemaVersion": 1, "profiles": entries}, indent=2) + "\n"
    require(len(output.encode()) <= 65536, "Catalogue index exceeds board limits")
    return output


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--previous", type=Path)
    args = parser.parse_args()
    try:
        output = build(args.previous)
        index = CATALOG / "index.json"
        if args.check:
            require(index.exists() and index.read_text() == output, "Catalogue index is stale; run python3 tools/catalog/build.py")
        else:
            index.write_text(output)
        print("Catalogue valid")
    except (ValueError, KeyError, TypeError, OSError) as error:
        parser.exit(1, f"catalogue: {error}\n")


if __name__ == "__main__":
    main()
