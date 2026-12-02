@echo off
rem Builds obelisk_render.exe, the command-line WAV renderer. No JUCE and no downloads needed.
setlocal
cd /d "%~dp0\.."
cmake -B build-renderer -DOBELISK_RENDER_ONLY=ON %*
if errorlevel 1 exit /b 1
cmake --build build-renderer --config Release
if errorlevel 1 exit /b 1
echo.
echo Done. See build-renderer\Release\obelisk_render.exe  (run it with --help)
