@echo off
setlocal
cd /d "%~dp0"
call "%~dp0VsEnv.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\AuditRegressionTests.cpp /Fe:AuditRegressionTests.exe /link /DEBUG
if errorlevel 1 exit /b 1
AuditRegressionTests.exe "%~1" > ..\Evidence\AuditRegressionTests.txt
exit /b %errorlevel%
