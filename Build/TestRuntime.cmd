@echo off
setlocal
cd /d "%~dp0"
call "%~dp0VsEnv.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /DBRIDGE_TESTING ..\Tests\RuntimeTests.cpp /Fe:RuntimeTests.exe /link Advapi32.lib Crypt32.lib Winhttp.lib /DEBUG
if errorlevel 1 exit /b 1
RuntimeTests.exe "%~1" > ..\Evidence\RuntimeTests.txt
exit /b %errorlevel%
