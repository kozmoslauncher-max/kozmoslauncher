#!/usr/bin/env bash
set -euo pipefail

KOZMOS_ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
CONF_FILE="${XDG_CONFIG_HOME:-$HOME/.config}/kozmos-linux/kozmos.conf"

usage() {
    cat <<'EOF'
Kullanim: ./kozmos-baslat.sh [secenekler]
  --setup         Kurulum sihirbazini (kozmos-kur.sh) yeniden acar
  --prepare       Oyun acmadan shader/pipeline hazirligi calistirir
  --dry-run       Oyunu baslatmadan import/ortam kontrolu yapar
  --print-env     Uretilen cevre degiskenlerini ve komutu yazdirir
  --series-s      Xbox Series S profilini zorlar (8 GB VRAM icin onerilir)
  --series-x      Xbox Series X profilini zorlar
  --res WxH       Cozunurlugu degistirir (orn. --res 1280x720)
  --fps N         Temel FPS tavanini zorlar (30/40/60/120; yoksa F10 canli kalir)
  --mode M        Profil secimi: akicilik | kalite
  --fg MODE       Kare Olusturma: off | 2x | 3x | 4x | 5x | 6x (5x/6x NVIDIA MFG)
  --fg-on         Frame Generation acar
  --fg-off        Frame Generation kapatir
  --online        FasterMP / SixM cok oyunculu istemciyle baslatir (beyaz-liste korumali)
  --no-mods       ViceHook / KozmosMenu / KozmosKeys olmadan baslatir
  --no-tr         Turkce altyazi kancasini (winmm) gecici kapatir
  -h, --help      Bu yardim mesajini gosterir
EOF
}

if [[ ! -f $CONF_FILE ]]; then
    echo "Henuz yapilandirma yok, kurulum sihirbazi aciliyor..."
    exec bash "$KOZMOS_ROOT/kozmos-kur.sh"
fi

# shellcheck disable=SC1090
source "$CONF_FILE"

MODE="play"
PRINT_ENV=0
ENABLE_MODS=1
ENABLE_ONLINE=0
ENABLE_TR="${SUBTITLES:-1}"
PROFILE_MODE="${PROFILE_MODE:-akicilik}"
FRAME_RATE="${FRAME_RATE:-}"
CLI_FG=""

while (($#)); do
    case "$1" in
        --setup)     exec bash "$KOZMOS_ROOT/kozmos-kur.sh" ;;
        --prepare)   MODE="prepare" ;;
        --dry-run)   MODE="dry-run" ;;
        --print-env) PRINT_ENV=1 ;;
        --series-s)  CONSOLE="series-s" ;;
        --series-x)  CONSOLE="series-x" ;;
        --res)       shift; RESOLUTION="${1:?--res icin WxH degeri gerekli}" ;;
        --fps)       shift; FRAME_RATE="${1:?--fps icin sayi gerekli}" ;;
        --mode)      shift; PROFILE_MODE="${1:?--mode icin akicilik veya kalite gerekli}" ;;
        --fg)        shift; CLI_FG="${1:?--fg icin off|2x|3x|4x|5x|6x gerekli}" ;;
        --fg-on)     CLI_FG="auto"; FRAME_GEN="auto" ;;
        --fg-off)    CLI_FG="off"; FRAME_GEN="off" ;;
        --online)    ENABLE_ONLINE=1 ;;
        --no-mods)   ENABLE_MODS=0 ;;
        --no-tr)     ENABLE_TR=0 ;;
        -h|--help)   usage; exit 0 ;;
        *)           echo "Bilinmeyen secenek: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [[ -n ${PROTONPATH:-} ]]; then
    export PROTONPATH
fi

# Kozmos & Motor Ortam Degiskenleri
KZ_DIL_INI=""
if [[ -f "$KOZMOS_ROOT/kozmos/kozmos.ini" ]]; then
    KZ_DIL_INI=$(grep -iE '^[[:space:]]*dil[[:space:]]*=' "$KOZMOS_ROOT/kozmos/kozmos.ini" | tail -n1 | cut -d= -f2- | tr -d '[:space:]' | tr '[:upper:]' '[:lower:]' || true)
