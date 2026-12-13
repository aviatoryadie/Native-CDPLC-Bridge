@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /DBRIDGE_TESTING ..\Tests\RuntimeTests.cpp /Fe:RuntimeTests.exe /link Advapi32.lib Crypt32.lib Winhttp.lib /DEBUG
if errorlevel 1 exit /b 1
RuntimeTests.exe "%~1" > ..\Evidence\RuntimeTests.txt
exit /b %errorlevel%
