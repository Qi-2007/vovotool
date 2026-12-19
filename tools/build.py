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

from edition import Edition, LIBXPOSED_VERSION, XPOSED_API, XPOSED_RUNTIME

ROOT = Path(__file__).resolve().parents[1]
MAIN = ROOT / "app/src/main"
ANDROID = "{http://schemas.android.com/apk/res/android}"
XPOSED_RES = "META-INF/xposed/"


def toolchain(linux, system_sdk):
    """Return JDK bin, Android build tools, platform, compile-only API, runtime jars and LLVM bin."""
    api = XPOSED_API.require(ROOT)
    runtime = tuple(artifact.require(ROOT) for artifact in XPOSED_RUNTIME)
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
    else:
        tc = ROOT.parent / "toolchain"
        jdk = next((tc / "jdk-21").glob("*/bin/java.exe")).parent
        tools = tc / "build-tools-35/android-15"
        platform = tc / "platform-35/android-35/android.jar"
        ndk = tc / "ndk-27/android-ndk-r27c"
    host = "linux-x86_64" if linux else "windows-x86_64"
    return jdk, tools, platform, api, runtime, ndk / "toolchains/llvm/prebuilt" / host / "bin"


def module_resources(edition):
    """Check the service provider and module metadata before packaging."""
    path = MAIN / "AndroidManifest.xml"
    manifest = ET.parse(path)
    package = manifest.getroot().attrib["package"]
    version = manifest.getroot().attrib[ANDROID + "versionName"]
    app = manifest.find("application")
    if app.get(ANDROID + "name") not in (".VovoApplication", package + ".VovoApplication"):
        raise RuntimeError("Missing application entry for libxposed service registration")
    if any(node.get(ANDROID + "name", "").startswith("xposed") for node in app.findall("meta-data")):
        raise RuntimeError("The manifest must not declare legacy Xposed metadata")
    providers = [node for node in app.findall("provider")
                 if node.get(ANDROID + "name") == "io.github.libxposed.service.XposedProvider"]
    if (len(providers) != 1 or providers[0].get(ANDROID + "authorities") != package + ".XposedService"
            or providers[0].get(ANDROID + "exported") != "true"):
        raise RuntimeError("Missing or invalid libxposed service provider")

    folder = edition.src / "modern/resources" / XPOSED_RES
    names = ("java_init.list", "native_init.list", "module.prop", "scope.list")
    files = {name: (folder / name).read_text(encoding="utf8").strip() for name in names}
    if files["java_init.list"] != package + ".XposedEntry" or files["native_init.list"] != "libgipc.so":
        raise RuntimeError("Invalid Java or native Xposed entry")
    scope = files["scope.list"].splitlines()
    packages = {node.attrib[ANDROID + "name"] for node in manifest.findall("queries/package")}
    if not scope or len(scope) != len(set(scope)) or not set(scope) <= packages:
        raise RuntimeError("Empty, duplicate or unknown Xposed scope")

    props = dict(line.split("=", 1) for line in files["module.prop"].splitlines())
    if (props.get("targetApiVersion") != LIBXPOSED_VERSION.split(".")[0]
            or props.get("minApiVersion") != "101"):
        raise RuntimeError("Unexpected libxposed API range")
    entries = {XPOSED_RES + name: (value + "\n").encode() for name, value in files.items()}
    return package, version, path, entries


def verify_module_entries(archive, expected):
    entries = [name for name in archive.namelist()
               if name.startswith(XPOSED_RES) or name in ("assets/xposed_init", "assets/native_init")]
    if sorted(entries) != sorted(expected) or any(archive.read(k) != v for k, v in expected.items()):
        raise RuntimeError("Missing, duplicate or mixed Xposed metadata")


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


