import json
import os
import re
import struct
import subprocess
import sys

VICERPF = os.environ.get("VICERPF_EXE", r".\tools\vicerpf.exe")
GAME_DIR = os.environ.get("GTA6_GAME_DIR", r"C:\Games\GTA6")
NAMES_TXT = os.environ.get("KOZMOS_NAMES_TXT", r".\names.txt")
PROBE_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "obj", "music_probe")
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS_DIR = os.path.join(ROOT, "assets")
OUT_TSV = os.path.join(ASSETS_DIR, "catalog.tsv")

STATION_INFO = {
    "flash_fm": ("Flash FM", "Pop & Dance"),
    "flash_fm_unlockables": ("Flash FM", "Pop & Dance"),
    "v_rock": ("V-Rock", "Rock & Metal"),
    "v_rock_unlockables": ("V-Rock", "Rock & Metal"),
    "emotion": ("Emotion 98.3", "80s & 90s Ballads"),
    "emotion_unlockables": ("Emotion 98.3", "80s & 90s Ballads"),
    "vice_city_fm": ("Vice City FM", "Synth & Pop Classics"),
    "vice_city_fm_unlockables": ("Vice City FM", "Synth & Pop Classics"),
    "vcrr": ("VCRR", "Retro & Classics"),
    "vcrr_hidden": ("VCRR", "Retro & Classics"),
    "vcrr_unlockables": ("VCRR", "Retro & Classics"),
    "honey_fm": ("Honey FM", "R&B & Soul"),
    "honey_fm_unlockables": ("Honey FM", "R&B & Soul"),
    "dirty_south_classics": ("Dirty South Classics", "Southern Hip-Hop"),
    "the_chamber": ("The Chamber", "Hip-Hop & Rap"),
    "the_chamber_unlockables": ("The Chamber", "Hip-Hop & Rap"),
    "cocoteo_fm": ("Cocoteo FM", "Reggaeton & Latin Urban"),
    "cocoteo_fm_unlockables": ("Cocoteo FM", "Reggaeton & Latin Urban"),
    "radio_la_ola": ("Radio La Ola", "Latin Hits & Salsa"),
    "back_country_radio": ("Back Country Radio", "Country & Americana"),
    "gloriana_blues_radio": ("Gloriana Blues", "Blues & Country Soul"),
    "leonida_jazz_radio": ("Leonida Jazz Radio", "Jazz & Fusion"),
    "symphony_fm": ("Symphony FM", "Classical & Orchestral"),
    "symphony_fm_unlockables": ("Symphony FM", "Classical & Orchestral"),
    "stockyard_fm": ("Stockyard FM", "Alt Rock & Indie"),
    "stockyard_fm_unlockables": ("Stockyard FM", "Alt Rock & Indie"),
    "kaleidoscope_fm": ("Kaleidoscope FM", "Electronic & Psychedelic"),
    "circoloco": ("CircoLoco Radio", "Club & House"),
    "wwfm": ("Worldwide FM", "Global & Eclectic"),
    "wwfm_hidden": ("Worldwide FM", "Global & Eclectic"),
    "radio_on_u": ("On-U Sound", "Dub & Reggae"),
    "radio_on_u_hidden": ("On-U Sound", "Dub & Reggae"),
    "african": ("Afrobeats & Highlife", "Afrobeats"),
    "haitian_mixtape": ("Haitian Mixtape", "Kompa & Caribbean"),
    "haitian_mixtape_hidden": ("Haitian Mixtape", "Kompa & Caribbean"),
    "club_joh_tracks": ("Club & Nightlife", "Club Mixes"),
    "dj_mixes_giorgios_apartment": ("DJ Mixes", "Electronic Mixes"),
    "rusty_anchor_jukebox": ("Rusty Anchor Jukebox", "Jukebox Favorites"),
    "podcast_final_act": ("Final Act Podcast", "Podcast"),
    "podcast_fmm": ("FMM Podcast", "Podcast"),
    "podcast_safetrap": ("The Safe Trap Podcast", "Podcast"),
}

CANONICAL_STATION_ID = {
    "flash_fm_unlockables": "flash_fm",
    "v_rock_unlockables": "v_rock",
    "emotion_unlockables": "emotion",
    "vice_city_fm_unlockables": "vice_city_fm",
    "vcrr_hidden": "vcrr",
    "vcrr_unlockables": "vcrr",
    "honey_fm_unlockables": "honey_fm",
    "the_chamber_unlockables": "the_chamber",
    "cocoteo_fm_unlockables": "cocoteo_fm",
    "symphony_fm_unlockables": "symphony_fm",
    "stockyard_fm_unlockables": "stockyard_fm",
    "wwfm_hidden": "wwfm",
    "radio_on_u_hidden": "radio_on_u",
    "haitian_mixtape_hidden": "haitian_mixtape",
}

