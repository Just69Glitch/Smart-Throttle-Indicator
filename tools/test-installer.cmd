@echo off
setlocal
cd /d "%~dp0.."
if not exist build\installer-tests mkdir build\installer-tests
set "DTI_CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%DTI_CSC%" set "DTI_CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
"%DTI_CSC%" /nologo /warnaserror+ /target:exe /platform:x64 /out:build\installer-tests\installer-tests.exe installer\core\*.cs tests\installer_tests.cs
if errorlevel 1 exit /b 1
build\installer-tests\installer-tests.exe
exit /b %errorlevel%
