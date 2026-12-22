#!/usr/bin/env bash
set -euo pipefail

KOZMOS_ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
CONF_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/kozmos-linux"
CONF_FILE="$CONF_DIR/kozmos.conf"

# shellcheck source=linux/common.sh
source "$KOZMOS_ROOT/linux/common.sh"

to_wine_path() {
    local p
    p=$(linux_path "$1")
    printf 'Z:%s\n' "${p//\//\\}"
}

normalize_rpf_root() {
    local p="$1"
    p="${p%/}"
    if [[ ${p,,} == */story000.rpf ]]; then p=$(dirname -- "$p"); fi
    if [[ ${p,,} == */story000 ]]; then p=$(dirname -- "$p"); fi
    if [[ ${p,,} == */pack ]]; then p=$(dirname -- "$p"); fi
    printf '%s\n' "$p"
}

upsert_ini_key() {
    local file="$1" key="$2" val="$3"
    mkdir -p -- "$(dirname -- "$file")"
    if [[ ! -f $file ]]; then
        printf '%s=%s\n' "$key" "$val" > "$file"
        return
    fi
    if grep -qiE "^[[:space:]]*${key}[[:space:]]*=" "$file"; then
        python3 - "$file" "$key" "$val" <<'PY' 2>/dev/null || {
import sys, re
p, k, v = sys.argv[1:4]
txt = open(p, 'r', encoding='utf-8', errors='ignore').read()
lines = [re.sub(rf'^\s*{re.escape(k)}\s*=.*$', f'{k}={v}', ln, flags=re.I) for ln in txt.splitlines()]
open(p, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
PY
            sed -i -E "s|^[[:space:]]*${key}[[:space:]]*=.*|${key}=${val}|I" "$file"
        }
    else
        printf '%s=%s\n' "$key" "$val" >> "$file"
    fi
}

echo "============================================================"
echo "  KOZMOS LINUX KURULUM SIHIRBAZI v1.1.1 (CachyOS / Arch / SteamOS)"
echo "  Altyapi: Kozmos Cekirdek 0.8.1-kozmos4 (VODKA v0.8.1, GPL-3.0)"
echo "============================================================"
echo ""

# 1. Sistem & Donanim Taramasi
cpu_model=$(awk -F: '/model name/{gsub(/^[ \t]+/,"",$2); print $2; exit}' /proc/cpuinfo 2>/dev/null || echo "Bilinmiyor")
cpu_threads=$(nproc 2>/dev/null || echo 4)
has_avx2=0
if [[ -r /proc/cpuinfo ]] && grep -qw avx2 /proc/cpuinfo; then has_avx2=1; fi
mem_kb=$(awk '/MemTotal/{print $2}' /proc/meminfo 2>/dev/null || echo 0)
swap_kb=$(awk '/SwapTotal/{print $2}' /proc/meminfo 2>/dev/null || echo 0)
mem_gb=$(( (mem_kb + 524288) / 1048576 ))
swap_gb=$(( (swap_kb + 524288) / 1048576 ))
root_fstype=$(stat -f -c %T / 2>/dev/null || echo "unknown")

gpu_name="Bilinmiyor"
if command -v lspci >/dev/null 2>&1; then
    gpu_name=$(lspci 2>/dev/null | awk -F': ' '/VGA|3D|Display/{print $2; exit}' || echo "Bilinmiyor")
fi

echo "[1/6] Donanim Ozeti:"
echo "  CPU        : $cpu_model ($cpu_threads izlek, AVX2=$([[ $has_avx2 == 1 ]] && echo VAR || echo YOK))"
echo "  GPU        : $gpu_name"
echo "  RAM / Swap : ${mem_gb} GB RAM  |  ${swap_gb} GB Swap  (Dosya sistemi: $root_fstype)"

if [[ $has_avx2 != 1 ]]; then
    echo ""
    echo "[HATA] Bu cekirdek AVX2 (x86-64-v3) destekli islemci gerektirir."
    exit 1
fi

# 2. Gerekli Araclar & Proton Kontrolu
echo ""
echo "[2/6] Bagimlilik ve Proton Kontrolu:"
missing=()
for bin_req in umu-run cabextract curl vulkaninfo sha256sum; do
    if ! command -v "$bin_req" >/dev/null 2>&1; then
        missing+=("$bin_req")
    fi
done

if ((${#missing[@]} > 0)); then
    echo "  [EKSIK ARACLAR]: ${missing[*]}"
    echo "  CachyOS / Arch icin kurulum komutu:"
    echo "    sudo pacman -S --needed cabextract curl vulkan-tools umu-launcher"
    echo "    (umu-launcher resmi depoda yoksa: paru -S umu-launcher)"
    echo "  Debian / Ubuntu icin:"
    echo "    sudo apt install -y cabextract curl vulkan-tools coreutils"
    echo ""
    read -r -p "Devam etmek icin eksikleri kurduktan sonra Enter'a basin (veya Ctrl+C ile cikin): " _
fi

proton_dir=""
if proton_dir=$(bash -c 'source "$1"; find_proton' _ "$KOZMOS_ROOT/linux/common.sh" 2>/dev/null); then
    echo "  Proton     : $proton_dir"
else
    echo "  [UYARI] GE-Proton 11-16+ veya Proton Experimental bulunamadi!"
    echo "  Onerilen: ProtonUp-Qt ile GE-Proton (11-16+) kurun veya Steam -> Proton Experimental indirin."
    read -r -p "Ozel Proton klasor yolu (yoksa Enter ile gecin): " custom_proton
    if [[ -n $custom_proton ]]; then
        proton_dir=$(linux_path "$custom_proton")
    fi
fi

# 3. 16 GB RAM / Swapfile Korumasi
echo ""
echo "[3/6] Bellek / Swap Korumasi:"
if (( mem_kb > 0 && mem_kb <= 18874368 && swap_kb < 20971520 )); then
    echo "  [ONEMLI UYARI] ${mem_gb} GB RAM algilandi ve mevcut Swap yalniz ${swap_gb} GB!"
    echo "  GTA VI + shader derleme sirasinda bellek 19-26 GB'a cikar; yeterli swap yoksa cokme olur."
    if [[ $root_fstype == btrfs ]]; then
        echo "  CachyOS (Btrfs) icin onerilen 24 GB swapfile komutu:"
        echo "    sudo btrfs filesystem mkswapfile --size 24g --uuid clear /swapfile && sudo swapon /swapfile"
        read -r -p "Simdi otomatik olarak 24 GB /swapfile olusturulsun mu? (E/h): " mk_swap
        if [[ ${mk_swap,,} == e || ${mk_swap,,} == "" || ${mk_swap,,} == y ]]; then
            sudo btrfs filesystem mkswapfile --size 24g --uuid clear /swapfile && sudo swapon /swapfile || \
                echo "  [UYARI] Swap olusturulamadi; yukaridaki komutu manuel calistirabilirsiniz."
        fi
    else
        echo "  Linux ($root_fstype) icin onerilen 24 GB swapfile komutu:"
        echo "    sudo fallocate -l 24G /swapfile && sudo chmod 600 /swapfile && sudo mkswap /swapfile && sudo swapon /swapfile"
        read -r -p "Simdi otomatik olarak 24 GB /swapfile olusturulsun mu? (E/h): " mk_swap
        if [[ ${mk_swap,,} == e || ${mk_swap,,} == "" || ${mk_swap,,} == y ]]; then
            sudo fallocate -l 24G /swapfile && sudo chmod 600 /swapfile && sudo mkswap /swapfile && sudo swapon /swapfile || \
                echo "  [UYARI] Swap olusturulamadi; yukaridaki komutu manuel calistirabilirsiniz."
        fi
    fi
else
    echo "  Bellek durumu uygun (${mem_gb} GB RAM, ${swap_gb} GB Swap)."
fi

# 4. GTA VI Oyun Klasoru ve Opsiyonel Dublaj RPF
echo ""
echo "[4/6] Oyun ve Dublaj Klasorleri:"
old_game=""
old_rpf=""
if [[ -f $CONF_FILE ]]; then
    # shellcheck disable=SC1090
    source "$CONF_FILE" || true
    old_game="${GAME_DIR:-}"
    old_rpf="${RPF_DIR:-}"
fi

while true; do
    read -r -p "GTA VI oyun klasoru (Foxhound.exe / game_scarlett_master.exe konumu)${old_game:+ [$old_game]}: " inp_game
    inp_game="${inp_game:-$old_game}"
    inp_game="${inp_game%\"}"
    inp_game="${inp_game#\"}"
    if [[ -z $inp_game ]]; then
        echo "  Lutfen oyun klasor yolunu girin (ornegin /home/kullanici/Oyunlar/GTA6)."
        continue
    fi
    if [[ -d $inp_game ]]; then
        if [[ -f $inp_game/Foxhound.exe || -f $inp_game/game_scarlett_master.exe ]]; then
            GAME_DIR=$(linux_path "$inp_game")
            break
        elif [[ -f $inp_game/game/Foxhound.exe || -f $inp_game/game/game_scarlett_master.exe ]]; then
            GAME_DIR=$(linux_path "$inp_game/game")
            break
        fi
    elif [[ -f $inp_game && ( ${inp_game,,} == *foxhound.exe || ${inp_game,,} == *game_scarlett_master.exe ) ]]; then
        GAME_DIR=$(linux_path "$(dirname -- "$inp_game")")
        break
    fi
    echo "  [HATA] Bu konumda Foxhound.exe veya game_scarlett_master.exe bulunamadi: $inp_game"
done
echo "  Oyun klasoru: $GAME_DIR"

read -r -p "Opsiyonel Turkce Dublaj RPF klasoru/dosyasi (yoksa Enter ile gecin)${old_rpf:+ [$old_rpf]}: " inp_rpf
inp_rpf="${inp_rpf:-$old_rpf}"
inp_rpf="${inp_rpf%\"}"
inp_rpf="${inp_rpf#\"}"
RPF_DIR=""
if [[ -n $inp_rpf ]]; then
    norm_rpf=$(normalize_rpf_root "$inp_rpf")
    if [[ -f $norm_rpf/pack/story000/story000.rpf ]]; then
        RPF_DIR=$(linux_path "$norm_rpf")
        echo "  Dublaj RPF  : $RPF_DIR (dogrulandi)"
    else
        echo "  [UYARI] $norm_rpf/pack/story000/story000.rpf bulunamadi; sadece Turkce altyazi etkinlestirilecek."
    fi
fi

# 5. Performans Profili Secimi
echo ""
echo "[5/6] Donanim Performans Profili Secimi:"
def_choice=1
if (( mem_kb > 24000000 && cpu_threads >= 12 )); then def_choice=4; elif (( mem_kb > 20000000 && cpu_threads >= 12 )); then def_choice=3; fi

echo "  1) dengeli-8gb  (Onerilen: i5-9400 / RX 6600 8GB / 16GB RAM) -> Series S, 1600x900, FSR, 4 isci, Efektler Kapali"
echo "  2) akici-720p   (Maksimum FPS / Dusuk CPU-GPU yuk)          -> Series S, 1280x720, FSR, 4 isci, Efektler Kapali"
echo "  3) yuksek-1080p (12+ GB VRAM / 24+ GB RAM icin)              -> Series X, 1920x1080, FSR, Tam Hazirlik"
echo "  4) yuksek-1440p (Ust seviye GPU / 32+ GB RAM icin)           -> Series X, 2560x1440, Tam Hazirlik"
read -r -p "Seciminiz [varsayilan $def_choice]: " prof_choice
prof_choice="${prof_choice:-$def_choice}"

case "$prof_choice" in
    2)
        PROFILE="akici-720p"
        CONSOLE="series-s"
        RESOLUTION="1280x720"
        PREPARE_MODE="balanced"
        WORKERS="4"
        EFFECTS="off"
        FSR="on"
        FRAME_GEN="off"
        HOST_RAM_FLOOR_MB="768"
        ;;
    3)
        PROFILE="yuksek-1080p"
        CONSOLE="series-x"
        RESOLUTION="1920x1080"
        PREPARE_MODE="full"
        WORKERS="auto"
        EFFECTS="on"
        FSR="on"
        FRAME_GEN="off"
        HOST_RAM_FLOOR_MB="512"
        ;;
    4)
        PROFILE="yuksek-1440p"
        CONSOLE="series-x"
        RESOLUTION="2560x1440"
        PREPARE_MODE="full"
        WORKERS="auto"
        EFFECTS="on"
        FSR="on"
        FRAME_GEN="off"
        HOST_RAM_FLOOR_MB="512"
        ;;
    *)
        PROFILE="dengeli-8gb"
        CONSOLE="series-s"
        RESOLUTION="1600x900"
        PREPARE_MODE="balanced"
        WORKERS="4"
        EFFECTS="off"
        FSR="on"
        FRAME_GEN="off"
        HOST_RAM_FLOOR_MB="768"
        ;;
