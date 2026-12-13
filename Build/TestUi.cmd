@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist ImGui193 mkdir ImGui193
for %%s in (imgui imgui_draw imgui_tables imgui_widgets) do (
 cl /nologo /c /std:c++20 /EHsc /MT /W3 /Od /Zi /DNOMINMAX /DIMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS /DIMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS /I"..\ThirdParty\imgui" ..\ThirdParty\imgui\%%s.cpp /Fo:ImGui193\%%s.obj /Fd:ImGui193\Compiler.pdb
 if errorlevel 1 exit /b 1
)
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /I"..\ThirdParty\imgui" ..\Tests\UiTests.cpp ..\Source\Ui.cpp ImGui193\imgui.obj ImGui193\imgui_draw.obj ImGui193\imgui_tables.obj ImGui193\imgui_widgets.obj /Fe:UiTests.exe /link User32.lib /DEBUG
if errorlevel 1 exit /b 1
UiTests.exe > ..\Evidence\UiTests.txt
exit /b %errorlevel%
