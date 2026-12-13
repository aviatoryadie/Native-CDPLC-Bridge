@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\PersistentTests.cpp /Fe:PersistentTests.exe /link Advapi32.lib Crypt32.lib /DEBUG
if errorlevel 1 exit /b 1
PersistentTests.exe "%~1" > ..\Evidence\PersistentTests.txt
exit /b %errorlevel%
