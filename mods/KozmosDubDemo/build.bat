@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /O2 /EHsc /MT /W3 /utf-8 /DUNICODE /D_UNICODE /LD KozmosDubDemo.cpp /link /OUT:KozmosDubDemo.asi
if errorlevel 1 (echo DERLEME HATASI & exit /b 1)
if exist KozmosDubDemo.lib del /q KozmosDubDemo.lib
if exist KozmosDubDemo.exp del /q KozmosDubDemo.exp
echo Tamam: KozmosDubDemo.asi
