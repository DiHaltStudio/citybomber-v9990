"""Remove only known generated directories; retain originals and release files."""
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parents[1]
for relative in ("build", "v9990/build", "v9990/recursos",
                 "original/referencia", "original/desensamblado/build"):
    path = ROOT / relative
    if path.is_symlink() or not path.resolve().is_relative_to(ROOT.resolve()):
        raise SystemExit(f"Refusing to clean a symlink: {relative}")
    if path.exists():
        shutil.rmtree(path)
        print(f"Removed {relative}/")