esac

mkdir -p -- "$CONF_DIR"
cat > "$CONF_FILE" <<EOF
# Kozmos Linux Yapilandirmasi
PROFILE=$PROFILE
GAME_DIR=$(printf '%q' "$GAME_DIR")
RPF_DIR=$(printf '%q' "$RPF_DIR")
PROTONPATH=$(printf '%q' "$proton_dir")
CONSOLE=$CONSOLE
RESOLUTION=$RESOLUTION
PREPARE_MODE=$PREPARE_MODE
WORKERS=$WORKERS
EFFECTS=$EFFECTS
FSR=$FSR
FRAME_GEN=$FRAME_GEN
HOST_RAM_FLOOR_MB=$HOST_RAM_FLOOR_MB
SUBTITLES=1
EOF

# Mod / Yama ayarlarini Wine Z:\ yoluyla senkronla (standart F1/F3/F4/F11 tus duzeni)
wine_game=$(to_wine_path "$GAME_DIR")
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosSpotify/config.ini" "game_dir" "$wine_game"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosSpotify/config.ini" "language" "tr-TR"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosMenu/settings.ini" "language" "tr-TR"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosMenu/settings.ini" "theme_file" "kozmos.ini"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosMenu/settings.ini" "menu_key" "F4"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosMenu/settings.ini" "noclip_key" "F1"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosMenu/settings.ini" "ghost_key" "F11"
upsert_ini_key "$KOZMOS_ROOT/mods/KozmosMenu/settings.ini" "update_check" "0"

