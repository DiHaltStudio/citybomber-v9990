"""Rebuild private arcade-derived inputs from the user's City Bomber World set.

Only control timelines, extraction code and checksums are distributed. MAME
executes the original CPUs; native RAM, screenshots and sound traces stay in
ignored directories. Conversion then produces the port's graphics and audio.
No emulator save state, original disassembly or pre-exported asset pack is used.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib

from make_capture_input import compile_input

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools/arcade"
CACHE = ROOT / "build/extraction"
RESOURCES = ROOT / "v9990/recursos"
REFERENCE = ROOT / "original/referencia"
sys.path[:0] = [str(TOOLS), str(ROOT / "v9990"), str(ROOT / "v9990/arcade")]


def command(*args):
    print("+", shlex.join(map(str, args)), flush=True)
    subprocess.run(list(map(str, args)), cwd=ROOT, check=True)


def mame_command(value):
    """Grant only this build's paths when using the common Flatpak wrapper."""
    parts = shlex.split(value)
    executable = shutil.which(parts[0])
    if not executable:
        raise SystemExit(f"MAME not found: {parts[0]}")
    wrapper = Path(executable)
    if len(parts) == 1 and wrapper.stat().st_size < 4096:
        text = wrapper.read_text(errors="replace")
        if "flatpak run org.mamedev.MAME" in text:
            parts = ["flatpak", "run", f"--filesystem={ROOT}",
                     "org.mamedev.MAME"]
    version = subprocess.run([*parts, "-help"], stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, timeout=30, check=True).stdout
    if "0.286" not in version.splitlines()[0]:
        raise SystemExit("Extraction requires MAME 0.286; use MAME=/path/to/mame")
    return parts


