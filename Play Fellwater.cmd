@echo off
setlocal
set "editor=E:\UE5\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%editor%" (
    echo Unreal Engine 5.9 was not found. Update the editor path in this launcher.
    pause
    exit /b 1
)
set "window=%~dp0Binaries\Win64\FellwaterCache.exe"
if not exist "%window%" (
    call "%~dp0Tools\BuildCacheWindow.cmd"
    if errorlevel 1 (
        pause
        exit /b 1
    )
)
start "Fellwater" "%window%" "%editor%" --play -fullscreen
