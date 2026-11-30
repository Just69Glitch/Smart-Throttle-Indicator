@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 tests\game_build_tests.cpp src\game_build.cpp /Febuild\game_build_tests.exe /Fobuild\ /link bcrypt.lib
if errorlevel 1 exit /b 1
build\game_build_tests.exe %*
exit /b %errorlevel%