def capture(mame, name, script, timeline=None, **variables):
    folder = CACHE / name
    done = folder / ".complete"
    signature = hashlib.sha256()
    signature.update(Path(__file__).read_bytes())
    for path in sorted(TOOLS.glob("*.lua")):
        signature.update(path.name.encode())
        signature.update(path.read_bytes())
    if timeline:
        signature.update((CACHE / f"{timeline}.inp").read_bytes())
    signature.update(json.dumps(dict(script=script, variables=variables),
                                sort_keys=True, default=str).encode())
    expected = signature.hexdigest() + "\n"
    if done.exists() and done.read_text() == expected:
        return
    if folder.exists():
        if folder.is_symlink() or not folder.resolve().is_relative_to(CACHE.resolve()):
            raise SystemExit(f"Capture cache must stay local: {folder}")
        shutil.rmtree(folder)
    folder.mkdir(parents=True, exist_ok=True)
    env = {key: value for key, value in os.environ.items() if not key.startswith("CITY_")}
    env.update(CITY_PROJECT=str(ROOT), CITY_TIMER=str(TOOLS / "tiempo_infinito.lua"),
               SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    env.update({key: str(value) for key, value in variables.items()})
    for key in ("DISPLAY", "WAYLAND_DISPLAY", "PULSE_SERVER"):
        env.pop(key, None)
    cmd = [*mame, "citybomb", "-rompath", str(ROOT / "original"),
           "-noreadconfig", "-noplugins", "-noautosave", "-nothrottle", "-video", "none", "-sound", "none",
           "-skip_gameinfo", "-cfg_directory", str(folder),
           "-nvram_directory", str(folder), "-snapshot_directory", str(folder),
           "-autoboot_delay", "0", "-autoboot_script", str(TOOLS / script)]
    if timeline:
        cmd += ["-input_directory", str(CACHE), "-playback", timeline + ".inp",
                "-exit_after_playback"]
    print(f"Extracting {name}", flush=True)
    log = folder / "mame.log"
    with log.open("w") as handle:
        subprocess.run(cmd, env=env, stdout=handle, stderr=subprocess.STDOUT,
                       check=True, timeout=600)
    text = log.read_text()
    if "error" in text.lower() or "Error running" in text:
        raise RuntimeError(f"MAME could not extract {name}; see {log}\n{text}")
    done.write_text(expected)


def setup(source):
    if not source.is_file():
        raise SystemExit(f"Missing original set: {source}\n"
                         "Supply your City Bomber (World) citybomb.zip with ORIGINAL=path/to/citybomb.zip.")
    manifest = json.loads((ROOT / "assets/original-roms.json").read_text())
    try:
        with zipfile.ZipFile(source) as archive:
            for name, expected in manifest.items():
                if hashlib.sha256(archive.read(name)).hexdigest() != expected:
                    raise SystemExit(f"Original ROM does not match the World set: {name}")
    except (zipfile.BadZipFile, KeyError) as error:
        raise SystemExit(f"Incomplete or invalid World archive: {error}") from error
    original = ROOT / "original"
    if original.is_symlink():
        raise SystemExit("original/ must be a local generated directory, not an external symlink")
    original.mkdir(exist_ok=True)
    link = original / "citybomb.zip"
    if link.resolve() != source.resolve():
        if link.exists() or link.is_symlink():
            raise SystemExit(f"Refusing to replace existing original: {link}")
        link.symlink_to(source.resolve())
    tools_link = original / "herramientas"
    if not tools_link.exists():
        tools_link.symlink_to(Path("../tools/arcade"))
    elif tools_link.resolve() != TOOLS.resolve():
        raise SystemExit("original/herramientas must point to this checkout's tools/arcade")
    for folder in (RESOURCES, REFERENCE, CACHE):
        if folder.is_symlink() or not folder.resolve().is_relative_to(ROOT.resolve()):
            raise SystemExit(f"Generated data directory must stay inside the checkout: {folder}")
    RESOURCES.mkdir(parents=True, exist_ok=True)
    REFERENCE.mkdir(parents=True, exist_ok=True)
    CACHE.mkdir(parents=True, exist_ok=True)
    for timeline in ("urban", "courses"):
        compile_input(ROOT / f"tools/inputs/{timeline}.csv", CACHE / f"{timeline}.inp")
    shutil.copyfile(ROOT / "assets/cover.jpeg", RESOURCES / "cover.jpeg")
    shutil.copytree(ROOT / "assets/studio", RESOURCES / "estudio", dirs_exist_ok=True)


def extract(mame, jobs):
    tasks = [
        ("reference", "capturar.lua", "urban", {"CITY_DUMP_DIR": CACHE / "reference"}),
        ("jump", "capturar.lua", "urban", {"CITY_DUMP_DIR": CACHE / "jump", "CITY_JUMP_CAPTURE": 1}),
        ("weapons", "capturar_armamento.lua", "urban", {"CITY_WEAPON_ART_DIR": CACHE / "weapons"}),
        ("urban-course", "capturar_fases.lua", "urban", {"CITY_COURSE_DIR": CACHE / "urban-course"}),
        ("urban-route", "capturar_ruta.lua", "urban", {"CITY_ROUTE_OUT": CACHE / "urban-route/route.raw"}),
        ("courses", "capturar_fases.lua", "courses", {"CITY_COURSE_DIR": CACHE / "courses"}),
        ("opening", "capturar_apertura.lua", "courses", {"CITY_INTRO_RAW": CACHE / "opening/scene.raw"}),
        ("ending", "capturar_final.lua", "courses", {"CITY_ENDING_RAW": CACHE / "ending/scene.raw"}),
        ("pursuit", "capturar_actor07.lua", "courses", {"CITY_ACTOR07_DUMP": CACHE / "pursuit/snapshot.bin"}),
        ("results", "capturar_marcadores.lua", "courses", {"CITY_RESULTS_DIR": CACHE / "results"}),
        ("audio/full", "capturar_audio.lua", "courses", {"CITY_AUDIO_OUT": CACHE / "audio/full/events"}),
    ]
    from extraer_audio import DURATIONS
    for cue, frames in sorted(DURATIONS.items()):
        tasks.append((f"audio/{cue:02x}", "capturar_audio.lua", None,
                      {"CITY_AUDIO_OUT": CACHE / f"audio/{cue:02x}/events",
                       "CITY_CUE": cue, "CITY_CUE_FRAMES": frames}))
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        futures = [pool.submit(capture, mame, name, script, timeline, **variables)
                   for name, script, timeline, variables in tasks]
        for future in futures:
            future.result()


def convert():
    from pista import program_roms
    from importar_fases import import_stage
    from exportar import SCENES, export_scene
    from world_art import read_windows, save_world, world_tiles, write_map
    from extraer_suelo_mundo import build as build_ground
    from extraer_saltos import compose, explosion, return_chassis, skid_chassis, FRAMES
    from extraer_armamento import expand
    from extraer_hierba import extract as extract_grass
    from extraer_marcadores import extract as extract_results
    from extraer_final import convert as convert_scene
    from volcano import extract as extract_volcano, extract_lava

    low, high = program_roms(ROOT / "original/citybomb.zip")
    native = ROOT / "original/desensamblado/build"
    native.mkdir(parents=True, exist_ok=True)
    (native / "main.bin").write_bytes(low)
    for scene, frame in SCENES.items():
        export_scene(CACHE / "reference", REFERENCE, scene, frame)
    # Native traffic poses 85..88 and the blue palette are loaded together
    # in the urban snapshot. The four additional liveries use banks 7/8/6/15.
    urban_chars = (CACHE / "reference/urbano-chars.bin").read_bytes()
    urban_colors = (CACHE / "reference/urbano-palette.bin").read_bytes()[1::2]
    (RESOURCES / "trafico_giros.bin").write_bytes(
        urban_chars[85*512:89*512] + urban_colors[9*32:10*32])
    (RESOURCES / "paletas_rivales.bin").write_bytes(b"".join(
        urban_colors[bank*32:(bank+1)*32] for bank in (7, 8, 6, 15)))
    # Geometry uses the complete route for all five stages. Stage one's
    # displayed road and camera windows retain the earlier control path;
    # confusing those sources changes a few terrain/traffic dictionary cells.
    for stage in range(1, 6):
        source = CACHE / "courses"
        import_stage(source, RESOURCES, stage, low)
        raw = build_ground(low, high, source, stage)
        (RESOURCES / f"terreno{stage}.zlib").write_bytes(zlib.compress(raw, 9))
    (RESOURCES / "clasificacion.zlib").write_bytes(zlib.compress(
        (CACHE / "urban-route/route.raw").read_bytes(), 9))
    first = CACHE / "urban-course"
    origins = (first / "origen1.raw").read_bytes()
    sides = (first / "laterales1.raw").read_bytes()
    (REFERENCE / "mundo").mkdir(exist_ok=True)
    (REFERENCE / "mundo/ventana-clasificacion.zlib").write_bytes(zlib.compress(
        struct.pack(">H", len(origins)) + origins + sides, 9))
    for stage, name in enumerate(("clasificacion", "carrera", "fase3", "fase4", "fase5"), 1):
        tiles, rows = world_tiles(stage, CACHE / "courses")
        save_world(stage, tiles, rows, RESOURCES)
        write_map(REFERENCE / "mundo", name, tiles, rows)
        if stage != 3:
            (REFERENCE / f"mundo/ventana-{name}.zlib").write_bytes(
                zlib.compress(read_windows(stage, CACHE / "courses"), 9))
    extract_volcano(CACHE / "courses", native / "main.bin", RESOURCES / "volcan.zlib")
    extract_lava(CACHE / "courses", native / "main.bin", RESOURCES / "lava.zlib")
    jump = CACHE / "jump"
    poses = [compose(jump, frame, {139}) for frame in FRAMES]
    ground = {name: compose(jump, frame, {139}) for name, frame in
              (("Raised", 3415), ("Wings", 3720), ("RaisedWings", 3954))}
    data = dict(poses=poses, pickup=compose(jump, 3700, {152}, True), ground=ground)
    (RESOURCES / "saltos.zlib").write_bytes(zlib.compress(json.dumps(data).encode(), 9))
    for name, raw in (
        ("explosion", explosion(jump)),
        ("patinazo", skid_chassis(jump)),
        ("reentrada", return_chassis(jump, next((CACHE / "courses").glob("stage2-00000-*.bin")))),
    ):
        (RESOURCES / f"{name}.zlib").write_bytes(zlib.compress(raw, 9))
    (RESOURCES / "armamento.zlib").write_bytes(expand(CACHE / "weapons"))
    (RESOURCES / "hierba.zlib").write_bytes(extract_grass(CACHE / "weapons"))
    extract_results(CACHE / "results", RESOURCES / "marcadores.zlib")
    convert_scene(CACHE / "opening/scene.raw", RESOURCES / "apertura.zlib",
                  frames=235, cuts=(), blank_tail=3)
    convert_scene(CACHE / "ending/scene.raw", RESOURCES / "final.zlib")
    command(sys.executable, TOOLS / "extraer_rivales.py",
            ROOT / "original/citybomb.zip", RESOURCES)
    from preparar_pistas import prepare
    prepare(CACHE / "audio", RESOURCES / "audio", CACHE / "audio/opl4")
    # Pursuit art is quantized against the port's player palette.
    from arcade_art import car_assets
    from extraer_actor07 import convert as convert_pursuit
    intermediate = ROOT / "v9990/build/arcade"
    intermediate.mkdir(parents=True, exist_ok=True)
    palette = car_assets(intermediate)
    from arcade_art import RGB
    (intermediate / "palette.bin").write_bytes(
        bytes(48) + bytes(ch >> 3 for c in palette for ch in RGB[c]))
    convert_pursuit(CACHE / "pursuit/snapshot.bin", native / "main.bin",
                    intermediate / "palette.bin", RESOURCES)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original", type=Path, required=True)
    parser.add_argument("--mame", default="mame")
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    setup(args.original.resolve())
    extract(mame_command(args.mame), args.jobs)
    convert()
    (RESOURCES / ".prepared").write_text("City Bomber World\n")


if __name__ == "__main__":
    main()
