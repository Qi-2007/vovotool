"""Select sources explicitly. Private files are never discovered by a public build."""
from pathlib import Path


class Edition:
    def __init__(self, root: Path, name: str):
        if name not in ("public", "internal"):
            raise ValueError(f"Unknown edition: {name}")
        self.src = root / "app/src"
        self.internal = name == "internal"
        self.suffix = "-internal" if self.internal else ""
        self.build = root / "build" / "internal" if self.internal else root / "build"
        self.private = self.src / "internal"
        if self.internal:
            for rel in ("java/com/qi/vovotool/InternalFeatures.java", "cpp/internal.hpp", "cpp/internal_jni.hpp"):
                if not (self.private / rel).is_file():
                    raise SystemExit(f"Missing internal source: {self.private / rel}")

    def native_flags(self):
        if not self.internal:
            return []
        return ["-DVOVOTOOL_INTERNAL=1", "-I", self.private / "cpp"]

    def java_sources(self):
        sources = sorted((self.src / "main/java").rglob("*.java"))
        call = ""
        if self.internal:
            sources.extend(sorted((self.private / "java").rglob("*.java")))
            call = "InternalFeatures.register(registry);"
        entry = self.build / "generated/EditionFeatures.java"
        entry.parent.mkdir(parents=True, exist_ok=True)
        entry.write_text(
            "package com.qi.vovotool;\n"
            "final class EditionFeatures {\n"
            f"    static void register(FeatureRegistry registry) {{ {call} }}\n"
            "}\n", encoding="utf-8")
        return sources + [entry]
