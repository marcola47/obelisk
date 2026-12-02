@echo off
rem Builds the real-time Obelisk Standalone application (Windows, Visual Studio 2022 or Build Tools + CMake required).
rem Optional: add  -DOBELISK_ASIO_SDK_DIR=C:\path\to\ASIOSDK  for low-latency ASIO.
setlocal
cd /d "%~dp0\.."
cmake -B build-standalone -DOBELISK_STANDALONE_ONLY=ON %*
if errorlevel 1 exit /b 1
cmake --build build-standalone --config Release --target Obelisk_Standalone
if errorlevel 1 exit /b 1
echo.
echo Done. The app is Obelisk.exe, under build-standalone\Obelisk_artefacts\Release\Standalone\
