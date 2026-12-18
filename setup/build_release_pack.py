"""Build KozmosSetup/payload.zip (with latest Kozmos.exe) and KozmosUpdate.zip for GitHub Releases."""

import argparse
import hashlib
import os
import re
import shutil
import tempfile
import zipfile
from pathlib import Path


def detect_default_version(setup_dir: Path) -> str:
    cpp = setup_dir / "KozmosSetup.cpp"
    if cpp.exists():
        m = re.search(r'#define\s+KOZMOS_VERSION\s+L"([^"]+)"', cpp.read_text(encoding="utf-8", errors="ignore"))
        if m:
            return m.group(1)
    return "1.0.1"


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest().lower()


def is_allowed_update_path(rel_slash: str) -> bool:
    low = rel_slash.replace("/", "\\").lower()
    if low.endswith(".rpf") or "game_scarlett_master" in low:
        return False
    if low.startswith(("data\\", "cache")):
        return False
    if low.endswith("kozmoscoop.ini") or "kozmosrpfmods" in low:
        return False
    if low.endswith("bindings.ini") or low.startswith("kozmos\\bindings\\"):
        return False
    if low.endswith("tr_yama.ini") or low.startswith(("kozmos\\state\\", "kozmos\\yedek\\")):
        return False
    if low.endswith("kozmos.ini") or low.endswith("updater.ini"):
        return False
    if low.startswith(("mods\\kozmosspotify\\assets\\user\\", "mods\\kozmosspotify\\assets\\custommusic\\")):
        return False

    exact = {
        "kozmos.exe",
        "mods\\kozmosmenu.asi",
        "mods\\kozmoscoop.asi",
        "mods\\kozmoskeys.asi",
        "mods\\kozmosdubdemo.asi",
        "mods\\kozmosspotify.asi",
        "kozmos\\kozmosupdater.exe",
        "ucuncu-taraf-lisanslar.txt",
        "kozmos-gta6.ico",
        "mods\\benioku.txt",
        "vodka\\vodka.exe",
        "vodka\\kozmos-cekirdek.txt",
        "vodka\\version.txt",
        "vodka\\license",
        "vodka\\launch-vodka.ps1",
    }
    if low in exact:
        return True

    dirs = (
        "kozmos\\dublaj\\",
        "kozmos\\dublaj_demo\\",
        "kozmos\\hazir-hikayeler\\",
        "kozmos\\tr\\",
        "kozmos\\tools\\",
        "kozmos\\licenses\\",
        "vodka\\tr_yama\\",
        "vodka\\shader-replace\\",
        "vodka\\scripts\\",
        "vodka\\licenses\\",
    )
    if low.startswith(dirs):
        return True

    if low.startswith("mods\\kozmosmenu\\"):
        rest = low[len("mods\\kozmosmenu\\") :]
        return not ("\\" not in rest and rest.endswith(".ini"))

    if low.startswith("mods\\kozmosspotify\\"):
        rest = low[len("mods\\kozmosspotify\\") :]
        return not ("\\" not in rest and rest.endswith(".ini"))

    if low.startswith("mods\\ekstra\\"):
        return not low.endswith(".ini")

    if low.startswith("mods\\") and "\\" not in low[5:] and low.endswith(".asi"):
        return True

    return False


def update_payload_zip(payload_zip: Path, launcher_exe: Path) -> None:
    if not payload_zip.exists():
        raise FileNotFoundError(f"Missing payload.zip: {payload_zip}")
    if not launcher_exe.exists():
        raise FileNotFoundError(f"Missing Kozmos.exe: {launcher_exe}")

    launcher_bytes = launcher_exe.read_bytes()
    fd, tmp_name = tempfile.mkstemp(prefix="payload_", suffix=".zip", dir=str(payload_zip.parent))
    os.close(fd)
    tmp_path = Path(tmp_name)
    try:
        with zipfile.ZipFile(payload_zip, "r") as zin, zipfile.ZipFile(
            tmp_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6
        ) as zout:
            wrote_launcher = False
            for item in zin.infolist():
                if item.is_dir():
                    continue
                if item.filename == "Kozmos.exe":
                    zout.writestr("Kozmos.exe", launcher_bytes)
                    wrote_launcher = True
                else:
                    zout.writestr(item, zin.read(item.filename))
            if not wrote_launcher:
                zout.writestr("Kozmos.exe", launcher_bytes)
        shutil.move(str(tmp_path), str(payload_zip))
    finally:
        if tmp_path.exists():
            tmp_path.unlink(missing_ok=True)


