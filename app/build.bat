@echo off
rem Makes CTW3D.exe with the C# compiler that is part of Windows. Nothing to install.
cd /d "%~dp0"
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize /target:winexe /out:..\CTW3D.exe /codepage:65001 /resource:..\data\hook.bin,hook.bin /resource:..\data\hook.json,hook.json Program.cs People.cs