fi
export KOZMOS_DIL="${KZ_DIL_INI:-${KOZMOS_DIL:-${DIL:-tr-tr}}}"
export KOZMOS_AYAR_TUSU="${KOZMOS_AYAR_TUSU:-f10}"
KZ_SURUM_RAW=$(head -n1 "$KOZMOS_ROOT/kozmos-surum.txt" 2>/dev/null | tr -d '[:space:]' | sed 's/^[vV]//' || true)
export KOZMOS_SURUM="v${KZ_SURUM_RAW:-1.2.0}"
export LARP_RESOLUTION="${RESOLUTION:-1600x900}"
export LARP_PROMPTS="keys"
export LARP_TRAINER="1"
export LARP_AIM_VIGNETTE="0"
export LARP_DARK_EDGES="0"
export LARP_RAIN_FIX="${LARP_RAIN_FIX:-0}"
export LARP_RAY_RECONSTRUCTION="0"
export LARP_MOTION_BLUR="0"
export LARP_ALLOCATOR_RESETS="${LARP_ALLOCATOR_RESETS:-1}"
export LARP_DSTORAGE_BARRIER_PRIO="${LARP_DSTORAGE_BARRIER_PRIO:-1}"
export LARP_DSTORAGE_SHIELD="${LARP_DSTORAGE_SHIELD:-1}"
export LARP_MOUSE_RAW_BATCH="${LARP_MOUSE_RAW_BATCH:-1}"
export LARP_DSTORAGE_TOPOLOGY_V2="${LARP_DSTORAGE_TOPOLOGY_V2:-1}"
export LARP_DSTORAGE_STARVATION_GUARD="${LARP_DSTORAGE_STARVATION_GUARD:-1}"
if [[ -d $KOZMOS_ROOT/shader-replace ]]; then
    export LARP_SHADER_REPLACE="${LARP_SHADER_REPLACE:-$KOZMOS_ROOT/shader-replace}"
fi

# Eski settings.ini icinde 75/90/100/110 FPS degeri kaldiysa 120'ye normalize et
SETTINGS_INI="${XDG_DATA_HOME:-$HOME/.local/share}/vodka/7952987A/settings.ini"
if [[ -f $SETTINGS_INI ]]; then
    sed -i -E 's/^([[:space:]]*frame_rate[[:space:]]*=[[:space:]]*)(75|90|100|110)([[:space:]]*)$/\1120\3/' "$SETTINGS_INI" || true
fi

# v1.1.3 tek seferlik migrasyon: Polis Modu varsayilan kapali (F3 ile canli acilir), 3x-6x FG -> 2x, VRS kapali
V113_FLAG="${XDG_CONFIG_HOME:-$HOME/.config}/kozmos-linux/v113-clean.ok"
if [[ ! -f $V113_FLAG ]]; then
    mkdir -p -- "$KOZMOS_ROOT/kozmos/state" "$(dirname "$V113_FLAG")"
    MT_INI="$KOZMOS_ROOT/kozmos/state/mod-toggles.ini"
    if [[ -f $MT_INI ]]; then
        grep -qiE '^police=' "$MT_INI" && sed -i -E 's|^police=.*|police=0|I' "$MT_INI" || printf 'police=0\n' >> "$MT_INI"
        grep -qiE '^vehicles=' "$MT_INI" && sed -i -E 's|^vehicles=.*|vehicles=0|I' "$MT_INI" || printf 'vehicles=0\n' >> "$MT_INI"
    else
        printf '[Mods]\npolice=0\nvehicles=0\ndublaj=1\naltyazi=1\nmenu=1\nspotify=1\ncoop=1\nkeys=1\n' > "$MT_INI"
    fi
    if [[ -f $SETTINGS_INI ]]; then
        sed -i -E 's/^([[:space:]]*frame_generation[[:space:]]*=[[:space:]]*)(3x|4x|5x|6x)([[:space:]]*)$/\12x\3/' "$SETTINGS_INI" || true
        if grep -qiE '^[[:space:]]*vrs_enabled[[:space:]]*=' "$SETTINGS_INI"; then
            sed -i -E 's/^([[:space:]]*vrs_enabled[[:space:]]*=[[:space:]]*)(default|on)([[:space:]]*)$/\1off\3/' "$SETTINGS_INI" || true
        else
            printf '\nvrs_enabled = off\n' >> "$SETTINGS_INI"
        fi
    fi
    printf 'ok\n' > "$V113_FLAG"
