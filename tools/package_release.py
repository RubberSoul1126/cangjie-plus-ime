"""Build the current Windows or Android release from the platform source folders."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import tempfile
import zipfile


REPO = Path(__file__).resolve().parent.parent


def copy_contents(source, destination):
    if not source.is_dir():
        raise FileNotFoundError(source)
    for path in sorted(source.rglob("*")):
        if path.is_file():
            target = destination / path.relative_to(source)
            if target.exists():
                raise ValueError(f"Two source files target the same package path: {target}")
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)


def read_version(platform):
    if platform == "windows":
        filename = "cangjie.custom.yaml"
        pattern = r'^\s*"schema/version":\s*"([^"]+)"'
    else:
        filename = "cangjie.schema.yaml"
        pattern = r'^\s+version:\s*"([^"]+)"'
    source = REPO / platform / "rime" / filename
    match = re.search(pattern, source.read_text(encoding="utf-8"), re.MULTILINE)
    if not match:
        raise ValueError(f"Cannot read the scheme version from {source}")
    return match.group(1)


def assemble(platform, stage, version):
    release_version = version.replace("-test", "_Test")
    runtime = stage / "Rime" if platform == "windows" else stage / "external/data/rime"
    copy_contents(REPO / "shared", runtime)
    copy_contents(REPO / platform / "rime", runtime)
    if platform == "windows":
        copy_contents(REPO / "third_party/rime-predict-zh", stage / "third_party/rime-predict-zh")
        copy_contents(REPO / "third_party/weasel-data/data", runtime)
        for name in ("Weasel_DATA_SOURCE.txt", "Weasel_LICENSE.txt"):
            shutil.copy2(REPO / "third_party/weasel-data" / name, stage / "third_party" / name)
        source_dir = stage / "Source"
        source_dir.mkdir()
        for name in ("check_prediction.py", "cj_error_sound.c"):
            shutil.copy2(REPO / "tools" / name, source_dir / name)
        shutil.copy2(REPO / "docs/windows-install.txt", stage / "安裝與還原說明.txt")
        return f"Traditional_Cangjie3_13K_Windows_v{release_version}_Full.zip"

    if (runtime / "predict.db").is_file():
        (runtime / "predict-zht.db").unlink()
        copy_contents(REPO / "third_party/tw-predict", stage / "third_party/tw-predict")
    else:
        (runtime / "predict-zht.db").rename(runtime / "predict.db")
        copy_contents(REPO / "third_party/rime-predict-zh", stage / "third_party/rime-predict-zh")
    copy_contents(REPO / "android/fcitx", stage / "external")
    shared_prefs = REPO / "android/shared_prefs"
    if shared_prefs.is_dir():
        copy_contents(shared_prefs, stage / "shared_prefs")
    metadata = json.loads((REPO / "android/metadata.json").read_text(encoding="utf-8"))
    if f"v{version} " not in metadata["versionName"]:
        raise ValueError("Android metadata and scheme versions differ")
    shutil.copy2(REPO / "android/metadata.json", stage / "metadata.json")
    shutil.copy2(REPO / "docs/android-install.txt", stage / "安裝說明.txt")
    return f"Traditional_Cangjie3_13K_Android_v{release_version}_Import.zip"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--platform", choices=("windows", "android"), required=True)
    args = parser.parse_args()
    version = read_version(args.platform)
    output_dir = REPO / "dist"
    output_dir.mkdir(exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="rime-package-") as temporary_dir:
        stage = Path(temporary_dir)
        filename = assemble(args.platform, stage, version)
        hashes = [
            hashlib.sha256(path.read_bytes()).hexdigest() + "  " + path.relative_to(stage).as_posix()
            for path in sorted(stage.rglob("*")) if path.is_file()
        ]
        (stage / "SHA256SUMS.txt").write_text("\n".join(hashes) + "\n", encoding="utf-8")
        output = output_dir / filename
        with tempfile.NamedTemporaryFile(
            dir=output_dir, prefix=output.stem + "-", suffix=".zip.tmp", delete=False
        ) as pending_file:
            pending = Path(pending_file.name)
        try:
            with zipfile.ZipFile(pending, "w", zipfile.ZIP_DEFLATED) as archive:
                for path in sorted(stage.rglob("*")):
                    if path.is_file():
                        archive.write(path, path.relative_to(stage).as_posix())
            with zipfile.ZipFile(pending) as archive:
                damaged = archive.testzip()
                if damaged:
                    raise ValueError(f"Archive CRC check failed: {damaged}")
                for line in archive.read("SHA256SUMS.txt").decode("utf-8").splitlines():
                    digest, name = line.split("  ", 1)
                    if hashlib.sha256(archive.read(name)).hexdigest() != digest:
                        raise ValueError(f"Archive SHA256 check failed: {name}")
            pending.replace(output)
        finally:
            pending.unlink(missing_ok=True)

    print(output)
    print("SHA256 " + hashlib.sha256(output.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
