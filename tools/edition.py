"""Public/internal source sets and pinned libxposed dependencies."""
from dataclasses import dataclass
import hashlib
from pathlib import Path


LIBXPOSED_VERSION = "102.0.0"


@dataclass(frozen=True)
class XposedArtifact:
    name: str
    aar_sha256: str
    jar_sha256: str

    def jar(self, root):
        suffix = "" if self.name == "api" else "-" + self.name
        return root / "app/libs" / f"libxposed{suffix}-{LIBXPOSED_VERSION}.jar"

    def valid_jar(self, path):
        if not path.is_file():
            return False
        with path.open("rb") as stream:
            return hashlib.file_digest(stream, "sha256").hexdigest() == self.jar_sha256

    def require(self, root):
        path = self.jar(root)
        if not self.valid_jar(path):
            raise SystemExit(f"Missing or invalid {path}. Run python tools/setup_toolchain.py --xposed-only")
        return path


# Only the framework supplies the module API. The app needs both service AARs at runtime.
XPOSED_API = XposedArtifact(
    "api", "423484a6e1807e7a423c4b88fcd8176d104318259d91791877fed88fe91479d0",
    "a515dd7a53cd7a47c05e101dff77d61acb3091a97b20a885b9ea3494412db985")
XPOSED_RUNTIME = (
    XposedArtifact(
        "service", "a665e4af4638924047f5d5cb610553e15bc2c0ea2ce64a27afb6dee257ff014c",
        "b07bc86b9da1e9adc4fd967d5f27a37f1907e8234594a20e6928c78981f0f37f"),
    XposedArtifact(
        "interface", "4e0b76d6050be1d3dc0d35525180ad7d9b60a47fd8d8fe1d18c2bdc840be9ddb",
        "08711eceb0ffb64cbade3536fa7bb48a5fe3420dfdb1e3edde12cea006ae207f"),
)


class Edition:
    def __init__(self, root: Path, name: str):
        if name not in ("public", "internal"):
            raise ValueError(f"Unknown edition: {name}")
        self.src = root / "app/src"
        self.internal = name == "internal"
        self.suffix = "-internal" if self.internal else ""
        self.build = root / "build"
        self.private = self.src / "internal"
        if self.internal:
            self.build /= "internal"
            for rel in ("java/com/qi/vovotool/InternalFeatures.java", "cpp/internal.hpp", "cpp/internal_jni.hpp"):
                if not (self.private / rel).is_file():
                    raise SystemExit(f"Missing internal source: {self.private / rel}")

    def native_flags(self):
        if not self.internal:
            return []
        return ["-DVOVOTOOL_INTERNAL=1", "-I", self.private / "cpp", "-I", self.build / "generated"]

    def java_sources(self):
        sources = sorted((self.src / "main/java").rglob("*.java"))
        sources.extend(sorted((self.src / "modern/java").rglob("*.java")))
        call = ""
        if self.internal:
            sources.extend(sorted((self.private / "java").rglob("*.java")))
            call = "InternalFeatures.register(registry);"
        entries = [p for p in sources if p.name == "XposedEntry.java"]
        if len(entries) != 1 or not entries[0].is_relative_to(self.src / "modern/java"):
            raise RuntimeError("Expected a single XposedEntry.java in app/src/modern/java")
        entry = self.build / "generated/EditionFeatures.java"
        entry.parent.mkdir(parents=True, exist_ok=True)
        entry.write_text(
            "package com.qi.vovotool;\n"
            "final class EditionFeatures {\n"
            f"    static void register(FeatureRegistry registry) {{ {call} }}\n"
            "}\n", encoding="utf-8")
        return sources + [entry]
