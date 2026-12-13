@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
set "SDK=C:\XP12\XPSDK430\SDK"
cl /nologo /c /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DIBM=1 /DXPLM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%SDK%\CHeaders\XPLM" ..\Tests\SdkGui.cpp /Fo:SdkGui-preflight.obj
if errorlevel 1 exit /b 1
cl /nologo /c /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\WinHttpDll.cpp /Fo:WinHttpDll-preflight.obj
if errorlevel 1 exit /b 1
cl /nologo /c /std:c++20 /EHsc /MT /W4 /wd4191 /WX /Od /Zi /DNOMINMAX /DIBM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%SDK%\CHeaders\XPLM" ..\Tests\GuiNativeHost.cpp /Fo:GuiNativeHost-preflight.obj
exit /b %errorlevel%