def compile_java(run, edition, jdk, tools, platform, api, runtime, exe, package):
    build = edition.build
    classes = clean_directory(build, "classes")
    args = build / "javac-args.txt"
    resources = build / "generated" / package.replace(".", "/") / "R.java"
    sources = [*edition.java_sources(), resources]
    args.write_text("\n".join(f'"{p.as_posix()}"' for p in sources), encoding="utf8")
    run(jdk / f"javac{exe}", "-encoding", "UTF-8", "-source", "8", "-target", "8", "-Xlint:-options",
        "-bootclasspath", f"{platform}{os.pathsep}{tools / 'core-lambda-stubs.jar'}",
        "-classpath", os.pathsep.join(map(str, (api, *runtime))), "-d", classes, "@" + str(args))
    jar = build / "classes.jar"
    with zipfile.ZipFile(jar, "w") as z:
        for path in classes.rglob("*.class"):
            z.write(path, path.relative_to(classes).as_posix())
        namespace = package.replace(".", "/") + "/"
        required = {namespace + name + ".class" for name in ("MainActivity", "VovoApplication", "XposedEntry")}
        if not required <= set(z.namelist()) or not all(name.startswith(namespace) for name in z.namelist()):
            raise RuntimeError("Unexpected Java classes or missing application or module entry")
    dex = clean_directory(build, "dex")
    run(jdk / f"java{exe}", "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8",
        "--min-api", "26", "--lib", platform, "--classpath", api, "--output", dex, jar, *runtime)
    return dex


def sign_apk(run, jdk, tools, exe, aligned, apk, keystore=None):
    key = keystore or ROOT / "signing/debug.keystore"
    if keystore is not None and not key.is_file():
        raise SystemExit(f"Signing key does not exist: {key}")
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
    parser.add_argument("--keystore", type=Path, help="Use an existing project signing key without copying it")
    parser.add_argument("--system-sdk", action="store_true", help="Use JAVA_HOME and ANDROID_HOME")
    if linux:
        parser.add_argument("--skip-native", action="store_true", help="Build Java and resources only")
    options = parser.parse_args()
    edition = Edition(ROOT, options.edition)
    build = edition.build
    build.mkdir(parents=True, exist_ok=True)
    jdk, tools, platform, api, runtime, llvm = toolchain(linux, options.system_sdk)
    exe = "" if linux else ".exe"
    env = dict(os.environ, JAVA_HOME=str(jdk.parent), PATH=str(jdk) + os.pathsep + os.environ["PATH"],
               JAVA_TOOL_OPTIONS="-Dfile.encoding=UTF-8 -Duser.language=en -Duser.country=US")

    def run(*args):
        print("Running", Path(args[0]).name, flush=True)
        subprocess.run([str(a) for a in args], check=True, env=env, cwd=ROOT)

    aapt = tools / f"aapt2{exe}"
    package, version, manifest, entries = module_resources(edition)
    run(sys.executable, ROOT / "tools/generate_profile.py", "--check", "--edition", options.edition)
    libs = () if linux and options.skip_native else compile_native(run, edition, llvm, exe)
    resources = build / "resources.zip"
    unsigned = build / "unsigned.apk"
    run(aapt, "compile", "--dir", MAIN / "res", "-o", resources)
    run(aapt, "link", "-o", unsigned, "-I", platform, "--manifest", manifest,
        "--java", build / "generated", resources)
    dex = compile_java(run, edition, jdk, tools, platform, api, runtime, exe, package)
    with zipfile.ZipFile(unsigned, "a") as z:
        for path in dex.glob("*.dex"):
            z.write(path, path.name)
        for path in (MAIN / "assets").rglob("*"):
            if path.is_file():
                z.write(path, path.relative_to(MAIN).as_posix())
        for name, data in entries.items():
            z.writestr(name, data)
        for path in libs:
            z.write(path, "lib/arm64-v8a/" + path.name, compress_type=zipfile.ZIP_STORED)
    aligned = build / "aligned.apk"
    run(tools / f"zipalign{exe}", "-f", "-P", "16", "4", unsigned, aligned)
    suffix = "-linuxbuild" if linux else ""
    apk = ROOT / "dist" / f"vovotool-{version}{edition.suffix}-arm64{suffix}.apk"
    apk.parent.mkdir(exist_ok=True)
    sign_apk(run, jdk, tools, exe, aligned, apk, options.keystore.resolve() if options.keystore else None)
    with zipfile.ZipFile(apk) as z:
        verify_module_entries(z, entries)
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
