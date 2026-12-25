@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++17 /W3 /O2 /LD /EHsc /MT /I minhook\include KozmosRpfMods.cpp minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde64.c /Fe:KozmosRpfMods.dll /link /Brepro /PDBALTPATH:KozmosRpfMods.pdb user32.lib