fi

if [[ ${EFFECTS:-off} == "off" ]]; then
    export LARP_DEPTH_OF_FIELD="0"
    export LARP_HEAT_HAZE="0"
    export LARP_VIGNETTE="0"
fi

if [[ -n ${HOST_RAM_FLOOR_MB:-} && ${HOST_RAM_FLOOR_MB} != "0" ]]; then
    export LARP_HOST_RAM_FLOOR_MB="$HOST_RAM_FLOOR_MB"
fi

cpu_threads=$(nproc 2>/dev/null || echo 16)
mem_kb=$(awk '/MemTotal/{print $2}' /proc/meminfo 2>/dev/null || echo 0)
if (( mem_kb > 0 && mem_kb <= 18350080 )); then
    export LARP_PRELOAD_NO_DEPTH="${LARP_PRELOAD_NO_DEPTH:-shadows}"
    if (( mem_kb <= 14680064 )); then
        export LARP_ADAPTIVE_MIP_LIMITS="${LARP_ADAPTIVE_MIP_LIMITS:-1}"
    fi
elif [[ ${CONSOLE:-} == "series-s" ]]; then
    export LARP_ADAPTIVE_MIP_LIMITS="${LARP_ADAPTIVE_MIP_LIMITS:-1}"
fi
if (( cpu_threads <= 8 )); then
    export LARP_IN_WORLD_PIPELINE_WORKERS="${LARP_IN_WORLD_PIPELINE_WORKERS:-2}"
    export LARP_THIN_LARGEST_FIRST="${LARP_THIN_LARGEST_FIRST:-1}"
elif (( cpu_threads <= 12 )); then
    export LARP_THIN_THREADS="${LARP_THIN_THREADS:-4}"
    export LARP_IN_WORLD_PIPELINE_WORKERS="${LARP_IN_WORLD_PIPELINE_WORKERS:-2}"
    export LARP_THIN_LARGEST_FIRST="${LARP_THIN_LARGEST_FIRST:-1}"
fi
if (( cpu_threads >= 10 && mem_kb >= 16777216 )); then
    export LARP_DSTORAGE_WORKERS="${LARP_DSTORAGE_WORKERS:-4}"
elif (( cpu_threads > 12 )); then
    export LARP_IN_WORLD_PIPELINE_WORKERS="${LARP_IN_WORLD_PIPELINE_WORKERS:-3}"
fi

if [[ -n ${WORKERS:-} && ${WORKERS} != "auto" ]]; then
    export LARP_SUBRENDER_WORKERS="$WORKERS"
    export LARP_PIPELINE_WORKERS="$WORKERS"
fi

IS_AMD=0
IS_NVIDIA=0
IS_RTX50=0
if command -v lspci >/dev/null 2>&1; then
    GPU_LINE=$(lspci 2>/dev/null | grep -iE 'VGA|3D|Display' || true)
    if echo "$GPU_LINE" | grep -qiE 'NVIDIA|GeForce|RTX'; then
        IS_NVIDIA=1
        if echo "$GPU_LINE" | grep -qiE 'RTX[[:space:]]*50'; then IS_RTX50=1; fi
    elif echo "$GPU_LINE" | grep -qiE 'AMD|Radeon'; then
        IS_AMD=1
    fi
fi

