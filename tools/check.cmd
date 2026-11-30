@echo off
setlocal
set "PYTHONDONTWRITEBYTECODE=1"
cd /d "%~dp0.."
if errorlevel 1 exit /b 1
set "DTI_GRAPHICS=0"
if "%~1"=="" goto checks
if /i not "%~1"=="--graphics" goto usage
if not "%~2"=="" goto usage
set "DTI_GRAPHICS=1"

:checks
python --version
if errorlevel 1 (
    echo ERROR: Python 3 must be installed and available as python. 1>&2
    exit /b 1
)
python tools\test_build_bootstrap.py
if errorlevel 1 exit /b 1
call tools\build.cmd
if errorlevel 1 exit /b 1
call tools\build-game-tests.cmd
if errorlevel 1 exit /b 1
call tools\build-core.cmd
if errorlevel 1 exit /b 1
call tools\build-settings-tests.cmd
if errorlevel 1 exit /b 1
call tools\build-hud-tests.cmd
if errorlevel 1 exit /b 1
call tools\build-runtime-policy-tests.cmd
if errorlevel 1 exit /b 1
call tools\build-sdk-tests.cmd
if errorlevel 1 exit /b 1
call tools\build-installer.cmd
if errorlevel 1 exit /b 1
python -m unittest discover -s tests -p "test_*.py" -v
if errorlevel 1 exit /b 1
call tools\test-installer.cmd
if errorlevel 1 exit /b 1
python tools\validate_release.py --write-checksums
if errorlevel 1 exit /b 1
python tools\validate_release.py
if errorlevel 1 exit /b 1
if "%DTI_GRAPHICS%"=="0" goto success
call tools\build-render-tests.cmd
if errorlevel 1 exit /b 1

:success
echo All requested checks passed.
if "%DTI_GRAPHICS%"=="0" echo DX11 and actual game smoke tests require a separate local run.
exit /b 0

:usage
echo Usage: tools\check.cmd [--graphics] 1>&2
echo --graphics also runs the local DX11 hardware/WARP suite; actual game QA remains manual. 1>&2
exit /b 2
