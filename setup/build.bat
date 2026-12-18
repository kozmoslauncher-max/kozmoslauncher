@echo off
rem Kozmos Setup - MSVC (Visual Studio 2022) ile derleme
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
rc /nologo KozmosSetup.rc || exit /b 1
cl /nologo /c /O2 /MT /W0 miniz.c || exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /W3 /utf-8 /DUNICODE /D_UNICODE KozmosSetup.cpp miniz.obj KozmosSetup.res /Fe:KozmosSetup.exe /link /SUBSYSTEM:WINDOWS /PDBALTPATH:KozmosSetup.pdb gdiplus.lib dxgi.lib ole32.lib shell32.lib shlwapi.lib uuid.lib comctl32.lib gdi32.lib user32.lib comdlg32.lib advapi32.lib winmm.lib || exit /b 1
echo SETUP BUILD OK
