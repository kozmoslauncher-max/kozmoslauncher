#!/usr/bin/env bash
# Kozmos launcher - Linux uzerinden mingw-w64 ile capraz derleme
set -euo pipefail
cd "$(dirname "$0")"
x86_64-w64-mingw32-gcc -O2 -c miniz.c -o miniz.o
x86_64-w64-mingw32-windres Kozmos.rc -O coff -o Kozmos.res.o
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static -s -DUNICODE -D_UNICODE \
  Kozmos.cpp miniz.o Kozmos.res.o -lgdiplus -lgdi32 -luser32 -lole32 -luuid -lshell32 -lcomdlg32 -lshlwapi -lmsimg32 \
  -ldxgi -ladvapi32 -lwinmm -lbcrypt -lwinhttp -o Kozmos.exe
echo "Tamam: Kozmos.exe"
