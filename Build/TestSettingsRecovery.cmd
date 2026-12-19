@echo off
setlocal
cd /d "%~dp0"
call "%~dp0VsEnv.cmd"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX ..\Tests\SettingsRecoveryTests.cpp /Fe:SettingsRecoveryTests.exe /link /DEBUG
if errorlevel 1 exit /b 1
SettingsRecoveryTests.exe "%~1" > ..\Evidence\SettingsRecoveryTests.txt
exit /b %errorlevel%
