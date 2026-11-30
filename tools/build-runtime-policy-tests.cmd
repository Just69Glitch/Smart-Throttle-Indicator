@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 /Ivendor\scs-sdk\include tests\runtime_policy_tests.cpp src\plugin.cpp /Febuild\runtime_policy_tests.exe /Fobuild\
if errorlevel 1 exit /b 1
build\runtime_policy_tests.exe
exit /b %errorlevel%
