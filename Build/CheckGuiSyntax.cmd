@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
set "SDK=C:\XP12\XPSDK430\SDK"
set "ARGS=/nologo /c /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DIMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS /DIMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS /DIBM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I%SDK%\CHeaders\XPLM"
cl /nologo /c /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DIBM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%SDK%\CHeaders\XPLM" /I"..\ThirdParty\imgui" ..\Source\PluginImGui.cpp /Fo:PluginImGui-preflight.obj
if errorlevel 1 exit /b 1
cl /nologo /c /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DIBM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%SDK%\CHeaders\XPLM" /I"..\ThirdParty\imgui" ..\Source\GuiBackend.cpp /Fo:GuiBackend-preflight.obj
if errorlevel 1 exit /b 1
cl /nologo /c /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /I"..\ThirdParty\imgui" ..\Source\Ui.cpp /Fo:Ui-preflight.obj
exit /b %errorlevel%
