@echo off
call "%~dp0BuildGuiCandidate.cmd" %*
exit /b %errorlevel%
