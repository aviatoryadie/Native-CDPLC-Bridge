@echo off
setlocal
cd /d "%~dp0"
call "%~dp0VsEnv.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\ClientSessionTests.cpp /Fe:ClientSessionTests.exe /link Advapi32.lib Ole32.lib /DEBUG
if errorlevel 1 exit /b 1
ClientSessionTests.exe "%~1"
exit /b %errorlevel%
