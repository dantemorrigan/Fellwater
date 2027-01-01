@echo off
setlocal
for %%I in ("%~dp0..") do set "root=%%~fI"
set "build=E:\UE5\UE_5.9\Engine\Build\BatchFiles\Build.bat"
if not exist "%build%" (
    echo Unreal Engine 5.9 not found. Check the paths in Tools\BuildFellwater.cmd and .vscode\launch.json.
    exit /b 1
)

tasklist /nh | findstr /i /b /c:"UnrealEditor.exe" /c:"UnrealEditor-Cmd.exe" /c:"Fellwater.exe" /c:"Fellwater-Win64-" /c:"FellwaterCache.exe" >nul
if not errorlevel 1 (
    echo Close Fellwater and Unreal Editor before building.
    exit /b 1
)

if not exist "%root%\Binaries\Win64\FellwaterCache.exe" (
    call "%~dp0BuildCacheWindow.cmd"
    if errorlevel 1 exit /b 1
)

call "%build%" FellwaterEditor Win64 Development "-Project=%root%\Fellwater.uproject" -MaxParallelActions=3 -WaitMutex
exit /b %errorlevel%
