@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\AdapterTests.cpp /Fe:AdapterTests.exe /link Advapi32.lib Crypt32.lib /DEBUG
if errorlevel 1 exit /b 1
AdapterTests.exe "%~1" > ..\Evidence\AdapterTests.txt
exit /b %errorlevel%
