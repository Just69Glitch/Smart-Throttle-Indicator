@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
if not exist dist\double_throttle_indicator.dll (
  echo Candidate DLL is missing. Run tools\build.cmd first.
  exit /b 1
)
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 /Ivendor\scs-sdk\include tests\sdk_tests.cpp /Febuild\sdk_tests.exe /Fobuild\sdk_tests.obj
if errorlevel 1 exit /b 1
if not exist build\sdk-host mkdir build\sdk-host
copy /y dist\double_throttle_indicator.dll build\sdk-host\double_throttle_indicator.dll >nul
if errorlevel 1 exit /b 1
build\sdk_tests.exe "%CD%\build\sdk-host\double_throttle_indicator.dll"
exit /b %errorlevel%