if [[ -n $RPF_DIR ]]; then
    wine_rpf=$(to_wine_path "$RPF_DIR")
    if [[ -f $KOZMOS_ROOT/mods/KozmosRpfMods.dll.off && ! -f $KOZMOS_ROOT/mods/KozmosRpfMods.dll ]]; then
        mv -f -- "$KOZMOS_ROOT/mods/KozmosRpfMods.dll.off" "$KOZMOS_ROOT/mods/KozmosRpfMods.dll"
    fi
    printf 'game_dir=%s\nrpf_dir=%s\n' "$wine_game" "$wine_rpf" > "$KOZMOS_ROOT/mods/KozmosRpfMods.ini"
else
    if [[ -f $KOZMOS_ROOT/mods/KozmosRpfMods.dll ]]; then
        mv -f -- "$KOZMOS_ROOT/mods/KozmosRpfMods.dll" "$KOZMOS_ROOT/mods/KozmosRpfMods.dll.off"
    fi
fi

# 6. Shader Compiler + Ilk Shader Hazirligi + Masaustu Kisayolu
echo ""
echo "[6/6] Shader Compiler ve Masaustu Kisayolu:"
if ! matches_hash "$KOZMOS_ROOT/d3dcompiler_47.dll" "3e56c1a0867aa04cbca948b3664fcac5d51275865cd044a45a3fd6ce636ee914" 2>/dev/null; then
    read -r -p "Microsoft d3dcompiler_47.dll indirilsin mi? (Ilk kurulumda gerekir) (E/h): " dl_comp
    if [[ ${dl_comp,,} == e || ${dl_comp,,} == "" || ${dl_comp,,} == y ]]; then
        bash "$KOZMOS_ROOT/linux/setup.sh" --install-compiler
    fi
