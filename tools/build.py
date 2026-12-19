"""Build and verify an ARM64 APK with the Windows or Linux toolchain."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET
import zipfile

from edition import Edition

ROOT = Path(__file__).resolve().parents[1]
MAIN = ROOT / "app/src/main"


def toolchain(linux, system_sdk):
    """Return JDK bin, Android build tools, platform jar, Xposed API and LLVM bin."""
    api = ROOT / "app/libs/api-82.jar"
    if system_sdk:
        sdk = Path(os.environ["ANDROID_HOME"])
        jdk = Path(os.environ["JAVA_HOME"]) / "bin"
        tools = sdk / "build-tools/35.0.0"
        platform = sdk / "platforms/android-35/android.jar"
        ndk = sdk / "ndk/27.2.12479018"
    elif linux:
        tc = Path(os.environ.get("VOVOTOOL_TC", Path.home() / "work/toolchain-linux")).resolve()
        jdk = Path(shutil.which("java") or sys.exit("Missing java")).resolve().parent
        tools = tc / "android-15"
        platform = tc / "android-35/android.jar"
        ndk = tc / "android-ndk-r27c"
        api = tc / "api-82.jar"
    else:
        tc = ROOT.parent / "toolchain"
        jdk = next((tc / "jdk-21").glob("*/bin/java.exe")).parent
        tools = tc / "build-tools-35/android-15"
        platform = tc / "platform-35/android-35/android.jar"
        ndk = tc / "ndk-27/android-ndk-r27c"
    host = "linux-x86_64" if linux else "windows-x86_64"
    return jdk, tools, platform, api, ndk / "toolchains/llvm/prebuilt" / host / "bin"


def clean_directory(build, name):
    path = build / name
    if path.resolve().parent != build.resolve() or path.is_symlink():
        raise RuntimeError(f"Refusing to clean {path}")
    if path.exists():
        shutil.rmtree(path)
    path.mkdir()
    return path


def compile_native(run, edition, llvm, exe):
    native = edition.build / "lib/arm64-v8a"
    native.mkdir(parents=True, exist_ok=True)
    module = native / "libgipc.so"
    proxy = native / "libtouchpad_proxy.so"
    common = [llvm / f"clang++{exe}", "--target=aarch64-linux-android26", "-std=c++17", "-O2",
              "-Wall", "-Wextra", "-fvisibility=hidden", "-static-libstdc++", "-Wl,-z,max-page-size=16384"]
    run(*common, *edition.native_flags(), "-fPIC", "-shared", MAIN / "cpp/module.cpp",
        "-llog", "-ldl", "-o", module)
    run(*common, "-fPIE", "-pie", MAIN / "cpp/touchpad_proxy.cpp", "-o", proxy)
    run(llvm / f"llvm-strip{exe}", "--strip-unneeded", module, proxy)
    return module, proxy


def compile_java(run, edition, jdk, tools, platform, api, exe, package):
    build = edition.build
    classes = clean_directory(build, "classes")
    args = build / "javac-args.txt"
    args.write_text("\n".join(f'"{p.as_posix()}"' for p in edition.java_sources()), encoding="utf8")
    run(jdk / f"javac{exe}", "-encoding", "UTF-8", "-source", "8", "-target", "8", "-Xlint:-options",
        "-bootclasspath", f"{platform}{os.pathsep}{tools / 'core-lambda-stubs.jar'}",
        "-classpath", api, "-d", classes, "@" + str(args))
    jar = build / "classes.jar"
    with zipfile.ZipFile(jar, "w") as z:
        for path in classes.rglob("*.class"):
            z.write(path, path.relative_to(classes).as_posix())
        namespace = package.replace(".", "/") + "/"
        if namespace + "MainActivity.class" not in z.namelist() or not all(
                name.startswith(namespace) for name in z.namelist()):
            raise RuntimeError("Unexpected Java classes or missing MainActivity")
    dex = clean_directory(build, "dex")
    run(jdk / f"java{exe}", "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8",
        "--min-api", "26", "--lib", platform, "--classpath", api, "--output", dex, jar)
    return dex


def sign_apk(run, jdk, tools, exe, aligned, apk):
    key = ROOT / "signing/debug.keystore"
    key.parent.mkdir(exist_ok=True)
    if not key.exists():
        run(jdk / f"keytool{exe}", "-genkeypair", "-keystore", key, "-storepass", "android",
            "-keypass", "android", "-alias", "androiddebugkey", "-keyalg", "RSA", "-keysize", "2048",
            "-validity", "3650", "-dname", "CN=vovotool Development")
    signer = [jdk / f"java{exe}", "-jar", tools / "lib/apksigner.jar"]
    run(*signer, "sign", "--ks", key, "--ks-pass", "pass:android", "--key-pass", "pass:android",
        "--out", apk, aligned)
    run(*signer, "verify", "--verbose", apk)


def main(linux=sys.platform.startswith("linux")):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--edition", choices=("public", "internal"), default="public")
    parser.add_argument("--system-sdk", action="store_true", help="Use JAVA_HOME and ANDROID_HOME")
    if linux:
        parser.add_argument("--skip-native", action="store_true", help="Build Java and resources only")
    options = parser.parse_args()
    edition = Edition(ROOT, options.edition)
    build = edition.build
    build.mkdir(parents=True, exist_ok=True)
    jdk, tools, platform, api, llvm = toolchain(linux, options.system_sdk)
    exe = "" if linux else ".exe"
    env = dict(os.environ, JAVA_HOME=str(jdk.parent), PATH=str(jdk) + os.pathsep + os.environ["PATH"],
               JAVA_TOOL_OPTIONS="-Dfile.encoding=UTF-8 -Duser.language=en -Duser.country=US")

    def run(*args):
        print("Running", Path(args[0]).name, flush=True)
        subprocess.run([str(a) for a in args], check=True, env=env, cwd=ROOT)

    manifest = MAIN / "AndroidManifest.xml"
    attributes = ET.parse(manifest).getroot().attrib
    package = attributes["package"]
    version = attributes["{http://schemas.android.com/apk/res/android}versionName"]
    run(sys.executable, ROOT / "tools/generate_profile.py", "--check")
    libs = () if linux and options.skip_native else compile_native(run, edition, llvm, exe)
    resources = build / "resources.zip"
    unsigned = build / "unsigned.apk"
    aapt = tools / f"aapt2{exe}"
    run(aapt, "compile", "--dir", MAIN / "res", "-o", resources)
    run(aapt, "link", "-o", unsigned, "-I", platform, "--manifest", manifest, resources)
    dex = compile_java(run, edition, jdk, tools, platform, api, exe, package)
    with zipfile.ZipFile(unsigned, "a") as z:
        for path in dex.glob("*.dex"):
            z.write(path, path.name)
        for path in (MAIN / "assets").rglob("*"):
            if path.is_file():
                z.write(path, path.relative_to(MAIN).as_posix())
        for path in libs:
            z.write(path, "lib/arm64-v8a/" + path.name, compress_type=zipfile.ZIP_STORED)
    aligned = build / "aligned.apk"
    run(tools / f"zipalign{exe}", "-f", "-P", "16", "4", unsigned, aligned)
    suffix = "-linuxbuild" if linux else ""
    apk = ROOT / "dist" / f"vovotool-{version}{edition.suffix}-arm64{suffix}.apk"
    apk.parent.mkdir(exist_ok=True)
    sign_apk(run, jdk, tools, exe, aligned, apk)
    with zipfile.ZipFile(apk) as z:
        if z.read("assets/xposed_init").decode().strip() != package + ".XposedEntry":
            raise RuntimeError("Invalid Xposed entry")
        if z.read("assets/native_init").strip() != b"libgipc.so":
            raise RuntimeError("Invalid native entry")
        expected = {"lib/arm64-v8a/" + path.name for path in libs}
        if {n for n in z.namelist() if n.endswith(".so")} != expected or any(
                not z.getinfo(n).file_size for n in expected):
            raise RuntimeError("Unexpected or missing native libraries")
    with apk.open("rb") as stream:
        result = {"apk": str(apk), "bytes": apk.stat().st_size,
                  "sha256": hashlib.file_digest(stream, "sha256").hexdigest()}
    if linux:
        result["native"] = "included" if libs else "skipped"
    print(json.dumps(result, indent=2), flush=True)


if __name__ == "__main__":
    main()
