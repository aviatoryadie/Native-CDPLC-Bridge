@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if "%~1"=="" exit /b 2
set "CANDIDATE=Candidate-%~1"
if not exist "%CANDIDATE%\NativeHoppieBridge.xpl" exit /b 3
if not defined XPLANE_SDK set "XPLANE_SDK=C:\XP12\XPSDK430\SDK"
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /LD /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DIBM=1 /DXPLM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%XPLANE_SDK%\CHeaders\XPLM" ..\Tests\SdkGui.cpp /Fo:"%CANDIDATE%\SdkGui.obj" /link /IMPLIB:"%CANDIDATE%\MockSdk-final.lib" /OUT:"%CANDIDATE%\XPLM_64.dll"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /LD /DNOMINMAX ..\Tests\WinHttpDll.cpp /Fo:"%CANDIDATE%\WinHttpDll.obj" /link /IMPLIB:"%CANDIDATE%\MockHttp-final.lib" /OUT:"%CANDIDATE%\WINHTTP.dll"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /wd4191 /WX /Od /Zi /DNOMINMAX /DIBM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%XPLANE_SDK%\CHeaders\XPLM" ..\Tests\GuiNativeHost.cpp /Fo:"%CANDIDATE%\GuiNativeHost.obj" /Fe:"%CANDIDATE%\GuiNativeHost.exe" /link Opengl32.lib Gdi32.lib User32.lib /DEBUG
if errorlevel 1 exit /b 1
cd /d "%CANDIDATE%"
GuiNativeHost.exe "%~2" "%~3" > GuiHostResults.txt
exit /b %errorlevel%
