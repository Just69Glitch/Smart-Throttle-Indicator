@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 tests\settings_tests.cpp src\settings.cpp src\images.cpp src\core.cpp /Febuild\settings_tests.exe /Fobuild\
if errorlevel 1 exit /b 1
build\settings_tests.exe
exit /b %errorlevel%
