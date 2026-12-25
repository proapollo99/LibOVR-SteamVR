@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build mkdir build
set F=/nologo /std:c++17 /utf-8 /EHsc /W4 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /guard:cf /sdl /Iextern /Fobuild\
cl %F% /LD src\driver.cpp /Fe:build\driver_libovr.dll /link /guard:cf /CETCOMPAT advapi32.lib user32.lib ole32.lib || exit /b 1
cl %F% /LD src\haende.cpp /Fe:build\libovr_haende.dll /link /guard:cf /CETCOMPAT || exit /b 1
copy /y build\libovr_haende.dll addon\libovr\bin\win64\ >nul || exit /b 1
cl %F% test\testspiel.cpp /Fe:build\testspiel.exe /link advapi32.lib || exit /b 1
cl %F% test\test.cpp /Fe:build\test.exe /link user32.lib || exit /b 1
if "%1"=="test" build\test.exe "%cd%\addon\libovr\bin\win64" %2 %3 %4 || exit /b 1
copy /y build\driver_libovr.dll addon\libovr\bin\win64\ >nul || (echo SteamVR benutzt das Add-on gerade: SteamVR beenden, dann build.cmd ohne test starten.& exit /b 1)
if not exist dist mkdir dist
"%SystemRoot%\System32\tar.exe" -a -cf build\addon.zip -C addon libovr || exit /b 1
rc /nologo /fo build\setup.res setup\setup.rc || exit /b 1
set L=build\setup.res advapi32.lib user32.lib shell32.lib urlmon.lib wintrust.lib crypt32.lib /guard:cf /CETCOMPAT /DEPENDENTLOADFLAG:0x800 /SUBSYSTEM:WINDOWS
cl %F% setup\setup.cpp /Fe:dist\LibOVR-SteamVR-Setup.exe /link %L% || exit /b 1
cl %F% /DTEST_META /DMETA_DLL=L\"fehlt.dll\" setup\setup.cpp /Fe:build\setup_ohne_meta.exe /link %L% || exit /b 1
cl %F% /DTEST_META /DMETA_DLL=L\"fehlt.dll\" /DMETA_URL=L\"file:///C:/Windows/explorer.exe\" setup\setup.cpp /Fe:build\setup_falsche_signatur.exe /link %L% || exit /b 1
