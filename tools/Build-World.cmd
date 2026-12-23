@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if not exist "L2Ext\GXSecurityILKey.local.h" (
    echo Run tools\Initialize-Local.ps1 in PowerShell before building.
    exit /b 2
)
if not defined VS80COMNTOOLS set "VS80COMNTOOLS=%ProgramFiles(x86)%\Microsoft Visual Studio 8\Common7\Tools\"
set "VC8=%VS80COMNTOOLS%..\..\VC"
if not exist "%VC8%\bin\amd64\vcvarsamd64.bat" (
    echo Visual Studio 2005 with the x64 compiler was not found. Check VS80COMNTOOLS.
    exit /b 3
)
if not exist "build\tmp" mkdir "build\tmp"
set "TEMP=%CD%\build\tmp"
set "TMP=%TEMP%"
call "%VC8%\bin\amd64\vcvarsamd64.bat"
if errorlevel 1 exit /b 4
cd /d "%~dp0..\L2Ext" || exit /b 5
vcbuild.exe /useenv /nologo L2Ext.vcproj "Release|x64"
if errorlevel 1 exit /b 6
if not exist "..\build\world\bin\IlExt.dll" exit /b 7
echo Built build\world\bin\IlExt.dll
