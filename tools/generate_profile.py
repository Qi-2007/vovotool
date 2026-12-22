"""Generate the ARM64 header from both profiles. Optionally verify local game libraries."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "app/src/main/cpp/profile.hpp"
INTERNAL_PROFILES = ROOT / "app/src/internal/profiles"
INTERNAL_HEADER = ROOT / "build/internal/generated/internal_profile.hpp"
# Only these groups share entries or split up the historic functions list.
DISPATCHERS = {
    "core": "tick setDevice setController selectMaps mouseUpdate keyboardUpdate "
            "escapeRoutePredicate escapeRouteCall escapeHandler switchInputMode",
    "craft": "openPageByName stringFromUtf16",
    "daily": "dailyClaimCallback dailyRewardTaken",
    "gameNotice": "stringFromUtf16 actorShowMessage",
    "expedition": "openExpedition",
    "uid": "uidTextSetter textPopulateMesh objectName stringFromUtf16 componentTransform "
           "componentGameObject transformParent objectSetActive objectActiveSelf",
}

PROFILES = {
    "cn": ("cn-7.3.json", "com.miHoYo.Yuanshen"),
    "global": ("global-7.3.json", "com.miHoYo.GenshinImpact"),
}


def read_profile(path):
    def unique_fields(pairs):
        fields = {}
        for key, value in pairs:
            if key in fields:
                raise ValueError(f"Duplicate field {key} in {path}")
            fields[key] = value
        return fields

    return json.loads(path.read_text(encoding="utf8"), object_pairs_hook=unique_fields)


def extend_profile(profile, path):
    """Accept additions only, and require the exact public game build."""
    extra = read_profile(path)
    for key in ("package", "version", "arch", "buildId", "sha256"):
        if extra.pop(key, None) != profile[key]:
            raise ValueError(f"Mismatched {key} in {path}")
    for key in ("layout", "classes", "slots"):
        fields = extra.pop(key, {})
        if not isinstance(fields, dict) or profile[key].keys() & fields.keys():
            raise ValueError(f"Invalid or conflicting {key} fields in {path}")
        profile[key].update(fields)
    for group, rows in extra.items():
        if group in profile or group in DISPATCHERS or not isinstance(rows, list) or not rows:
            raise ValueError(f"Invalid or conflicting group {group} in {path}")
        profile[group] = rows


def load(region, library=None, internal=False):
    filename, package = PROFILES[region]
    path = ROOT / "profiles" / filename
    profile = read_profile(path)
    if (profile["package"] != package or profile["arch"] != "arm64-v8a"
            or not re.fullmatch(r"[0-9._]+", profile["version"])
            or not re.fullmatch(r"[0-9a-f]{40}", profile["buildId"])
            or not re.fullmatch(r"[0-9a-f]{64}", profile["sha256"])):
        raise ValueError(f"Invalid profile metadata in {path}")
    if internal:
        extend_profile(profile, INTERNAL_PROFILES / filename)
    if library:
        raw = library.read_bytes()
        if hashlib.sha256(raw).hexdigest() != profile["sha256"] or bytes.fromhex(profile["buildId"]) not in raw[:65536]:
            raise ValueError(f"Unexpected {region} binary")
    groups = {name: names.split() for name, names in DISPATCHERS.items()}
    entries = {}
    addresses = set()
    for group, rows in profile.items():
        if not isinstance(rows, list):
            continue
        if group != "functions":
            groups[group] = [row["name"] for row in rows]
        for row in rows:
            name, rva = row["name"], row["rva"]
            data = bytes.fromhex(row["bytes"])
            if name in entries or rva in addresses or rva <= 0 or rva % 4 or len(data) != 16:
                raise ValueError(f"Invalid or duplicate entry: {name}")
            if library and raw[rva:rva + 16] != data:
                raise ValueError(f"{region} fingerprint mismatch for {name}")
            entries[name] = (rva, data)
            addresses.add(rva)
    groups["menuTap"][:0] = ["componentGameObject", "transformParent"]
    groups["mapResin"].insert(0, "componentGameObject")
    if set(entries) != {name for names in groups.values() for name in names}:
        raise ValueError("Pin groups and profile entries disagree")
    members = ["packageName", "version", "buildId", "layout", "classes", *profile["slots"], *entries,
               *(name + "Pins" for name in groups)]
    if len(members) != len(set(members)):
        raise ValueError(f"Duplicate generated Profile member for {region}")
    for name in [*entries, *groups, *profile["slots"], *profile["layout"], *profile["classes"], *profile["classes"].values()]:
        if not re.fullmatch("[a-zA-Z][a-zA-Z0-9_]*", name):
            raise ValueError(f"Invalid identifier: {name}")
    for value in [*profile["layout"].values(), *profile["slots"].values()]:
        if not re.fullmatch("0x[0-9a-f]{1,8}", value) or int(value, 16) == 0:
            raise ValueError(f"Invalid offset: {value}")
    print(f'{region} {profile["version"]}: {len(entries)} fingerprints' + (" verified against ELF" if library else ""))
    return profile, entries, groups


def byte_array(data):
    return "{" + ",".join(f"0x{b:02x}" for b in data) + "}"


def render(configs):
    schema, functions, groups = configs["cn"]
    lines = ["// Generated by tools/generate_profile.py from profiles/*.json. Do not edit.",
             "#pragma once", "#include <cstdint>", "#include <cstring>", "namespace profile {",
             "struct Pin { uintptr_t rva; unsigned char bytes[16]; };"]
    for key, typ in [("layout", "uintptr_t"), ("classes", "const char*")]:
        lines.append("struct " + key.title() + " {")
        lines.extend(f"    {typ} {name};" for name in schema[key])
        lines.append("};")
    lines.extend(["struct Profile {", "    const char *packageName, *version;",
                  "    unsigned char buildId[20];", "    Layout layout;", "    Classes classes;"])
    lines.extend(f"    uintptr_t {name};" for name in [*schema["slots"], *functions])
    lines.extend(f"    Pin {name}Pins[{len(names)}];" for name, names in groups.items())
    lines.append("};")
    for region, (config, entries, pins) in configs.items():
        if (pins != groups or entries.keys() != functions.keys() or
                any(config[key].keys() != schema[key].keys() for key in ["layout", "classes", "slots"])):
            raise ValueError(f"Incompatible profile schema for {region}")
        lines.extend([f"inline constexpr Profile {region}={{",
                      f'    "{config["package"]}", "{config["version"]}",',
                      "    " + byte_array(bytes.fromhex(config["buildId"])) + ","])
        for key in ("layout", "classes", "slots"):
            if key != "slots":
                lines.append("    {")
            for name in schema[key]:
                value = config[key][name]
                if key == "classes":
                    value = json.dumps(value)
                lines.append(f"        {value}, // {name}")
            if key != "slots":
                lines.append("    },")
        lines.extend(f"    {entries[name][0]:#x}, // {name}" for name in functions)
        for group, names in groups.items():
            lines.append("    { // " + group)
            for name in names:
                rva, data = entries[name]
                lines.append("        {%#x,%s}, // %s" % (rva, byte_array(data), name))
            lines.append("    },")
        lines.append("};")
    lines.append("inline const Profile* forPackage(const char* name){")
    for region in configs:
        lines.append(f"    if(name&&!std::strcmp(name,{region}.packageName))return &{region};")
    lines.extend(["    return nullptr;", "}", "inline const Profile* active=&cn;", "}",
                  "inline const auto& offsets(){return profile::active->layout;}",
                  "inline const auto& gameClasses(){return profile::active->classes;}", ""])
    return "\n".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--edition", choices=("public", "internal"), default="public")
    parser.add_argument("--check", action="store_true", help="Fail if the checked-in header is stale")
    for key in PROFILES:
        parser.add_argument("--" + key, type=Path, help="Check fingerprints against this libyuanshen.so")
    args = parser.parse_args()
    internal = args.edition == "internal"
    expected = render({key: load(key, None if internal else getattr(args, key)) for key in PROFILES})
    if not HEADER.is_file() or HEADER.read_text(encoding="utf8") != expected:
        if args.check:
            raise SystemExit("Stale or missing profile.hpp. Run python tools/generate_profile.py")
        HEADER.write_text(expected, encoding="utf8", newline="\n")
    if internal:
        # Only the public header is checked in. Materialize the merged build input even with --check.
        merged = render({key: load(key, getattr(args, key), internal=True) for key in PROFILES})
        INTERNAL_HEADER.parent.mkdir(parents=True, exist_ok=True)
        INTERNAL_HEADER.write_text(merged, encoding="utf8", newline="\n")