def build_update_zip(payload_zip: Path, out_zip: Path, version: str, extra_dir: Path | None) -> int:
    entries: dict[str, bytes] = {}
    polis_stage_map = {
        "mods/florinida fr.dll": "kozmos/tools/polis/Florinida FR.dll",
        "mods/florinidahud.renderer": "kozmos/tools/polis/FlorinidaHud.renderer",
        "mods/florinida fr.ini": "kozmos/tools/polis/Florinida FR.ini",
        "mods/florinida fr-station.ini": "kozmos/tools/polis/Florinida FR-station.ini",
        "mods/florinida fr-streets.ini": "kozmos/tools/polis/Florinida FR-streets.ini",
    }
    with zipfile.ZipFile(payload_zip, "r") as zin:
        for item in zin.infolist():
            if item.is_dir():
                continue
            rel = item.filename.replace("\\", "/")
            if rel.lower() in polis_stage_map:
                rel = polis_stage_map[rel.lower()]
            elif rel.startswith("tr/tr_yama/"):
                rel = "vodka/tr_yama/" + rel[len("tr/tr_yama/") :]
            elif rel in ("KOZMOS-BENIOKU.txt", "tr/winmm.dll", "mods/ViceHook.dll", "mods/ViceHook.ini", "kozmos/protected.txt"):
                continue

            if not is_allowed_update_path(rel):
                continue
            entries[rel] = zin.read(item.filename)

    if extra_dir and extra_dir.exists():
        for root, _, files in os.walk(extra_dir):
            for fn in files:
                fp = Path(root) / fn
                rel = fp.relative_to(extra_dir).as_posix()
                if is_allowed_update_path(rel):
                    entries[rel] = fp.read_bytes()

    manifest_lines = [
        "[paket]",
        f"surum={version}",
        f"ad=Kozmos Launcher {version}",
        "[dosyalar]",
    ]
    for rel in sorted(entries.keys(), key=lambda s: s.lower()):
        win_rel = rel.replace("/", "\\")
        manifest_lines.append(f"{win_rel}={sha256_bytes(entries[rel])}")

    manifest_bytes = ("\r\n".join(manifest_lines) + "\r\n").encode("utf-8")

    fd, tmp_name = tempfile.mkstemp(prefix="upd_", suffix=".zip", dir=str(out_zip.parent))
    os.close(fd)
    tmp_path = Path(tmp_name)
    try:
        with zipfile.ZipFile(tmp_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zout:
            for rel in sorted(entries.keys()):
                zout.writestr(rel, entries[rel])
            zout.writestr("kozmos-paket.ini", manifest_bytes)
        shutil.move(str(tmp_path), str(out_zip))
    finally:
        if tmp_path.exists():
            tmp_path.unlink(missing_ok=True)
    return len(entries)


def main() -> None:
    setup_dir = Path(__file__).resolve().parent
    default_ver = detect_default_version(setup_dir)
    default_launcher = setup_dir.parent / "KozmosLauncher" / "Kozmos.exe"
    if not default_launcher.exists():
        default_launcher = setup_dir.parent / "launcher" / "Kozmos.exe"

    ap = argparse.ArgumentParser(description="Update payload.zip and build KozmosUpdate.zip for GitHub Releases")
    ap.add_argument("--version", default=default_ver, help="Kozmos release version (e.g. 1.0.1)")
    ap.add_argument("--payload", default=str(setup_dir / "payload.zip"), help="Path to payload.zip")
    ap.add_argument("--launcher", default=str(default_launcher), help="Path to compiled Kozmos.exe")
    ap.add_argument("--out", default=str(setup_dir / "KozmosUpdate.zip"), help="Output KozmosUpdate.zip path")
    ap.add_argument("--extra", default="", help="Optional overlay directory (e.g. new dublaj or ekstra mods)")
    args = ap.parse_args()

    payload_zip = Path(args.payload)
    launcher_exe = Path(args.launcher)
    out_zip = Path(args.out)
    extra_dir = Path(args.extra) if args.extra else None

    update_payload_zip(payload_zip, launcher_exe)
    count = build_update_zip(payload_zip, out_zip, args.version, extra_dir)
    print(f"OK payload.zip updated with {launcher_exe.name} ({launcher_exe.stat().st_size} bytes)")
    print(f"OK {out_zip.name} v{args.version} -> {count} files, {out_zip.stat().st_size} bytes")


if __name__ == "__main__":
    main()
