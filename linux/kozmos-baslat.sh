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
  --fg-on         FSR Frame Generation (2x) acar
  --fg-off        FSR Frame Generation kapatir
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

while (($#)); do
    case "$1" in
        --setup)     exec bash "$KOZMOS_ROOT/kozmos-kur.sh" ;;
        --prepare)   MODE="prepare" ;;
        --dry-run)   MODE="dry-run" ;;
        --print-env) PRINT_ENV=1 ;;
        --series-s)  CONSOLE="series-s" ;;
        --series-x)  CONSOLE="series-x" ;;
        --res)       shift; RESOLUTION="${1:?--res icin WxH degeri gerekli}" ;;
        --fg-on)     FRAME_GEN="2x" ;;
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
export LARP_ASYNC_COMPUTE="0"
export LARP_SEND_AS_PREPARED="0"
export LARP_AIM_VIGNETTE="0"
export LARP_DARK_EDGES="0"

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
if (( cpu_threads <= 12 )); then
    export LARP_DEFER_LISTS="${LARP_DEFER_LISTS:-0}"
fi

if [[ -n ${WORKERS:-} && ${WORKERS} != "auto" ]]; then
    export LARP_SUBRENDER_WORKERS="$WORKERS"
    export LARP_PIPELINE_WORKERS="$WORKERS"
fi

if command -v lspci >/dev/null 2>&1 && lspci 2>/dev/null | grep -qiE 'VGA|3D|Display' && lspci 2>/dev/null | grep -qiE 'AMD|Radeon'; then
    export LARP_AMD_GLASS_PREPASS="${LARP_AMD_GLASS_PREPASS:-0}"
    export LARP_ALIAS_SHARE="${LARP_ALIAS_SHARE:-1}"
    export LARP_KILLS_GO_ON="${LARP_KILLS_GO_ON:-rdna-exclusions}"
fi

if [[ ${FRAME_GEN:-off} == "2x" ]]; then
    export LARP_FRAME_GENERATION="2x"
    export LARP_FRAME_GENERATOR="fsr"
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
