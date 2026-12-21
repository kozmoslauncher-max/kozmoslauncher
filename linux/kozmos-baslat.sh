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
  --fps N         Temel FPS tavanini ayarlar (60 ustunde LARP_FRAME_RATE acar)
  --mode M        Profil secimi: akicilik | kalite
  --fg-on         Frame Generation acar
  --fg-off        Frame Generation kapatir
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
ENABLE_TR="${SUBTITLES:-1}"
PROFILE_MODE="${PROFILE_MODE:-akicilik}"
FRAME_RATE="${FRAME_RATE:-}"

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
        --fg-on)     FRAME_GEN="auto" ;;
        --fg-off)    FRAME_GEN="off" ;;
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
export KOZMOS_DIL="tr-tr"
export KOZMOS_AYAR_TUSU="${KOZMOS_AYAR_TUSU:-f12}"
export LARP_RESOLUTION="${RESOLUTION:-1600x900}"
export LARP_PROMPTS="keys"
export LARP_TRAINER="1"
export LARP_AIM_VIGNETTE="0"
export LARP_DARK_EDGES="0"
export LARP_RAIN_FIX="${LARP_RAIN_FIX:-1}"
export LARP_RAY_RECONSTRUCTION="0"
export LARP_MOTION_BLUR="0"
export LARP_ALLOCATOR_RESETS="${LARP_ALLOCATOR_RESETS:-1}"
export LARP_DSTORAGE_PRIORITY="${LARP_DSTORAGE_PRIORITY:-match}"
export LARP_ADAPTIVE_MIP_LIMITS="${LARP_ADAPTIVE_MIP_LIMITS:-1}"

if [[ ${EFFECTS:-off} == "off" ]]; then
    export LARP_DEPTH_OF_FIELD="0"
    export LARP_HEAT_HAZE="0"
    export LARP_VIGNETTE="0"
fi

if [[ -n ${HOST_RAM_FLOOR_MB:-} && ${HOST_RAM_FLOOR_MB} != "0" ]]; then
    export LARP_HOST_RAM_FLOOR_MB="$HOST_RAM_FLOOR_MB"
    export LARP_DSTORAGE_ZLIB_CAP_MB="${LARP_DSTORAGE_ZLIB_CAP_MB:-4096}"
    export LARP_IN_WORLD_PIPELINE_WORKERS="${LARP_IN_WORLD_PIPELINE_WORKERS:-2}"
fi

cpu_threads=$(nproc 2>/dev/null || echo 16)
if (( cpu_threads <= 8 )); then
    export LARP_IN_WORLD_PIPELINE_WORKERS="${LARP_IN_WORLD_PIPELINE_WORKERS:-2}"
elif (( cpu_threads <= 12 )); then
    export LARP_IN_WORLD_PIPELINE_WORKERS="${LARP_IN_WORLD_PIPELINE_WORKERS:-3}"
fi
if (( cpu_threads >= 12 )); then
    export LARP_DSTORAGE_WORKERS="${LARP_DSTORAGE_WORKERS:-4}"
fi

if [[ -n ${WORKERS:-} && ${WORKERS} != "auto" ]]; then
    export LARP_SUBRENDER_WORKERS="$WORKERS"
    export LARP_PIPELINE_WORKERS="$WORKERS"
fi

IS_AMD=0
IS_NVIDIA=0
if command -v lspci >/dev/null 2>&1; then
    GPU_LINE=$(lspci 2>/dev/null | grep -iE 'VGA|3D|Display' || true)
    if echo "$GPU_LINE" | grep -qiE 'NVIDIA|GeForce|RTX'; then
        IS_NVIDIA=1
    elif echo "$GPU_LINE" | grep -qiE 'AMD|Radeon'; then
        IS_AMD=1
    fi
fi

if [[ -z $FRAME_RATE ]]; then
    if [[ $PROFILE_MODE == "akicilik" ]] && (( cpu_threads >= 12 && IS_NVIDIA == 1 )); then
        FRAME_RATE="120"
    else
        FRAME_RATE="60"
    fi
fi
if [[ $FRAME_RATE =~ ^[0-9]+$ ]] && (( FRAME_RATE > 60 )); then
    export LARP_FRAME_RATE="$FRAME_RATE"
fi

if (( IS_NVIDIA )); then
    export LARP_DLSS_PRESET="${LARP_DLSS_PRESET:-K}"
    if [[ -d $KOZMOS_ROOT/dlss ]]; then export LARP_DLSS_PATH="${LARP_DLSS_PATH:-$KOZMOS_ROOT/dlss}"; fi
    if [[ -d $KOZMOS_ROOT/streamline ]]; then export LARP_STREAMLINE_DIR="${LARP_STREAMLINE_DIR:-$KOZMOS_ROOT/streamline}"; fi
    if [[ ${FRAME_GEN:-auto} == "off" ]]; then
        export LARP_FRAME_GENERATION="off"
    elif [[ $PROFILE_MODE == "kalite" ]]; then
        export LARP_FRAME_GENERATION="${LARP_FRAME_GENERATION:-2x}"
        export LARP_FRAME_GENERATOR="dlss"
    else
        export LARP_FRAME_GENERATION="${LARP_FRAME_GENERATION:-4x}"
        export LARP_FRAME_GENERATOR="dlss"
    fi
elif (( IS_AMD )); then
    if echo "${GPU_LINE:-}" | grep -qiE 'RX[[:space:]]*7[0-9]{3}'; then
        export LARP_AMD_GLASS_PREPASS="${LARP_AMD_GLASS_PREPASS:-1}"
    else
        export LARP_AMD_GLASS_PREPASS="${LARP_AMD_GLASS_PREPASS:-0}"
    fi
    export LARP_ALIAS_SHARE="${LARP_ALIAS_SHARE:-1}"
    export LARP_KILLS_GO_ON="${LARP_KILLS_GO_ON:-rdna-exclusions}"
    if [[ -d $KOZMOS_ROOT/xess ]]; then export LARP_XESS_PATH="${LARP_XESS_PATH:-$KOZMOS_ROOT/xess}"; fi
    if [[ ${FRAME_GEN:-auto} == "off" || $PROFILE_MODE == "kalite" ]]; then
        export LARP_FRAME_GENERATION="off"
    else
        export LARP_FRAME_GENERATION="2x"
        export LARP_FRAME_GENERATOR="xess"
    fi
else
    export LARP_FRAME_GENERATION="off"
fi

if [[ ${FSR:-on} == "on" && -f $KOZMOS_ROOT/fsr/amd_fidelityfx_loader_dx12.dll ]]; then
    export LARP_FSR_PATH="$KOZMOS_ROOT/fsr"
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
