@echo off
rem Called by build scripts inside their SETLOCAL scope; retain the compiler environment.
cd /d "%~dp0.."
if errorlevel 1 exit /b 1
if defined DTI_VCVARS64 goto explicit
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto discover
where cl.exe >nul 2>nul
if errorlevel 1 goto discover
where lib.exe >nul 2>nul
if errorlevel 1 goto discover
goto ready

:explicit
if not exist "%DTI_VCVARS64%" (
    echo ERROR: DTI_VCVARS64 does not name an existing vcvars64.bat: "%DTI_VCVARS64%" 1>&2
    exit /b 1
)
call "%DTI_VCVARS64%" >nul
if errorlevel 1 goto missing
goto validate

:discover
set "DTI_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%DTI_VSWHERE%" goto missing
set "DTI_VSINSTALL="
for /f "usebackq tokens=*" %%I in (`"%DTI_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "DTI_VSINSTALL=%%I"
if not defined DTI_VSINSTALL goto missing
if not exist "%DTI_VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" goto missing
call "%DTI_VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto missing

:validate
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto missing
where cl.exe >nul 2>nul
if errorlevel 1 goto missing
where lib.exe >nul 2>nul
if errorlevel 1 goto missing

:ready
if not exist build mkdir build
if not exist build\ (
    echo ERROR: Cannot create build directory in "%CD%". 1>&2
    exit /b 1
)
if not exist dist mkdir dist
if not exist dist\ (
    echo ERROR: Cannot create dist directory in "%CD%". 1>&2
    exit /b 1
)
exit /b 0

:missing
echo ERROR: An x64 MSVC toolchain and Windows SDK are required. 1>&2
echo Install Visual Studio Build Tools with Desktop development with C++, then retry. 1>&2
echo Or run from an x64 Native Tools Command Prompt, or set DTI_VCVARS64 to vcvars64.bat. 1>&2
exit /b 1
