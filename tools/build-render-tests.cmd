@echo off
setlocal
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /c /MT /O2 /W0 /Fobuild\ vendor\minhook-1.3.4\src\buffer.c vendor\minhook-1.3.4\src\hook.c vendor\minhook-1.3.4\src\trampoline.c vendor\minhook-1.3.4\src\hde\hde64.c
if errorlevel 1 exit /b 1
lib /nologo /out:build\minhook.lib build\buffer.obj build\hook.obj build\trampoline.obj build\hde64.obj
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /Zi /Fdbuild\render-tests.pdb /Od /Ivendor\minhook-1.3.4\include tests\render_tests.cpp src\render.cpp src\core.cpp src\settings.cpp src\images.cpp src\log.cpp build\minhook.lib /Febuild\render_tests.exe /Fobuild\ /link /DEBUG d3d11.lib dbghelp.lib d3dcompiler.lib
if errorlevel 1 exit /b 1
build\render_tests.exe
exit /b %errorlevel%
