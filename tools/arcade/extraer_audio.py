"""Trace a complete MAME replay or isolated sound commands, using the arcade Z80."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
TOOLS = Path(__file__).resolve().parent

def capture(directory, cue=None, frames=600, replay=None):
    directory.mkdir(parents=True, exist_ok=True)
    out = directory / "events"
    env = dict(os.environ, CITY_AUDIO_OUT=str(out), CITY_TIMER=str(TOOLS / "tiempo_infinito.lua"),
               SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy")
    if cue is not None:
        env.update(CITY_CUE=str(cue), CITY_CUE_FRAMES=str(frames))
    else:
        env.pop("CITY_CUE", None)
    mame = shutil.which("mame")
    if not mame:
        raise SystemExit("MAME no está en PATH")
    command = [mame, "citybomb", "-rompath", str(ROOT / "original"), "-noautosave", "-nothrottle",
               "-video", "none", "-sound", "none", "-skip_gameinfo", "-cfg_directory", str(directory),
               "-nvram_directory", str(directory), "-autoboot_delay", "0", "-autoboot_script",
               str(TOOLS / "capturar_audio.lua")]
    if replay:
        command += ["-input_directory", str(replay.parent), "-playback", replay.name, "-exit_after_playback"]
    for name in ("DISPLAY", "WAYLAND_DISPLAY", "PULSE_SERVER"):
        env.pop(name, None)
    with (directory / "log").open("w") as f:
        subprocess.run(command, env=env, stdout=f, stderr=subprocess.STDOUT, check=True)
    log = (directory / "log").read_text()
    if "error" in log.lower() or out.stat().st_size < 8:
        raise RuntimeError(log)
    if cue is not None and not any(line.split("\t")[2] == str(cue)
                                   for line in (directory / "events.tsv").read_text().splitlines()[1:]):
        raise RuntimeError(f"El Z80 no aceptó la orden {cue:02x}")

# Includes commands absent from a single clean run (e.g. TIME UP and collision
# variants). Long captures cover at least one complete musical repeat.
ONE_SHOTS = """01 02 03 04 05 06 07 08 09 0b 0c 0d 0f 12 14 17 20 21 22 23
24 25 26 27 28 29 2a 2b 2c 2d 2f 30 31 32 33 34 35 36 37 38 39 3a 3b
3c 3d 73 77 78 79 7a 7b""".split()
DURATIONS = {int(cmd,16):200 for cmd in ONE_SHOTS}
DURATIONS.update({0x52:10000,0x50:9100,0x15:9800,0x59:9800})
DURATIONS.update({c:9000 for c in (0x51,0x53,0x54,0x55,0x5e,0x5f)})
DURATIONS.update({c:2300 for c in (0x5a,0x5b,0x5d)})

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--replay", type=Path)
    parser.add_argument("--cues", nargs="+", type=lambda s: int(s, 16))
    parser.add_argument("--catalogo", action="store_true", help="captura todas las órdenes para el reproductor")
    parser.add_argument("--frames", type=int, default=240)
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    where = args.directory.resolve()
    if args.replay:
        capture(where / "full", replay=args.replay.resolve())
    if args.catalogo or args.cues:
        def run(cmd):
            target = where / f"{cmd:02x}"
            duration = DURATIONS[cmd] if args.catalogo else args.frames
            capture(target, cmd, duration)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(run, sorted(DURATIONS) if args.catalogo else args.cues))
