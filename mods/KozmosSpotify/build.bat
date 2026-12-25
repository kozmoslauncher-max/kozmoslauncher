@echo off
setlocal
cd /d "%~dp0"
if not exist obj mkdir obj
echo Kozmos Muzik derleniyor...
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto hata
lib /nologo /machine:x64 /def:..\KozmosMenu\sdk\vicehook\ViceHook.def /out:obj\ViceHook.lib > obj\build.log 2>&1 || goto hata
cl /nologo /std:c++17 /O2 /EHsc /MT /LD /W3 /utf-8 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /Fo:obj\ src\main.cpp src\spotify_ui.cpp src\audio_engine.cpp src\game_bridge.cpp /Fe:KozmosSpotify.asi /link /PDBALTPATH:KozmosSpotify.pdb obj\ViceHook.lib ole32.lib mfplat.lib mfuuid.lib mfreadwrite.lib avrt.lib user32.lib shell32.lib shlwapi.lib >> obj\build.log 2>&1 || goto hata
echo.
echo TAMAM: KozmosSpotify.asi derlendi.
set "KZMODS=%LOCALAPPDATA%\CNF-Larp-Community\mods"
if exist "%KZMODS%\KozmosSpotify.asi" (
  copy /y "%KZMODS%\KozmosSpotify.asi" "%KZMODS%\KozmosSpotify.asi.onceki" >nul
  copy /y KozmosSpotify.asi "%KZMODS%\KozmosSpotify.asi" >nul && echo Oyun klasorune kopyalandi: %KZMODS%\KozmosSpotify.asi || echo UYARI: oyun acik olabilir, oyun klasorune kopyalanamadi. Oyunu kapatip bu dosyayi tekrar calistir.
)
pause
exit /b 0
:hata
echo.
echo HATA: derleme basarisiz. Ayrinti: obj\build.log
type obj\build.log
pause
exit /b 1
