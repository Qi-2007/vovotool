"""Run registry integration tests after a matching Windows build. No APK installation."""
from pathlib import Path
import argparse
import os
import subprocess
import uuid
import zipfile

from build import toolchain
from edition import Edition


def run(*args):
    subprocess.run(args, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-s", "--serial")
    parser.add_argument("--edition", choices=("public", "internal"), default="public")
    options = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    jdk, tools, sdk, api, runtime, _ = toolchain(linux=False, system_sdk=False)
    edition = Edition(root, options.edition)
    build = edition.build
    out = build / "tests/registry"
    out.mkdir(parents=True, exist_ok=True)
    app = build / "classes.jar"
    if not app.exists():
        parser.error(f"Run python tools/build.py --edition {options.edition} first")
    host = build / "tests/modern"
    host.mkdir(parents=True, exist_ok=True)
    cp = os.pathsep.join(map(str, [app, sdk, api, *runtime]))
    run(jdk / "javac.exe", "-encoding", "UTF-8", "--release", "8", "-Xlint:-options",
        "-classpath", cp, "-d", host, root / "tests/modern/ModernEntryTest.java")
    run(jdk / "java.exe", "-ea", "-cp", str(host) + os.pathsep + cp,
        "com.qi.vovotool.ModernEntryTest")
    tests = [root / "tests/android/FeatureRegistryTest.java"]
    if edition.internal:
        tests.extend(sorted((root / "tests/internal/android").glob("*Test.java")))
    run(jdk / "javac.exe", "-encoding", "UTF-8", "--release", "8", "-Xlint:-options", "-classpath",
        cp, "-d", out, *tests)
    test_jar = out / "test.jar"
    with zipfile.ZipFile(test_jar, "w") as jar:
        for test in tests:
            for cls in out.rglob(test.stem + "*.class"):
                jar.write(cls, cls.relative_to(out).as_posix())
    dex = out / "registry.jar"
    run(jdk / "java.exe", "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8",
        "--min-api", "26", "--lib", sdk, "--classpath", api,
        "--output", dex, app, test_jar, *runtime)
    adb = ["adb"] + (["-s", options.serial] if options.serial else [])
    remote = "/data/local/tmp/vovotool-registry-" + uuid.uuid4().hex + ".jar"
    try:
        run(*adb, "push", "-q", dex, remote)
        run(*adb, "shell", "chmod", "444", remote)
        for test in tests:
            run(*adb, "shell", "CLASSPATH=" + remote, "app_process", "/system/bin",
                "com.qi.vovotool." + test.stem, options.edition)
    finally:
        run(*adb, "shell", "rm", "-f", remote)


if __name__ == "__main__":
    main()
