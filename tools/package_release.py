"""Package the cartridge and bilingual manuals without starting an emulator."""
import argparse
import hashlib
from pathlib import Path
import shutil
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def package(version, rom):
    if not version or any(c not in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_" for c in version):
        raise ValueError("Version must contain only letters, numbers, '.', '-' or '_'")
    if rom.stat().st_size != 4 * 1024 * 1024:
        raise ValueError("Expected a 4 MiB ASCII16 cartridge")
    with rom.open("rb") as handle:
        if handle.read(2) != b"AB":
            raise ValueError("Missing MSX cartridge AB header")
    manuals = [(ROOT / f"docs/manual/manual-{lang}.pdf",
                f"City-Bomber-V9990-{version}-manual-{lang}.pdf") for lang in ("en", "es")]
    for source, _ in manuals:
        if not source.is_file() or source.read_bytes()[:5] != b"%PDF-":
            raise ValueError(f"Missing PDF manual: {source}")
    folder = ROOT / "release"
    folder.mkdir(exist_ok=True)
    target_rom = folder / "City-Bomber-v9990.rom"
    shutil.copyfile(rom, target_rom)
    attachments = [target_rom]
    for source, name in manuals:
        target = folder / name
        shutil.copyfile(source, target)
        attachments.append(target)
    archive = folder / f"City-Bomber-V9990-{version}.zip"
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as output:
        for source in attachments:
            info = zipfile.ZipInfo(source.name, date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            output.writestr(info, source.read_bytes())
    attachments.append(archive)
    checksums = folder / f"City-Bomber-V9990-{version}-SHA256SUMS.txt"
    checksums.write_text("".join(
        f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in attachments))
    for path in [*attachments, checksums]:
        print(path.relative_to(ROOT))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--rom", type=Path, required=True)
    args = parser.parse_args()
    package(args.version, args.rom)
