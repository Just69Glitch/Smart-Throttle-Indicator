@echo off
setlocal
set "PYTHONDONTWRITEBYTECODE=1"
call "%~dp0msvc.cmd"
if errorlevel 1 exit /b 1
cl /nologo /c /MT /O2 /W0 /Fobuild\ vendor\minhook-1.3.4\src\buffer.c vendor\minhook-1.3.4\src\hook.c vendor\minhook-1.3.4\src\trampoline.c vendor\minhook-1.3.4\src\hde\hde64.c
if errorlevel 1 exit /b 1
lib /nologo /out:build\minhook.lib build\buffer.obj build\hook.obj build\trampoline.obj build\hde64.obj
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 tools\export_icon.cpp src\core.cpp /Febuild\export_icon.exe /Fobuild\
if errorlevel 1 exit /b 1
build\export_icon.exe
if errorlevel 1 exit /b 1
python tools\package_mod.py
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /EHsc /MT /O2 /LD /Ivendor\minhook-1.3.4\include /Ivendor\scs-sdk\include src\plugin.cpp src\hud.cpp src\hud_bridge.cpp src\mode.cpp src\game_build.cpp src\render.cpp src\core.cpp src\settings.cpp src\images.cpp src\log.cpp build\minhook.lib /Fedist\double_throttle_indicator.dll /Fobuild\ /link /DEF:src\plugin.def /IMPLIB:build\plugin.lib d3d11.lib bcrypt.lib
if errorlevel 1 exit /b 1


copy /y LICENSE dist\LICENSE >nul
if errorlevel 1 exit /b 1
copy /y THIRD-PARTY-NOTICES.txt dist\THIRD-PARTY-NOTICES.txt >nul
if errorlevel 1 exit /b 1
copy /y vendor\minhook-1.3.4\LICENSE.txt dist\MinHook-LICENSE.txt >nul
if errorlevel 1 exit /b 1
copy /y vendor\scs-sdk\sdk_license.txt dist\SCS-SDK-LICENSE.txt >nul
if errorlevel 1 exit /b 1
copy /y assets\double_throttle_indicator.ini dist\double_throttle_indicator.ini >nul
if errorlevel 1 exit /b 1
exit /b 0
