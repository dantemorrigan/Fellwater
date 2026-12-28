@echo off
setlocal
set "net=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319"
set "bin=%~dp0..\Binaries\Win64"
if not exist "%bin%" mkdir "%bin%"
"%net%\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 ^
    /reference:"%net%\WPF\WindowsBase.dll" /reference:"%net%\WPF\PresentationCore.dll" ^
    /reference:"%net%\WPF\PresentationFramework.dll" /reference:System.Xaml.dll ^
    /out:"%bin%\FellwaterCache.exe" "%~dp0CacheWindow.cs"
exit /b %errorlevel%
