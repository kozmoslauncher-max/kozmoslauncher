#!/usr/bin/env bash
# Kozmos Muzik - Linux'ta clang (mingw hedefi) ile derleme. __try/__except icin clang gerekir (gcc desteklemez).
# Klasor duzeni: ../KozmosMenu/sdk (ViceHook SDK) bu klasorun yaninda olmali.
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p obj
GW=/usr/lib/gcc/x86_64-w64-mingw32/13-win32
FL="-std=c++17 -O2 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -include windows.h -include share.h --target=x86_64-w64-mingw32 -fms-extensions -isystem $GW/include/c++ -isystem $GW/include/c++/x86_64-w64-mingw32 -isystem /usr/x86_64-w64-mingw32/include"
for f in main spotify_ui game_bridge; do clang++ $FL -c src/$f.cpp -o obj/$f.o; done
# ksmedia.h / strmif.h cakismasi icin ddraw.h ve strmif.h once dahil edilir
clang++ $FL -include ddraw.h -include strmif.h -c src/audio_engine.cpp -o obj/audio_engine.o
x86_64-w64-mingw32-dlltool -d ../KozmosMenu/sdk/vicehook/ViceHook.def -l obj/libvicehook.a
x86_64-w64-mingw32-g++ -shared -static -s -Wl,--exclude-all-symbols -o KozmosSpotify.asi obj/audio_engine.o obj/game_bridge.o obj/main.o obj/spotify_ui.o obj/libvicehook.a \
  -lole32 -lmfplat -lmfuuid -lmfreadwrite -lavrt -luser32 -lshell32 -lshlwapi -luuid -lksuser
echo "Tamam: KozmosSpotify.asi"
