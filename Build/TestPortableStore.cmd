@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /MT /W4 /WX /Od /Zi /DNOMINMAX /DBRIDGE_TESTING ..\Tests\PortableStoreTests.cpp /Fe:PortableStoreTests.exe /link /DEBUG
if errorlevel 1 exit /b 1
PortableStoreTests.exe "%~1" > ..\Evidence\PortableStoreTests.txt
exit /b %errorlevel%
