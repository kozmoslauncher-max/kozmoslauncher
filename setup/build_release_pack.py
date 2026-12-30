"""Build KozmosSetup/payload.zip (with latest Kozmos.exe) and KozmosUpdate.zip for GitHub Releases."""

import argparse
import hashlib
import io
import lzma
import os
import re
import shutil
import tarfile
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
    if low.endswith("kozmoscoop.ini") or low.endswith("kozmosrpfmods.ini") or low.endswith("kozmosrpfmods.log"):
        return False
    if low.endswith("bindings.ini") or low.startswith("kozmos\\bindings\\"):
        return False
    if low.endswith("tr_yama.ini") or low.startswith(("kozmos\\state\\", "kozmos\\yedek\\")):
        return False
    if low == "kozmos\\kozmos.ini" or low.endswith("updater.ini"):
        return False
    if low.startswith(("mods\\kozmosspotify\\assets\\user\\", "mods\\kozmosspotify\\assets\\custommusic\\")):
        return False

    exact = {
        "kozmos.exe",
        "mods\\kozmosmenu.asi",
        "mods\\kozmoscoop.asi",
        "mods\\kozmoskeys.asi",
        "mods\\kozmosrpfmods.dll",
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
        "vodka\\rtx40mfg-ui.ini",
        "vodka\\mfg\\mfgunlocker.dll",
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
        "kozmos\\online\\client\\",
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

    if low.startswith("mods\\kozmoskeys\\"):
        rest = low[len("mods\\kozmoskeys\\") :]
        return not ("\\" not in rest and rest.endswith(".ini"))

    if low.startswith("mods\\kozmosdubdemo\\"):
        rest = low[len("mods\\kozmosdubdemo\\") :]
        return not ("\\" not in rest and rest.endswith(".ini"))

    if low.startswith("mods\\kozmoscoop\\"):
        rest = low[len("mods\\kozmoscoop\\") :]
        return not ("\\" not in rest and rest.endswith(".ini"))

    if low.startswith("mods\\kozmosspotify\\"):
        rest = low[len("mods\\kozmosspotify\\") :]
        return not ("\\" not in rest and rest.endswith(".ini"))

    if low.startswith("mods\\ekstra\\"):
        return not low.endswith(".ini")

    if low.startswith("mods\\") and "\\" not in low[5:] and low.endswith(".asi"):
        return True

    return False


def collect_sync_files(setup_dir: Path) -> tuple[dict[str, bytes], bool, bool]:
    sync: dict[str, bytes] = {}
    replace_shader_dir = False
    replace_dublaj_demo = False
    root = setup_dir.parent
    live = Path(os.environ.get("LOCALAPPDATA", "")) / "CNF-Larp-Community"
    polis_dir = root / "KozmosPolis"
    core_out = root / "KozmosCekirdek" / "cikti-1.1.4"
    sr_src = root / "KozmosCekirdek" / "win64-1.1.4" / "shader-replace"

    candidates = [
        ("UCUNCU-TARAF-LISANSLAR.txt", live / "UCUNCU-TARAF-LISANSLAR.txt"),
        ("kozmos-gta6.ico", live / "kozmos-gta6.ico"),
        ("vodka/vodka.exe", core_out / "vodka.exe" if (core_out / "vodka.exe").exists() else live / "vodka" / "vodka.exe"),
        ("vodka/VERSION.txt", core_out / "SURUM.txt" if (core_out / "SURUM.txt").exists() else live / "vodka" / "VERSION.txt"),
        ("vodka/kozmos-cekirdek.txt", core_out / "SURUM.txt" if (core_out / "SURUM.txt").exists() else live / "vodka" / "kozmos-cekirdek.txt"),
        ("vodka/launch-vodka.ps1", core_out / "launch-vodka.ps1" if (core_out / "launch-vodka.ps1").exists() else live / "vodka" / "launch-vodka.ps1"),
        ("vodka/RTX40MFG-UI.ini", live / "vodka" / "RTX40MFG-UI.ini"),
        ("vodka/mfg/MFGUnlocker.dll", live / "vodka" / "mfg" / "MFGUnlocker.dll"),
        ("mods/KozmosMenu.asi", root / "KozmosMenu" / "build" / "Kerosene.asi" if (root / "KozmosMenu" / "build" / "Kerosene.asi").exists() else live / "mods" / "KozmosMenu.asi"),
        ("mods/KozmosMenu/themes/kozmos.ini", live / "mods" / "KozmosMenu" / "themes" / "kozmos.ini"),
        ("mods/KozmosKeys.asi", root / "KozmosKeys" / "KozmosKeys.asi" if (root / "KozmosKeys" / "KozmosKeys.asi").exists() else live / "mods" / "KozmosKeys.asi"),
        ("mods/KozmosCoop.asi", root / "KozmosCoop" / "KozmosCoop.asi" if (root / "KozmosCoop" / "KozmosCoop.asi").exists() else live / "mods" / "KozmosCoop.asi"),
        ("mods/KozmosSpotify.asi", root / "KozmosSpotify" / "KozmosSpotify.asi" if (root / "KozmosSpotify" / "KozmosSpotify.asi").exists() else live / "mods" / "KozmosSpotify.asi"),
        ("mods/KozmosRpfMods.dll", root / "KozmosRpfMods" / "KozmosRpfMods.dll" if (root / "KozmosRpfMods" / "KozmosRpfMods.dll").exists() else live / "mods" / "KozmosRpfMods.dll"),
        ("mods/KozmosDubDemo.asi", root / "KozmosDubDemo" / "KozmosDubDemo.asi" if (root / "KozmosDubDemo" / "KozmosDubDemo.asi").exists() else live / "mods" / "KozmosDubDemo.asi"),
        ("mods/KozmosDubDemo/ui/dublaj_tamam.png", root / "KozmosDubDemo" / "dublaj_tamam.png" if (root / "KozmosDubDemo" / "dublaj_tamam.png").exists() else live / "mods" / "KozmosDubDemo" / "ui" / "dublaj_tamam.png"),
        ("kozmos/tools/ui_dubdemo/dublaj_tamam.png", root / "KozmosDubDemo" / "dublaj_tamam.png" if (root / "KozmosDubDemo" / "dublaj_tamam.png").exists() else live / "kozmos" / "tools" / "ui_dubdemo" / "dublaj_tamam.png"),
        ("kozmos/tools/names_demo.txt", setup_dir / "names_demo.txt" if (setup_dir / "names_demo.txt").exists() else live / "kozmos" / "tools" / "names_demo.txt"),
        ("mods/Florinida FR.dll", polis_dir / "out" / "Florinida FR.dll"),
        ("mods/FlorinidaHud.renderer", polis_dir / "out" / "FlorinidaHud.renderer" if (polis_dir / "out" / "FlorinidaHud.renderer").exists() else live / "mods" / "FlorinidaHud.renderer"),
        ("mods/Florinida FR.ini", polis_dir / "Florinida FR.ini"),
        ("mods/Florinida FR-station.ini", polis_dir / "Florinida FR-station.ini"),
        ("mods/Florinida FR-streets.ini", polis_dir / "Florinida FR-streets.ini"),
        ("kozmos/tools/polis/Florinida FR.dll", polis_dir / "out" / "Florinida FR.dll"),
        ("kozmos/tools/polis/FlorinidaHud.renderer", polis_dir / "out" / "FlorinidaHud.renderer" if (polis_dir / "out" / "FlorinidaHud.renderer").exists() else live / "mods" / "FlorinidaHud.renderer"),
        ("kozmos/tools/polis/Florinida FR.ini", polis_dir / "Florinida FR.ini"),
        ("kozmos/tools/polis/Florinida FR-station.ini", polis_dir / "Florinida FR-station.ini"),
        ("kozmos/tools/polis/Florinida FR-streets.ini", polis_dir / "Florinida FR-streets.ini"),
        ("kozmos/online/client/sixm.dll", live / "kozmos" / "online" / "client" / "sixm.dll"),
        ("kozmos/online/client/sixm_host.dll", live / "kozmos" / "online" / "client" / "sixm_host.dll"),
        ("kozmos/online/client/LICENSE.txt", live / "kozmos" / "online" / "client" / "LICENSE.txt"),
        ("kozmos/online/client/RNNOISE-LICENSE.txt", live / "kozmos" / "online" / "client" / "RNNOISE-LICENSE.txt"),
    ]
    for rel, path in candidates:
        if path.exists():
            sync[rel] = path.read_bytes()

    if sr_src.is_dir():
        replace_shader_dir = True
        for p in sorted(sr_src.rglob("*")):
            if p.is_file():
                rel = "vodka/shader-replace/" + p.relative_to(sr_src).as_posix()
                sync[rel] = p.read_bytes()

    demo_src = live / "kozmos" / "dublaj_demo"
    if demo_src.is_dir():
        replace_dublaj_demo = True
        for p in sorted(demo_src.rglob("*")):
            if p.is_file():
                rel = "kozmos/dublaj_demo/" + p.relative_to(demo_src).as_posix()
                sync[rel] = p.read_bytes()

    if live.exists():
        for folder in (
            "mods/KozmosMenu/ui",
            "mods/KozmosMenu/xmas",
            "mods/KozmosKeys/ui",
            "mods/KozmosCoop/ui",
            "mods/KozmosDubDemo/ui",
            "mods/KozmosSpotify/assets",
            "mods/KozmosSpotify/ui",
            "mods/KozmosSpotify/art",
        ):
            d = live / folder
            if d.is_dir():
                for p in d.glob("*.png"):
                    rel = f"{folder}/{p.name}"
                    sync[rel] = p.read_bytes()
        kz_theme_dir = live / "mods" / "KozmosMenu" / "themes" / "kozmos"
        if kz_theme_dir.is_dir():
            for p in kz_theme_dir.iterdir():
                if p.is_file() and p.suffix.lower() not in (".bak", ".tmp"):
                    sync[f"mods/KozmosMenu/themes/kozmos/{p.name}"] = p.read_bytes()
    return sync, replace_shader_dir, replace_dublaj_demo


def update_payload_zip(payload_zip: Path, launcher_exe: Path) -> None:
    if not payload_zip.exists():
        raise FileNotFoundError(f"Missing payload.zip: {payload_zip}")
    if not launcher_exe.exists():
        raise FileNotFoundError(f"Missing Kozmos.exe: {launcher_exe}")

    launcher_bytes = launcher_exe.read_bytes()
    sync_map, replace_shader_dir, replace_dublaj_demo = collect_sync_files(payload_zip.parent)
    sync_lower = {k.lower(): (k, v) for k, v in sync_map.items()}

    fd, tmp_name = tempfile.mkstemp(prefix="payload_", suffix=".zip", dir=str(payload_zip.parent))
    os.close(fd)
    tmp_path = Path(tmp_name)
    try:
        with zipfile.ZipFile(payload_zip, "r") as zin, zipfile.ZipFile(
            tmp_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9
        ) as zout:
            seen_lower: set[str] = set()
            for item in zin.infolist():
                if item.is_dir():
                    continue
                rel = item.filename.replace("\\", "/")
                low = rel.lower()
                if low.endswith((".pdb", ".bak", ".tmp", ".obj", ".exp", ".lib")):
                    continue
                if replace_shader_dir and low.startswith("vodka/shader-replace/") and low not in sync_lower:
                    continue
                if replace_dublaj_demo and low.startswith("kozmos/dublaj_demo/") and low not in sync_lower:
                    continue
                if low in seen_lower:
                    continue
                seen_lower.add(low)
                if low == "kozmos.exe":
                    zout.writestr("Kozmos.exe", launcher_bytes)
                elif low in sync_lower:
                    canon_rel, data = sync_lower[low]
                    zout.writestr(canon_rel, data)
                else:
                    zout.writestr(rel, zin.read(item.filename))
            if "kozmos.exe" not in seen_lower:
                zout.writestr("Kozmos.exe", launcher_bytes)
            for low, (canon_rel, data) in sync_lower.items():
                if low not in seen_lower:
                    zout.writestr(canon_rel, data)
        shutil.move(str(tmp_path), str(payload_zip))
    finally:
        if tmp_path.exists():
            tmp_path.unlink(missing_ok=True)


def build_payload_tar_xz(payload_zip: Path, out_xz: Path) -> int:
    items: list[tuple[str, bytes]] = []
    with zipfile.ZipFile(payload_zip, "r") as zin:
        for item in zin.infolist():
            if item.is_dir():
                continue
            rel = item.filename.replace("\\", "/")
            if rel.lower().endswith((".pdb", ".bak", ".tmp", ".obj", ".exp", ".lib")):
                continue
            items.append((rel, zin.read(item.filename)))
    # Group files by extension so Solid LZMA2 + BCJ_X86 exploits cross-binary redundancy
    items.sort(key=lambda x: (os.path.splitext(x[0])[1].lower(), x[0].lower()))

    fd, tmp_name = tempfile.mkstemp(prefix="payload_", suffix=".tar.xz", dir=str(out_xz.parent))
    os.close(fd)
    tmp_path = Path(tmp_name)
    try:
        filters = [{"id": lzma.FILTER_X86}, {"id": lzma.FILTER_LZMA2, "preset": 7}]
        with lzma.open(tmp_path, "wb", format=lzma.FORMAT_XZ, filters=filters) as xz:
            with tarfile.open(fileobj=xz, mode="w") as tf:
                for rel, data in items:
                    ti = tarfile.TarInfo(rel)
                    ti.size = len(data)
                    ti.mode = 0o644
                    tf.addfile(ti, io.BytesIO(data))
        shutil.move(str(tmp_path), str(out_xz))
    finally:
        if tmp_path.exists():
            tmp_path.unlink(missing_ok=True)
    return len(items)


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
            rl = rel.lower()
            if rl in polis_stage_map:
                rel = polis_stage_map[rl]
            elif rl.startswith("kozmos/online/client/"):
                rel = "kozmos/tools/online_client/" + rel[len("kozmos/online/client/") :]
            elif rl.startswith("mods/kozmoskeys/ui/"):
                rel = "kozmos/tools/ui_keys/" + rel[len("mods/kozmoskeys/ui/") :]
            elif rl.startswith("mods/kozmoscoop/ui/"):
                rel = "kozmos/tools/ui_coop/" + rel[len("mods/kozmoscoop/ui/") :]
            elif rl.startswith("mods/kozmosdubdemo/ui/"):
                rel = "kozmos/tools/ui_dubdemo/" + rel[len("mods/kozmosdubdemo/ui/") :]
            elif rl == "mods/kozmosrpfmods.dll":
                rel = "kozmos/tools/rpf_bridge/rpf_bridge.dll"
            elif rl == "vodka/mfg/mfgunlocker.dll":
                rel = "kozmos/tools/mfg/MFGUnlocker.dll"
            elif rl == "vodka/rtx40mfg-ui.ini":
                rel = "kozmos/tools/mfg/RTX40MFG-UI.ini"
            elif rl == "mods/kozmosmenu/themes/kozmos.ini":
                rel = "kozmos/tools/menu_theme/kozmos_theme.cfg"
            elif rel.startswith("tr/tr_yama/"):
                rel = "vodka/tr_yama/" + rel[len("tr/tr_yama/") :]
            elif rel in ("KOZMOS-BENIOKU.txt", "tr/winmm.dll", "mods/ViceHook.dll", "mods/ViceHook.ini", "kozmos/protected.txt"):
                continue

            if not is_allowed_update_path(rel):
                continue
            entries[rel] = zin.read(item.filename)
    polis_root = payload_zip.parent.parent / "KozmosPolis"
    polis_out = polis_root / "out" / "Florinida FR.dll"
    if polis_out.exists():
        entries["kozmos/tools/polis/Florinida FR.dll"] = polis_out.read_bytes()
    if (polis_root / "Florinida FR.ini").exists():
        entries["kozmos/tools/polis/Florinida FR.ini"] = (polis_root / "Florinida FR.ini").read_bytes()
    if (polis_root / "Florinida FR-station.ini").exists():
        entries["kozmos/tools/polis/Florinida FR-station.ini"] = (polis_root / "Florinida FR-station.ini").read_bytes()
    if (polis_root / "Florinida FR-streets.ini").exists():
        entries["kozmos/tools/polis/Florinida FR-streets.ini"] = (polis_root / "Florinida FR-streets.ini").read_bytes()
    polis_hud_out = polis_root / "out" / "FlorinidaHud.renderer"
    if polis_hud_out.exists():
        entries["kozmos/tools/polis/FlorinidaHud.renderer"] = polis_hud_out.read_bytes()
    else:
        live_hud = Path(os.environ.get("LOCALAPPDATA", "")) / "CNF-Larp-Community" / "mods" / "FlorinidaHud.renderer"
        if live_hud.exists():
            entries["kozmos/tools/polis/FlorinidaHud.renderer"] = live_hud.read_bytes()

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

    manifest_lines.extend([
        "[sil]",
        "mods\\Kerosene.asi",
        "vodka\\vodka-launcher.exe",
        "vodka\\vodka.exe.tr.json",
        "mods\\KozmosMenu\\themes\\midnight_gold.ini",
        "mods\\KozmosMenu\\update.bat",
    ])

    manifest_bytes = ("\r\n".join(manifest_lines) + "\r\n").encode("utf-8")

    fd, tmp_name = tempfile.mkstemp(prefix="upd_", suffix=".zip", dir=str(out_zip.parent))
    os.close(fd)
    tmp_path = Path(tmp_name)
    try:
        with zipfile.ZipFile(tmp_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zout:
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
    ap.add_argument("--with-xz", action="store_true", help="Also generate legacy payload.tar.xz")
    args = ap.parse_args()

    payload_zip = Path(args.payload)
    launcher_exe = Path(args.launcher)
    out_zip = Path(args.out)
    extra_dir = Path(args.extra) if args.extra else None

    update_payload_zip(payload_zip, launcher_exe)
    print(f"OK payload.zip updated with {launcher_exe.name} ({launcher_exe.stat().st_size} bytes)")
    if args.with_xz:
        out_xz = payload_zip.with_name("payload.tar.xz")
        xz_count = build_payload_tar_xz(payload_zip, out_xz)
        print(f"OK {out_xz.name} -> {xz_count} files, {out_xz.stat().st_size} bytes ({out_xz.stat().st_size/1048576:.2f} MB)")
    count = build_update_zip(payload_zip, out_zip, args.version, extra_dir)
    print(f"OK {out_zip.name} v{args.version} -> {count} files, {out_zip.stat().st_size} bytes")


if __name__ == "__main__":
    main()
