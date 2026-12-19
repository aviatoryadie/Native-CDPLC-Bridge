@echo off
setlocal
cd /d "%~dp0"
call "%~dp0VsEnv.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\FailureRecoveryTests.cpp /Fe:FailureRecoveryTests.exe /link /DEBUG
if errorlevel 1 exit /b 1
FailureRecoveryTests.exe "%~1" > ..\Evidence\FailureRecoveryTests.txt
exit /b %errorlevel%