# F10 canli FPS siniri icin varsayilan olarak LARP_FRAME_RATE ayarlanmaz; yalniz --fps verilirse zorlanir
if [[ -n $FRAME_RATE && $FRAME_RATE =~ ^[0-9]+$ ]]; then
    export LARP_FRAME_RATE="$FRAME_RATE"
fi

if (( IS_NVIDIA )); then
    export LARP_DLSS_PRESET="${LARP_DLSS_PRESET:-K}"
    if [[ -d $KOZMOS_ROOT/dlss ]]; then export LARP_DLSS_PATH="${LARP_DLSS_PATH:-$KOZMOS_ROOT/dlss}"; fi
    if [[ -d $KOZMOS_ROOT/streamline ]]; then export LARP_STREAMLINE_DIR="${LARP_STREAMLINE_DIR:-$KOZMOS_ROOT/streamline}"; fi

    fg_fixed=0
    fg_req="${CLI_FG,,}"
    fg_ini=""
    if [[ -f $SETTINGS_INI ]]; then
        fg_ini=$(grep -iE '^[[:space:]]*frame_generation[[:space:]]*=' "$SETTINGS_INI" | tail -n1 | cut -d= -f2- | tr -d '[:space:]' | tr '[:upper:]' '[:lower:]' || true)
    fi
    eff_fg="$fg_req"
    if [[ -z $eff_fg ]]; then eff_fg="$fg_ini"; fi
    if [[ $eff_fg == "auto" ]]; then eff_fg="2x"; fi
    if [[ $eff_fg == "5x" ]]; then fg_fixed=5; elif [[ $eff_fg == "6x" ]]; then fg_fixed=6; fi

    MFG_DLL="$KOZMOS_ROOT/mfg/MFGUnlocker.dll"
    if [[ -f $MFG_DLL && $IS_RTX50 == 0 && ($eff_fg == "3x" || $eff_fg == "4x" || $eff_fg == "5x" || $eff_fg == "6x") ]]; then
        cat > "$KOZMOS_ROOT/RTX40MFG-UI.ini" <<'EOF'
[Overlay]
FirstLaunchMenuShown=1
ToggleKey=254
MenuOnOutputFrames=0
EOF
        if (( fg_fixed >= 5 )); then
            printf '[RTXMFG]\nFollowGameMode=0\n' > "$KOZMOS_ROOT/RTXMFG-UI.ini"
            printf '{"followGame":false,"mode":"fixed","multiplier":%d,"dynamicTargetFrameRate":0,"dlssgPreset":0,"dlssgDefaults":1,"vsyncMode":0,"reflexFrameLimitFps":0,"generatedOnlyDebug":false,"intervalLogging":false,"version":13}\n' "$fg_fixed" > "$KOZMOS_ROOT/RTXMFG-Universal.json"
            export LARP_FRAME_GENERATION="4x"
            export LARP_FRAME_GENERATOR="dlss"
            unset LARP_VSYNC
        else
            printf '[RTXMFG]\nFollowGameMode=1\n' > "$KOZMOS_ROOT/RTXMFG-UI.ini"
            printf '{"followGame":true,"mode":"game","multiplier":0,"dynamicTargetFrameRate":0,"dlssgPreset":0,"dlssgDefaults":1,"vsyncMode":0,"reflexFrameLimitFps":0,"generatedOnlyDebug":false,"intervalLogging":false,"version":13}\n' > "$KOZMOS_ROOT/RTXMFG-Universal.json"
        fi
        export LARP_MFG_UNLOCKER="$MFG_DLL"
    else
        unset LARP_MFG_UNLOCKER || true
        if (( fg_fixed >= 5 )); then
            export LARP_FRAME_GENERATION="4x"
            export LARP_FRAME_GENERATOR="dlss"
            unset LARP_VSYNC
        fi
    fi

    if [[ -n $CLI_FG ]]; then
        if [[ $fg_req == "off" ]]; then
            export LARP_FRAME_GENERATION="off"
        elif [[ $fg_req == "auto" ]]; then
            export LARP_FRAME_GENERATION="2x"
            export LARP_FRAME_GENERATOR="dlss"
            unset LARP_VSYNC
        elif [[ $fg_req == "2x" || $fg_req == "3x" || $fg_req == "4x" ]]; then
            export LARP_FRAME_GENERATION="$fg_req"
            export LARP_FRAME_GENERATOR="dlss"
            unset LARP_VSYNC
        fi
    fi
