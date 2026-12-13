@echo off
rem Runs the complete offline suite: unit/regression tests, production checks,
rem the versioned Release candidate build and the native GUI host for both providers.
rem Mock HTTP and SDK only. Never installs, launches X-Plane or sends live requests.
rem Usage: RunAllTests.cmd [FixtureParent]   (default: %TEMP%\NativeBridgeFixtures)
setlocal EnableDelayedExpansion
cd /d "%~dp0"
rem Some shells set this, which stops cmd finding the test executables built here.
set "NoDefaultCurrentDirectoryInExePath="
for /f "tokens=2 delims==;" %%v in ('findstr /l /c:"Version[]=" ..\Source\BridgeCore.h') do set "VERSION=%%~v"
if not defined VERSION (echo Central version missing & exit /b 1)
set "ROOT=%~1"
if "%ROOT%"=="" set "ROOT=%TEMP%\NativeBridgeFixtures"
set "ROOT=%ROOT%\%VERSION%-%RANDOM%%RANDOM%"
mkdir "%ROOT%" || exit /b 1
if not exist ..\Evidence mkdir ..\Evidence
set FAILED=0
echo Native Bridge %VERSION% offline suite. Fixtures: %ROOT%

for %%t in (TestCore TestHttp TestUi CheckProductionRuntime CheckGuiSyntax CheckGuiHostSyntax) do (
 call %%t.cmd >"%ROOT%\%%t.log" 2>&1
 call :result %%t !errorlevel!
)
for %%t in (TestAdapters TestAuditRegressions TestClientSession TestFailureRecovery TestPersistent TestPortableStore TestProviders TestRuntime TestScheduledRecovery TestSettings TestSettingsRecovery) do (
 mkdir "%ROOT%\%%t"
 call %%t.cmd "%ROOT%\%%t" >"%ROOT%\%%t.log" 2>&1
 call :result %%t !errorlevel!
)
mkdir "%ROOT%\Packaging"
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\PackagingRegressionTests.ps1 -FixtureRoot "%ROOT%\Packaging" >"%ROOT%\Packaging.log" 2>&1
call :result PackagingRegressionTests !errorlevel!

if exist "Candidate-%VERSION%\NativeHoppieBridge.xpl" (
 echo Candidate-%VERSION% already built; reusing it for the GUI host tests.
) else (
 call BuildGuiCandidate.cmd %VERSION% >"%ROOT%\BuildGuiCandidate.log" 2>&1
 call :result BuildGuiCandidate !errorlevel!
)
mkdir "%ROOT%\GuiHoppie" "%ROOT%\GuiSayIntentions"
call TestGuiNativeHost.cmd %VERSION% "%ROOT%\GuiHoppie" >"%ROOT%\GuiHoppie.log" 2>&1
set RC=!errorlevel!
copy /y "Candidate-%VERSION%\GuiHostResults.txt" "%ROOT%\GuiHoppie.results.txt" >nul 2>&1
call :result TestGuiNativeHost-Hoppie !RC!
call TestGuiNativeHost.cmd %VERSION% "%ROOT%\GuiSayIntentions" sayintentions >"%ROOT%\GuiSayIntentions.log" 2>&1
set RC=!errorlevel!
copy /y "Candidate-%VERSION%\GuiHostResults.txt" "%ROOT%\GuiSayIntentions.results.txt" >nul 2>&1
call :result TestGuiNativeHost-SayIntentions !RC!

echo.
if %FAILED%==0 (echo ALL_PASS version=%VERSION% LIVE_REQUESTS=0) else (echo FAILURES=%FAILED% version=%VERSION% - see logs in %ROOT%)
exit /b %FAILED%

:result
if "%~2"=="0" (echo PASS %~1) else (echo FAIL %~1 exit=%~2 & set /a FAILED+=1)
exit /b 0
