@echo off
rem makes CTW3D.exe with the compiler that is already in Windows
cd /d "%~dp0.."
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" @app\build.rsp
if errorlevel 1 pause
