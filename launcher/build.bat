@echo off
rem Kozmos launcher - MSVC (Visual Studio 2022) ile derleme
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
rc /nologo Kozmos.rc
cl /nologo /c /O2 /MT /W0 miniz.c
cl /nologo /std:c++17 /O2 /EHsc /MT /W3 /utf-8 /DUNICODE /D_UNICODE Kozmos.cpp miniz.obj Kozmos.res /Fe:Kozmos.exe /link /SUBSYSTEM:WINDOWS /PDBALTPATH:Kozmos.pdb gdiplus.lib gdi32.lib user32.lib ole32.lib shell32.lib uuid.lib advapi32.lib dxgi.lib winmm.lib bcrypt.lib crypt32.lib comdlg32.lib winhttp.lib shlwapi.lib msimg32.lib
if errorlevel 1 (echo DERLEME HATASI & exit /b 1)
echo Tamam: Kozmos.exe
