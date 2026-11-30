@echo off
setlocal
cd /d "%~dp0.."
if not exist build\artwork mkdir build\artwork
set "STI_CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%STI_CSC%" set "STI_CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
"%STI_CSC%" /nologo /warnaserror+ /optimize+ /target:exe /reference:System.Drawing.dll /out:build\artwork\BrandAssets.exe tools\BrandAssets.cs
if errorlevel 1 exit /b 1
build\artwork\BrandAssets.exe assets
exit /b %errorlevel%
