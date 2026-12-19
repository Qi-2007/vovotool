"""Select independent public/internal editions and modern/legacy Xposed source sets."""
import hashlib
from pathlib import Path


LIBXPOSED_VERSION = "102.0.0"
XPOSED_JARS = {
    "modern": f"libxposed-{LIBXPOSED_VERSION}.jar",
    "legacy": "api-82.jar",
}
XPOSED_SHA256 = {
    "modern": "a515dd7a53cd7a47c05e101dff77d61acb3091a97b20a885b9ea3494412db985",
    "legacy": "f48c635f1c7469fdec0e00ad2ea0b7a6b2f5b55065784a35b7ca3a84615e8e25",
}


def add_xposed_argument(parser):
    parser.add_argument("--xposed-api", choices=tuple(XPOSED_JARS), default="modern",
                        help="Use modern libxposed (default) or the legacy Xposed API")


def valid_xposed_jar(path, api):
    if not path.is_file():
        return False
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest() == XPOSED_SHA256[api]


class Edition:
    def __init__(self, root: Path, name: str, xposed_api="modern"):
        if name not in ("public", "internal"):
            raise ValueError(f"Unknown edition: {name}")
        if xposed_api not in XPOSED_JARS:
            raise ValueError(f"Unknown Xposed API: {xposed_api}")
        self.src = root / "app/src"
        self.xposed_api = xposed_api
        self.internal = name == "internal"
        self.suffix = "-internal" if self.internal else ""
        self.build = root / "build"
        if xposed_api == "legacy":
            self.build /= "legacy"
        self.private = self.src / "internal"
        if self.internal:
            self.build /= "internal"
            for rel in ("java/com/qi/vovotool/InternalFeatures.java", "cpp/internal.hpp", "cpp/internal_jni.hpp"):
                if not (self.private / rel).is_file():
                    raise SystemExit(f"Missing internal source: {self.private / rel}")

    def native_flags(self):
        if not self.internal:
            return []
        return ["-DVOVOTOOL_INTERNAL=1", "-I", self.private / "cpp"]

    def java_sources(self):
        sources = sorted((self.src / "main/java").rglob("*.java"))
        sources.extend(sorted((self.src / self.xposed_api / "java").rglob("*.java")))
        call = ""
        if self.internal:
            sources.extend(sorted((self.private / "java").rglob("*.java")))
            call = "InternalFeatures.register(registry);"
        entries = [p for p in sources if p.name == "XposedEntry.java"]
        if len(entries) != 1 or not entries[0].is_relative_to(self.src / self.xposed_api):
            raise RuntimeError(f"Expected a single XposedEntry.java in app/src/{self.xposed_api}/java")
        entry = self.build / "generated/EditionFeatures.java"
        entry.parent.mkdir(parents=True, exist_ok=True)
        entry.write_text(
            "package com.qi.vovotool;\n"
            "final class EditionFeatures {\n"
            f"    static void register(FeatureRegistry registry) {{ {call} }}\n"
            "}\n", encoding="utf-8")
        return sources + [entry]
