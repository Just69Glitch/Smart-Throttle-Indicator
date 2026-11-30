@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 tests\hud_tests.cpp src\hud_bridge.cpp /Febuild\hud_tests.exe /Fobuild\
if errorlevel 1 exit /b 1
build\hud_tests.exe
exit /b %errorlevel%
