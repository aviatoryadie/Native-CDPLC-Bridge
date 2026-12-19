@echo off
rem Shared build environment for every Build\*.cmd script. Works on any PC:
rem finds Visual Studio (2022 or later, any edition) with vswhere, sets the
rem X-Plane SDK location, and lets cmd find tools built in the current folder.
rem Overrides: set VSDEVCMD=<path to VsDevCmd.bat> and/or XPLANE_SDK=<SDK folder>.
if defined VSDEVCMD goto vsready
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto vsmissing
rem The escaped outer quotes keep cmd from mangling the "(x86)" path.
for /f "usebackq delims=" %%i in (`^""%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find Common7\Tools\VsDevCmd.bat^"`) do set "VSDEVCMD=%%i"
if not defined VSDEVCMD goto vsmissing
:vsready
call "%VSDEVCMD%" -arch=x64 >nul
if errorlevel 1 exit /b 1
rem Default SDK location used by this project; set XPLANE_SDK to use another.
if not defined XPLANE_SDK set "XPLANE_SDK=C:\XP12\XPSDK430\SDK"
rem Some shells set this, which stops cmd finding the test executables built here.
set "NoDefaultCurrentDirectoryInExePath="
exit /b 0
:vsmissing
echo Visual Studio C++ x64 tools not found. Install them or set VSDEVCMD to the full path of VsDevCmd.bat.
exit /b 1