SKIP_KEYWORDS = (
    "ident", "djbanter", "djwelcome", "musicbeds", "djdodoreference",
    "skippermcd", "tapin", "djspeech", "mono_solo", "jingle", "bumper",
    "stinger", "_id_", "_ad_", "commercial", "weather_", "news_",
    "caller", "talk_", "promo_", "station_id", "_bed", "sweep",
)

# Manual curated alias overrides for stems with typos or prefixed artists in AWCs
STEM_ALIASES = {
    "robyn_show_me_love": ("Show Me Love", "ROBYN"),
    "unwitten": ("Unwritten", "NATASHA BEDINGFIELD"),
    "fastlove": ("Fastlove", "GEORGE MICHAEL"),
    "stop_draggin_my_heart": ("Stop Draggin' My Heart Around", "STEVIE NICKS & TOM PETTY"),
    "damn_it_feels_good": ("Damn It Feels Good to Be a Gangsta", "GETO BOYS"),
    "slow_motion_dsc": ("Slow Motion", "JUVENILE FT. SOULJA SLIM"),
}


def joaat(s: str) -> int:
    h = 0
    for c in s.lower().encode("ascii", "ignore"):
        h = (h + c) & 0xFFFFFFFF
        h = (h + ((h << 10) & 0xFFFFFFFF)) & 0xFFFFFFFF
        h ^= (h >> 6)
    h = (h + ((h << 3) & 0xFFFFFFFF)) & 0xFFFFFFFF
    h ^= (h >> 11)
    h = (h + ((h << 15) & 0xFFFFFFFF)) & 0xFFFFFFFF
    return h


def norm(s: str) -> str:
    return re.sub(r"[^a-z0-9]", "", s.lower())


def clean_field(s: str) -> str:
    # Fix double-encoded UTF-8 if present in extracted strings
    try:
        fixed = s.encode("latin1").decode("utf-8")
        if fixed:
            s = fixed
    except Exception:
        pass
    return s.replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()


def nice_title(stem: str) -> str:
    s = re.sub(r"^(?:vrock|flashfm|dsc|vcrr|honey|cocoteo|symphony|emotion)_+", "", stem)
    words = [w for w in s.split("_") if w]
    if not words:
        return stem
    return " ".join(w.capitalize() if not w.isupper() else w for w in words)


