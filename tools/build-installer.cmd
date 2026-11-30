@echo off
setlocal
cd /d "%~dp0.."
set "DTI_VERSION=0.6.0"
if exist VERSION set /p DTI_VERSION=<VERSION
if not exist dist mkdir dist
if not exist build\installer mkdir build\installer
set "DTI_CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%DTI_CSC%" set "DTI_CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
if not exist "%DTI_CSC%" (
    echo The Windows .NET Framework C# compiler was not found.
    exit /b 1
)
>build\installer\BuildVersion.cs echo using System.Reflection;
>>build\installer\BuildVersion.cs echo [assembly: AssemblyVersion("%DTI_VERSION%.0")]
>>build\installer\BuildVersion.cs echo [assembly: AssemblyFileVersion("%DTI_VERSION%.0")]
for %%F in (assets\installer.ico dist\double_throttle_indicator.dll dist\double_throttle_indicator.scs assets\double_throttle_indicator.ini README.md LICENSE THIRD-PARTY-NOTICES.txt vendor\minhook-1.3.4\LICENSE.txt vendor\scs-sdk\sdk_license.txt) do (
    if not exist "%%F" (
        echo Missing installer payload: %%F
        echo Build the mod and provide its default INI before building the installer.
        exit /b 1
    )
)
rem Both executables share the same implementation; the generated mode fixes their payload scope.
>build\installer\BuildInfo.cs echo namespace SmartThrottleInstaller { internal static class BuildInfo { internal static readonly bool PluginOnly = false; } }
"%DTI_CSC%" /nologo /warnaserror+ /optimize+ /target:winexe /win32icon:assets\installer.ico /resource:assets\installer.ico,ui.icon /platform:x64 /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /resource:dist\double_throttle_indicator.dll,payload.dll /resource:assets\double_throttle_indicator.ini,payload.ini /resource:README.md,docs.readme /resource:LICENSE,docs.license /resource:THIRD-PARTY-NOTICES.txt,docs.notices /resource:vendor\minhook-1.3.4\LICENSE.txt,docs.minhook /resource:vendor\scs-sdk\sdk_license.txt,docs.scs /resource:dist\double_throttle_indicator.scs,payload.scs /out:dist\SmartThrottleIndicator-Setup-%DTI_VERSION%.exe installer\core\*.cs installer\*.cs build\installer\BuildVersion.cs build\installer\BuildInfo.cs
if errorlevel 1 exit /b 1
>build\installer\BuildInfo.cs echo namespace SmartThrottleInstaller { internal static class BuildInfo { internal static readonly bool PluginOnly = true; } }
"%DTI_CSC%" /nologo /warnaserror+ /optimize+ /target:winexe /win32icon:assets\installer.ico /resource:assets\installer.ico,ui.icon /platform:x64 /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /resource:dist\double_throttle_indicator.dll,payload.dll /resource:assets\double_throttle_indicator.ini,payload.ini /resource:README.md,docs.readme /resource:LICENSE,docs.license /resource:THIRD-PARTY-NOTICES.txt,docs.notices /resource:vendor\minhook-1.3.4\LICENSE.txt,docs.minhook /resource:vendor\scs-sdk\sdk_license.txt,docs.scs /out:dist\SmartThrottleIndicator-Workshop-Plugin-Setup-%DTI_VERSION%.exe installer\core\*.cs installer\*.cs build\installer\BuildVersion.cs build\installer\BuildInfo.cs
if errorlevel 1 exit /b 1
echo Built dist\SmartThrottleIndicator-Setup-%DTI_VERSION%.exe with DLL, local SCS, INI and documentation embedded.
echo Built dist\SmartThrottleIndicator-Workshop-Plugin-Setup-%DTI_VERSION%.exe with DLL, INI and documentation embedded; no local SCS.
exit /b 0