else
    echo "  d3dcompiler_47.dll zaten hazir."
fi

desktop_dir="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p -- "$desktop_dir"
cat > "$desktop_dir/kozmos-gta6.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Kozmos Launcher (Linux)
Comment=Kozmos Cekirdek 0.8.1-kozmos4 + Turkce Altyazi ve Modlar
Exec="$KOZMOS_ROOT/kozmos-baslat.sh"
Icon=$KOZMOS_ROOT/kozmos-gta6.png
Terminal=true
Categories=Game;
EOF
chmod +x "$KOZMOS_ROOT/kozmos-kur.sh" "$KOZMOS_ROOT/kozmos-baslat.sh"

read -r -p "Oyun acmadan once ilk shader hazirligi (--prepare $PREPARE_MODE) calistirilsin mi? (E/h): " run_prep
if [[ ${run_prep,,} == e || ${run_prep,,} == "" || ${run_prep,,} == y ]]; then
    bash "$KOZMOS_ROOT/kozmos-baslat.sh" --prepare
fi

echo ""
echo "============================================================"
echo "  KURULUM TAMAMLANDI! (Profil: $PROFILE | $CONSOLE | $RESOLUTION)"
echo "  Baslatmak icin: ./kozmos-baslat.sh"
echo "  Ek secenekler : ./kozmos-baslat.sh --help"
echo "============================================================"
