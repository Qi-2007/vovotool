"""Run the registry integration test after a public Windows build. No APK installation."""
from pathlib import Path
import argparse
import os
import subprocess
import uuid
import zipfile

from build import toolchain
from edition import Edition, add_xposed_argument


def run(*args):
    subprocess.run(args, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-s", "--serial")
    add_xposed_argument(parser)
    options = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    jdk, tools, sdk, api, _ = toolchain(linux=False, system_sdk=False, xposed_api=options.xposed_api)
    build = Edition(root, "public", options.xposed_api).build
    out = build / "tests/registry"
    out.mkdir(parents=True, exist_ok=True)
    app = build / "classes.jar"
    if not app.exists():
        parser.error(f"Run python tools/build.py --xposed-api {options.xposed_api} first")
    if options.xposed_api == "modern":
        host = build / "tests/modern"
        host.mkdir(parents=True, exist_ok=True)
        cp = os.pathsep.join(map(str, [app, sdk, api]))
        run(jdk / "javac.exe", "-encoding", "UTF-8", "--release", "8", "-Xlint:-options",
            "-classpath", cp, "-d", host, root / "tests/modern/ModernEntryTest.java")
        run(jdk / "java.exe", "-ea", "-cp", str(host) + os.pathsep + cp,
            "com.qi.vovotool.ModernEntryTest")
    test = root / "tests/android/FeatureRegistryTest.java"
    run(jdk / "javac.exe", "-encoding", "UTF-8", "--release", "8", "-Xlint:-options", "-classpath",
        os.pathsep.join(map(str, [sdk, app])), "-d", out, test)
    test_jar = out / "test.jar"
    with zipfile.ZipFile(test_jar, "w") as jar:
        for cls in out.rglob("FeatureRegistryTest*.class"):
            jar.write(cls, cls.relative_to(out).as_posix())
    dex = out / "registry.jar"
    run(jdk / "java.exe", "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8",
        "--min-api", "26", "--lib", sdk, "--classpath", api,
        "--output", dex, app, test_jar)
    adb = ["adb"] + (["-s", options.serial] if options.serial else [])
    remote = "/data/local/tmp/vovotool-registry-" + uuid.uuid4().hex + ".jar"
    try:
        run(*adb, "push", "-q", dex, remote)
        run(*adb, "shell", "chmod", "444", remote)
        run(*adb, "shell", "CLASSPATH=" + remote, "app_process", "/system/bin",
            "com.qi.vovotool.FeatureRegistryTest")
    finally:
        run(*adb, "shell", "rm", "-f", remote)


if __name__ == "__main__":
    main()
