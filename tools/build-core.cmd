@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 tests\core_tests.cpp src\core.cpp /Febuild\core_tests.exe /Fobuild\
if errorlevel 1 exit /b 1
build\core_tests.exe
exit /b %errorlevel%
