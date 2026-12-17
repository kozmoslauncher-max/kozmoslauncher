#!/usr/bin/env bash
# KozmosUpdater - Linux'tan mingw-w64 ile capraz derleme (+ cekirdek testleri)
set -euo pipefail
cd "$(dirname "$0")"
x86_64-w64-mingw32-gcc -O2 -c miniz.c -o miniz.o
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -municode -static -s \
  -DUNICODE -D_UNICODE KozmosUpdater.cpp miniz.o -lwinhttp -lbcrypt -lversion -o KozmosUpdater.exe
g++ -std=c++17 -O2 tests/test_core.cpp -lcrypto -o tests/test_core
echo "Tamam: KozmosUpdater.exe (test: tests/test_core <v071 vodka.exe> <sha> <v073 vodka.exe> <sha>)"
