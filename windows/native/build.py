"""Build the independent x64 Windows TSF test package."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

SOURCE = Path(__file__).resolve().parent
REPO = SOURCE.parents[1]
sys.path.insert(0, str(REPO / "tools"))
from package_release import assemble, read_version

def compiler():
    locator = (
        Path(os.environ["ProgramFiles(x86)"])
        / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    )
    location = subprocess.check_output([
        str(locator), "-latest", "-products", "*", "-requires",
        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
        "-property", "installationPath",
    ], text=True).strip()
    setup = Path(location) / "VC/Auxiliary/Build/vcvars64.bat"
    if not setup.is_file():
        raise FileNotFoundError("Visual Studio x64 C++ tools")
    return setup

def compile_native(work):
    for name in ("protocol.h", "mode_indicator.h", "engine.cpp", "tip.cpp", "setup.cpp", "icons.rc", "brand.ico", "chinese.ico", "english.ico"):
        shutil.copy2(SOURCE / name, work)
    env = {**os.environ, "CANGJIE_VCVARS": str(compiler())}
    common = "cl /nologo /std:c++20 /utf-8 /MT /EHsc /O2 /W4 /wd4191 /DUNICODE /D_UNICODE /DNOMINMAX"
    script = work / "compile-native.cmd"
    script.write_text("\n".join([
        '@echo off',
        'call "%CANGJIE_VCVARS%" >nul',
        'if errorlevel 1 exit /b 1',
        common + ' engine.cpp /Fe:CangjiePlusEngine.exe /link /SUBSYSTEM:WINDOWS /ENTRY:wmainCRTStartup shell32.lib ole32.lib advapi32.lib',
        'if errorlevel 1 exit /b 1',
        'rc /nologo /fo icons.res icons.rc',
        'if errorlevel 1 exit /b 1',
        common + ' /LD tip.cpp icons.res /Fe:CangjiePlusTip.dll /link ole32.lib oleaut32.lib uuid.lib user32.lib gdi32.lib comctl32.lib d2d1.lib dwrite.lib dwmapi.lib advapi32.lib /EXPORT:DllGetClassObject /EXPORT:DllCanUnloadNow',
        'if errorlevel 1 exit /b 1',
        common + ' setup.cpp /Fe:CangjiePlusSetup.exe /link ole32.lib uuid.lib advapi32.lib',
        'if errorlevel 1 exit /b 1',
    ]) + "\n", encoding="ascii")
    subprocess.run(["cmd.exe", "/d", "/c", script.name], cwd=work, env=env, check=True)

def package(work, dll):
    bundle = work / "package"
    payload = bundle / "payload"
    assembled = work / "scheme"
    assemble("windows", assembled, read_version("windows"))
    shutil.copytree(assembled / "Rime", payload / "Rime")
    shutil.copytree(assembled / "third_party", bundle / "third_party")
    shutil.copy2(dll, payload / "rime.dll")
    license_path = dll.with_name("LICENSE.txt")
    if license_path.is_file():
        shutil.copy2(license_path, bundle / "third_party" / "Rime_runtime_distribution_LICENSE.txt")
    for name in ("CangjiePlusEngine.exe", "CangjiePlusTip.dll", "CangjiePlusSetup.exe"):
        shutil.copy2(work / name, payload)
    # Write install.ps1 with a single UTF-8 BOM so Windows PowerShell 5.1 reads Traditional Chinese cleanly.
    (payload / "install.ps1").write_text(
        (SOURCE / "install.ps1").read_text(encoding="utf-8-sig"),
        encoding="utf-8-sig",
    )
    shutil.copy2(SOURCE / "README.md", bundle)
    for name in ("Install.cmd", "Remove.cmd", "Settings.cmd"):
        text = (SOURCE / name).read_text(encoding="utf-8").replace("\r\n", "\n").replace("\n", "\r\n")
        (bundle / name).write_bytes(text.encode("utf-8"))

    content = sorted(path for path in bundle.rglob("*") if path.is_file())
    manifest = {
        path.relative_to(bundle).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
        for path in content
    }
    (bundle / "SHA256SUMS.txt").write_text(
        "".join(f"{digest}  {name}\n" for name, digest in manifest.items()), encoding="utf-8"
    )
    return bundle, manifest

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rime-dll", type=Path, required=True)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="cangjie-native-") as temp:
        working = Path(temp)
        compile_native(working)
        bundle, manifest = package(working, args.rime_dll.resolve(strict=True))
        if args.self_test:
            engine = bundle / "payload/CangjiePlusEngine.exe"
            subprocess.run([str(engine), "--self-test"], check=True)
            test_env = {
                **os.environ,
                "CANGJIE_TEST_PIPE": rf"\\.\pipe\CangjiePlus-BuildTest-{os.getpid()}",
                "CANGJIE_TEST_USER_DIR": str(working / "ipc-test-rime"),
            }
            host = subprocess.Popen(
                [str(engine)], env=test_env, creationflags=subprocess.CREATE_NO_WINDOW
            )
            try:
                import time
                for _ in range(50):
                    check = subprocess.run([str(engine), "--check-pipe"], env=test_env,
                                           capture_output=True, timeout=10)
                    if check.returncode == 0:
                        print(check.stdout.decode().strip())
                        break
                    if host.poll() is not None:
                        raise RuntimeError("The engine stopped before the pipe check")
                    time.sleep(0.1)
                else:
                    raise RuntimeError(check.stderr.decode(errors="replace"))
            finally:
                host.terminate()
                host.wait(timeout=10)
        output = REPO / "dist" / "CangjiePlus_Windows_v1.1.1_x64.zip"
        output.parent.mkdir(exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=output.parent, suffix=".tmp", delete=False) as temp_zip:
            pending = Path(temp_zip.name)
        try:
            with zipfile.ZipFile(pending, "w", zipfile.ZIP_DEFLATED) as archive:
                for path in sorted(bundle.rglob("*")):
                    if path.is_file():
                        archive.write(path, path.relative_to(bundle).as_posix())
            with zipfile.ZipFile(pending) as archive:
                if archive.testzip() is not None or any(
                    hashlib.sha256(archive.read(name)).hexdigest() != digest
                    for name, digest in manifest.items()
                ):
                    raise ValueError("Native test package checksum mismatch")
            pending.replace(output)
        finally:
            pending.unlink(missing_ok=True)
    print(output)

if __name__ == "__main__":
    main()