elif (( IS_AMD )); then
    unset LARP_DLSS_PATH LARP_STREAMLINE_DIR LARP_MFG_UNLOCKER LARP_REFLEX LARP_DLSS_PRESET LARP_DLSS_INT8 || true
    if echo "${GPU_LINE:-}" | grep -qiE 'RX[[:space:]]*7[0-9]{3}'; then
        export LARP_AMD_GLASS_PREPASS="${LARP_AMD_GLASS_PREPASS:-1}"
    else
        export LARP_AMD_GLASS_PREPASS="${LARP_AMD_GLASS_PREPASS:-0}"
    fi
    export LARP_ALIAS_SHARE="${LARP_ALIAS_SHARE:-1}"
    export LARP_KILLS_GO_ON="${LARP_KILLS_GO_ON:-rdna-exclusions}"
    if [[ -d $KOZMOS_ROOT/xess ]]; then export LARP_XESS_PATH="${LARP_XESS_PATH:-$KOZMOS_ROOT/xess}"; fi
    if [[ -n $CLI_FG ]]; then
        if [[ ${CLI_FG,,} == "off" ]]; then
            export LARP_FRAME_GENERATION="off"
        else
            export LARP_FRAME_GENERATION="2x"
            export LARP_FRAME_GENERATOR="xess"
            unset LARP_VSYNC
        fi
    fi
else
    if [[ -n $CLI_FG && ${CLI_FG,,} == "off" ]]; then
        export LARP_FRAME_GENERATION="off"
    fi
fi

if [[ ${FSR:-on} == "on" && -f $KOZMOS_ROOT/fsr/amd_fidelityfx_loader_dx12.dll ]]; then
    export LARP_FSR_PATH="$KOZMOS_ROOT/fsr"
fi

ONLINE_CLIENT_DIR="$KOZMOS_ROOT/online/client"
ONLINE_ACTIVATED=0
restore_singleplayer_mods() {
    local mods_dir="$KOZMOS_ROOT/mods"
    [[ -d $mods_dir ]] || return 0
    rm -f -- "$mods_dir/sixm.dll" "$mods_dir/sixm_host.dll"
    unset SIXM_LAUNCH_JOIN VODKA_PLAY_ONLINE || true
    local f orig
    for f in "$mods_dir"/*.online_hold; do
        [[ -e $f ]] || continue
        orig="${f%.online_hold}"
        if [[ ! -e $orig ]]; then
            mv -f -- "$f" "$orig"
        fi
    done
}

if [[ $ENABLE_ONLINE == 1 ]]; then
    if [[ ! -f $ONLINE_CLIENT_DIR/sixm.dll || ! -f $ONLINE_CLIENT_DIR/sixm_host.dll ]]; then
        echo "[HATA] FasterMP istemci dosyalari bulunamadi: $ONLINE_CLIENT_DIR" >&2
        exit 1
    fi
    mkdir -p -- "$KOZMOS_ROOT/mods"
    for f in "$KOZMOS_ROOT/mods"/*.asi "$KOZMOS_ROOT/mods"/*.dll; do
        [[ -e $f ]] || continue
        base="${f##*/}"
        case "${base,,}" in
            sixm.dll|sixm_host.dll|vicehook.dll|kozmoskeys.asi) ;;
            *) mv -f -- "$f" "$f.online_hold" ;;
        esac
    done
    cp -f -- "$ONLINE_CLIENT_DIR/sixm.dll" "$KOZMOS_ROOT/mods/sixm.dll"
    cp -f -- "$ONLINE_CLIENT_DIR/sixm_host.dll" "$KOZMOS_ROOT/mods/sixm_host.dll"
    export VODKA_PLAY_ONLINE=1
    if [[ -n ${KOZMOS_ONLINE_JOIN_ADDR:-} ]]; then
        mkdir -p -- "${XDG_DATA_HOME:-$HOME/.local/share}/larp/mods-data/sixm"
        printf '%s c11f56ac47a6b9a7fcfc720a1c54e33e8a098c8941aa63c6802243cfe547fca8 any\n' "$KOZMOS_ONLINE_JOIN_ADDR" > "${XDG_DATA_HOME:-$HOME/.local/share}/larp/mods-data/sixm/launch-join.txt"
        printf 'free' > "${XDG_DATA_HOME:-$HOME/.local/share}/larp/mods-data/sixm/start-mode.txt"
        export SIXM_LAUNCH_JOIN=1
    fi
    ONLINE_ACTIVATED=1
    trap 'restore_singleplayer_mods' EXIT INT TERM
