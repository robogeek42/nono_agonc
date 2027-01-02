#!/usr/bin/env python3
"""Build the Agon install package: dist/install.obey and dist/nono.zip."""

from pathlib import Path
import shutil
import zipfile

ROOT = Path(__file__).resolve().parent.parent
DIST = ROOT / "dist"
BINARY = ROOT / "bin" / "nono.bin"
DATA_DIR = ROOT / "data"
INSTALL_SCRIPT = ROOT / "install.obey"
HELPERS_DIR = ROOT / "packaging" / "install"


def crlf(data: bytes) -> bytes:
    return data.replace(b"\r\n", b"\n").replace(b"\r", b"\n").replace(b"\n", b"\r\n")


def main() -> int:
    if not BINARY.is_file():
        print(f"Missing {BINARY}; build the game first (make).")
        return 1
    if not DATA_DIR.is_dir():
        print(f"Missing {DATA_DIR}")
        return 1
    if not INSTALL_SCRIPT.is_file():
        print(f"Missing {INSTALL_SCRIPT}")
        return 1
    if not HELPERS_DIR.is_dir():
        print(f"Missing {HELPERS_DIR}")
        return 1

    DIST.mkdir(exist_ok=True)
    zip_path = DIST / "nono.zip"

    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.write(BINARY, "nono.bin")

        for path in sorted(DATA_DIR.rglob("*")):
            if path.is_file():
                rel = path.relative_to(DATA_DIR).as_posix()
                zf.write(path, f"data/{rel}")

        for path in sorted(HELPERS_DIR.iterdir()):
            if path.is_file():
                # BBC BASIC and MOS line readers want CRLF line endings.
                zf.writestr(f"_install/{path.name}", crlf(path.read_bytes()))

    shutil.copyfile(INSTALL_SCRIPT, DIST / "install.obey")
    (DIST / "install.obey").write_bytes(crlf((DIST / "install.obey").read_bytes()))

    print(f"Created {zip_path}")
    print(f"Created {DIST / 'install.obey'}")
    print("Copy both files to the Agon SD card and run: obey install.obey [directory]")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
