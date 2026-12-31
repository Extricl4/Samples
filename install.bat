@echo off
setlocal
cd /d "%~dp0"

set "SRC=Obsidian Samples.vst3"
if not exist "%SRC%" set "SRC=build\ObsidianSamples_artefacts\Release\VST3\Obsidian Samples.vst3"
set "DST=%CommonProgramFiles%\VST3\Obsidian Samples.vst3"

if not exist "%SRC%" (
    echo "Obsidian Samples.vst3" was not found. Unzip the whole download first,
    echo and run install.bat from that folder.
    pause
    exit /b 1
)

net session >nul 2>&1
if errorlevel 1 (
    echo Please right-click install.bat and choose "Run as administrator".
    pause
    exit /b 1
)

if exist "%DST%" rmdir /s /q "%DST%"
if exist "%DST%" (
    echo The old version is still in use. Close your music program and try again.
    pause
    exit /b 1
)
xcopy /E /I /Y "%SRC%" "%DST%" >nul
if errorlevel 1 (
    echo Copying didn't work. Is your music program still open? Close it and try again.
    pause
    exit /b 1
)
echo Installed: %DST%
echo Start your music program. The plugin is under Instruments, called Obsidian Samples.
pause