else
    restore_singleplayer_mods
fi

if [[ $ENABLE_MODS == 1 && -d $KOZMOS_ROOT/mods ]]; then
    export LARP_MODS_DIR="$KOZMOS_ROOT/mods"
fi

BINDING_INI="$KOZMOS_ROOT/bindings/kozmos-ozel.ini"
if [[ -f $BINDING_INI ]]; then
    if grep -qiE '^VehicleAutoCenter[[:space:]]*=' "$BINDING_INI"; then
        sed -i -E 's|^VehicleAutoCenter[[:space:]]*=.*|VehicleAutoCenter = off|I' "$BINDING_INI"
    fi
    export LARP_MNK_BINDINGS="$BINDING_INI"
fi

# Turkce altyazi kancasi (winmm.dll + tr_yama/tr_yama.ini)
TR_INI="$KOZMOS_ROOT/tr_yama/tr_yama.ini"
if [[ $ENABLE_TR == 1 && -f $KOZMOS_ROOT/winmm.dll ]]; then
    if [[ -f $TR_INI ]]; then
        sed -i -E 's|^enabled[[:space:]]*=.*|enabled = 1|I' "$TR_INI"
    fi
    export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:+$WINEDLLOVERRIDES;}winmm=n,b"
elif [[ -f $TR_INI ]]; then
    sed -i -E 's|^enabled[[:space:]]*=.*|enabled = 0|I' "$TR_INI"
fi

# Opsiyonel Dublaj RPF klasorunu Pressure Vessel konteynerina ac
if [[ -n ${RPF_DIR:-} && -d ${RPF_DIR:-} ]]; then
    case ":${PRESSURE_VESSEL_FILESYSTEMS_RW:-}:" in
        *":$RPF_DIR:"*) ;;
        *) export PRESSURE_VESSEL_FILESYSTEMS_RW="${PRESSURE_VESSEL_FILESYSTEMS_RW:+$PRESSURE_VESSEL_FILESYSTEMS_RW:}$RPF_DIR" ;;
    esac
fi

run_args=()
if ((PRINT_ENV)); then run_args+=(--print-env); fi

if [[ $MODE == "prepare" ]]; then
    exec bash "$KOZMOS_ROOT/linux/run.sh" "${run_args[@]}" --prepare "${PREPARE_MODE:-balanced}" "$GAME_DIR"
fi

if [[ $MODE == "dry-run" ]]; then
    run_args+=(--dry-run)
fi

set +e
bash "$KOZMOS_ROOT/linux/run.sh" "${run_args[@]}" "$GAME_DIR" -- --console "${CONSOLE:-series-s}" -- -skipToIIS
rc=$?
set -e

if ((!PRINT_ENV)); then
    echo ""
    echo "Kozmos kapandi (cikis kodu: $rc)."
    echo "Detayli log dosyasi: ${XDG_CACHE_HOME:-$HOME/.cache}/vodka/last-run.log"
fi
exit "$rc"
