@echo off
rem KozmosUpdater - MSVC (Visual Studio 2022) ile derleme
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /MT /W3 /utf-8 /DUNICODE /D_UNICODE KozmosUpdater.cpp miniz.c /Fe:KozmosUpdater.exe /link winhttp.lib bcrypt.lib version.lib
if errorlevel 1 (echo DERLEME HATASI & exit /b 1)
echo Tamam: KozmosUpdater.exe
