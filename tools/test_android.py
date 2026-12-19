"""Build and run isolated native tests on an ADB device plus JVM tests on the host."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import subprocess
import sys
import uuid

from edition import Edition

ROOT = Path(__file__).resolve().parents[1]
TC = ROOT.parent / "toolchain"
CPP = ROOT / "app/src/main/cpp"
JAVA = ROOT / "app/src/main/java/com/qi/vovotool"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def compile_test(src, edition):
    clang = next(TC.glob("ndk-27/*/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe"))
    binary = edition.build / "tests" / src.stem
    run(clang, "--target=aarch64-linux-android26", "-std=c++17", "-O1", "-static-libstdc++",
        "-I", CPP, *edition.native_flags(), src, "-llog", "-ldl", "-o", binary)
    return binary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-s", "--serial", help="ADB device serial")
    parser.add_argument("--edition", choices=("public", "internal"), default="public")
    args = parser.parse_args()
    adb = ["adb"] + (["-s", args.serial] if args.serial else [])
    edition = Edition(ROOT, args.edition)
    run(sys.executable, ROOT / "tools/generate_profile.py", "--check", "--edition", args.edition)
    out = edition.build / "tests"
    out.mkdir(exist_ok=True, parents=True)
    jdk = next(TC.glob("jdk-21/*/bin/javac.exe")).parent
    sources = sorted((ROOT / "tests").glob("*Test.java"))
    run(jdk / "javac.exe", "-encoding", "UTF-8", "-d", out, *sources,
        *(JAVA / src.name.replace("Test.java", ".java") for src in sources))
    for src in sources:
        run(jdk / "java.exe", "-ea", "-cp", out, "com.qi.vovotool." + src.stem)

    native = sorted((ROOT / "tests").glob("*_test.cpp"))
    if edition.internal:
        native.extend(sorted((ROOT / "tests/internal").glob("*_test.cpp")))
    with ThreadPoolExecutor(max_workers=4) as pool:
        binaries = list(pool.map(lambda src: compile_test(src, edition), native))
    remote = "/data/local/tmp/vovotool-" + uuid.uuid4().hex
    run(*adb, "shell", "mkdir", remote)
    try:
        for binary in binaries:
            dest = remote + "/" + binary.name
            run(*adb, "push", "-q", binary, dest)
            run(*adb, "shell", "chmod", "700", dest)
            run(*adb, "shell", dest)
            if binary.name == "map_mouse_test":
                run(*adb, "shell", dest, "global")
    finally:
        run(*adb, "shell", "rm", "-f", *(remote + "/" + b.name for b in binaries))
        run(*adb, "shell", "rmdir", remote)
    print(f"PASS: {len(sources)} Java and {len(binaries)} Android ARM64 tests")


if __name__ == "__main__":
    main()