def main():
    os.makedirs(ASSETS_DIR, exist_ok=True)
    tj_path = os.path.join(PROBE_DIR, "trackid", "data.rpf", "data", "lang", "american_final.rpf", "trackid.zldbmt.json")
    dat54_path = os.path.join(PROBE_DIR, "aud_meta", "audio.rpf", "core.metadata.rpf", "eea904bacae41bbe.bin")

    if not os.path.exists(tj_path):
        subprocess.run([VICERPF, "--names", NAMES_TXT, "convert", "-o", os.path.join(PROBE_DIR, "trackid"),
                        f"{GAME_DIR}\\data.rpf/data/lang/american_final.rpf/trackid.zldbmt"], check=True)
    if not os.path.exists(dat54_path):
        subprocess.run([VICERPF, "--names", NAMES_TXT, "extract", "-o", os.path.join(PROBE_DIR, "aud_meta"),
                        f"{GAME_DIR}\\audio.rpf/core.metadata.rpf"], check=True)

    with open(tj_path, encoding="utf-8") as f:
        tj = json.load(f)
    with open(dat54_path, "rb") as f:
        dat54 = f.read()

    # Decode TrackID -> (title, artist)
    track_by_norm = {}
    all_tracks = []
    for i in range(1, 50000):
        hs = f"0x{joaat(f'{i}S'):08X}"
        ha = f"0x{joaat(f'{i}A'):08X}"
        if hs in tj or ha in tj:
            title = clean_field(tj.get(hs, ""))
            artist = clean_field(tj.get(ha, ""))
            if not title:
                continue
            nt = norm(title)
            all_tracks.append((i, title, artist, nt))
            track_by_norm.setdefault(nt, []).append((i, title, artist))

    print(f"Loaded {len(all_tracks)} official TrackID entries.")

    def lookup_duration_ms(stem: str) -> int:
        pat = struct.pack("<I", joaat(stem))
        pos = 0
        best = 0
        while True:
            idx = dat54.find(pat, pos)
            if idx < 0:
                break
            if idx >= 16:
                dur = struct.unpack_from("<I", dat54, idx - 16)[0]
                if 5000 <= dur <= 7200000:
                    best = max(best, dur)
            pos = idx + 1
        return best

    def match_metadata(stem: str, station_name: str):
        if stem in STEM_ALIASES:
            return STEM_ALIASES[stem]
        ns = norm(stem)
        # 1. Exact normalized title match
        if ns in track_by_norm:
            _, t, a = track_by_norm[ns][0]
            return t, (a or station_name)
        # 2. Stem without trailing station suffix (e.g. _dsc, _edit, _2)
        trimmed = re.sub(r"_(?:dsc|vrock|flash|edit|clean|radio|mix)$", "", stem)
        nt = norm(trimmed)
        if nt in track_by_norm:
            _, t, a = track_by_norm[nt][0]
            return t, (a or station_name)
        # 3. Substring containment when unambiguous (>= 7 chars)
        if len(ns) >= 7:
            cands = [x for x in all_tracks if len(x[3]) >= 7 and (x[3] == ns or (len(ns) >= 9 and ns in x[3]) or (len(x[3]) >= 9 and x[3] in ns))]
            if len(cands) == 1:
                _, t, a, _ = cands[0]
                return t, (a or station_name)
        return nice_title(stem), station_name

    rows = []
    seen_keys = set()
    station_counts = {}

    for rpf_suffix, (disp_name, genre) in STATION_INFO.items():
        canon_id = CANONICAL_STATION_ID.get(rpf_suffix, rpf_suffix)
        awc_rpf = f"core.radiostation.{rpf_suffix}.rpf"
        full_rpf = f"{GAME_DIR}\\audio.rpf/sfx/{awc_rpf}"
        res = subprocess.run([VICERPF, "--names", NAMES_TXT, "ls", full_rpf],
                             capture_output=True, text=True)
        if res.returncode != 0:
            continue
        for line in res.stdout.splitlines():
            p = line.strip()
            if not p.endswith(".awc"):
                continue
            awc_file = p.split("/")[-1]
            stem = awc_file[:-4]
            low = stem.lower()
            if any(kw in low for kw in SKIP_KEYWORDS):
                continue
            # Filter numbered chatter clips like xyz_01, xyz_19 etc unless known song/episode
            if re.search(r"_(?:0[1-9]|[1-9][0-9])$", low) and "podcast" not in rpf_suffix and "dj_mixes" not in rpf_suffix and "episode" not in low:
                # Keep if it has an exact TrackID match or duration >= 60s
                dur = lookup_duration_ms(stem)
                if norm(stem) not in track_by_norm and dur < 60000:
                    continue
            else:
                dur = lookup_duration_ms(stem)

            # Skip short stingers / clips under 35s
            if dur > 0 and dur < 35000 and norm(stem) not in track_by_norm:
                continue

            if dur == 0:
                dur = 195000  # Fallback ~3:15 if unnamed in dat54 (updated on real decode)

            title, artist = match_metadata(stem, disp_name)
            # Strip trailing feat variants only if duplicate
            dedup_key = (canon_id, norm(title), awc_file)
            if dedup_key in seen_keys:
                continue
            seen_keys.add(dedup_key)

            rows.append({
                "station_id": canon_id,
                "station_name": disp_name,
                "genre": genre,
                "title": clean_field(title),
                "artist": clean_field(artist),
                "duration_ms": dur,
                "awc_rpf": awc_rpf,
                "awc_name": awc_file,
            })
            station_counts[disp_name] = station_counts.get(disp_name, 0) + 1

    # Sort cleanly by station name then title
    rows.sort(key=lambda r: (r["station_name"].lower(), r["title"].lower()))

    with open(OUT_TSV, "w", encoding="utf-8", newline="\n") as f:
        f.write("id\tstation_id\tstation_name\tgenre\ttitle\tartist\tduration_ms\tawc_rpf\tawc_name\n")
        for idx, r in enumerate(rows, 1):
            f.write(
                f"{idx}\t{r['station_id']}\t{r['station_name']}\t{r['genre']}\t"
                f"{r['title']}\t{r['artist']}\t{r['duration_ms']}\t{r['awc_rpf']}\t{r['awc_name']}\n"
            )

    print(f"\nWrote {len(rows)} tracks across {len(station_counts)} stations to {OUT_TSV}")
    for k, v in sorted(station_counts.items(), key=lambda x: -x[1]):
        print(f"  {k:28s}: {v:3d} tracks")


if __name__ == "__main__":
    main()
