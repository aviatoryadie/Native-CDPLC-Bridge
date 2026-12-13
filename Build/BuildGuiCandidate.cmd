@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if "%~1"=="" exit /b 2
set "CANDIDATE=Candidate-%~1"
if exist "%CANDIDATE%\NativeHoppieBridge.xpl" exit /b 3
if not exist "%CANDIDATE%\obj" mkdir "%CANDIDATE%\obj"
if not defined XPLANE_SDK set "XPLANE_SDK=C:\XP12\XPSDK430\SDK"
for %%s in (imgui imgui_draw imgui_tables imgui_widgets) do (
 cl /nologo /c /std:c++20 /EHsc /MT /W3 /O2 /Zi /DNDEBUG /DNOMINMAX /DIMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS /DIMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS /I"..\ThirdParty\imgui" ..\ThirdParty\imgui\%%s.cpp /Fo:"%CANDIDATE%\obj\%%s.obj" /Fd:"%CANDIDATE%\obj\ImGui.pdb"
 if errorlevel 1 exit /b 1
)
cl /nologo /c /std:c++20 /EHsc /MT /W3 /O2 /Zi /DNDEBUG /DNOMINMAX /I"..\ThirdParty\imgui" ..\ThirdParty\imgui\backends\imgui_impl_opengl2.cpp /Fo:"%CANDIDATE%\obj\Renderer.obj" /Fd:"%CANDIDATE%\obj\Renderer.pdb"
if errorlevel 1 exit /b 1
for %%s in (PluginImGui GuiBackend Ui) do (
 cl /nologo /c /std:c++20 /EHsc /MT /W4 /WX /O2 /Zi /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DIBM=1 /DXPLM200 /DXPLM210 /DXPLM300 /DXPLM301 /DXPLM400 /I"%XPLANE_SDK%\CHeaders\XPLM" /I"..\ThirdParty\imgui" ..\Source\%%s.cpp /Fo:"%CANDIDATE%\obj\%%s.obj" /Fd:"%CANDIDATE%\obj\Native.pdb"
 if errorlevel 1 exit /b 1
)
link /nologo /DLL "%CANDIDATE%\obj\PluginImGui.obj" "%CANDIDATE%\obj\GuiBackend.obj" "%CANDIDATE%\obj\Ui.obj" "%CANDIDATE%\obj\imgui.obj" "%CANDIDATE%\obj\imgui_draw.obj" "%CANDIDATE%\obj\imgui_tables.obj" "%CANDIDATE%\obj\imgui_widgets.obj" "%CANDIDATE%\obj\Renderer.obj" /LIBPATH:"%XPLANE_SDK%\Libraries\Win" XPLM_64.lib Opengl32.lib User32.lib Winhttp.lib Ole32.lib Advapi32.lib /DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:%%_PDB%% /PDB:"%CANDIDATE%\NativeHoppieBridge.pdb" /OUT:"%CANDIDATE%\NativeHoppieBridge.xpl"
if errorlevel 1 exit /b 1
dumpbin /exports "%CANDIDATE%\NativeHoppieBridge.xpl" > "%CANDIDATE%\Exports.txt"
dumpbin /dependents "%CANDIDATE%\NativeHoppieBridge.xpl" > "%CANDIDATE%\Dependencies.txt"

