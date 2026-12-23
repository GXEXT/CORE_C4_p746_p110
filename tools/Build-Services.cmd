@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if not defined VS80COMNTOOLS set "VS80COMNTOOLS=%ProgramFiles(x86)%\Microsoft Visual Studio 8\Common7\Tools\"
set "VC8=%VS80COMNTOOLS%..\..\VC"
if not exist "build\tmp" mkdir "build\tmp"
set "TEMP=%CD%\build\tmp"
set "TMP=%TEMP%"
set "CL=/D_UNICODE /DUNICODE"
setlocal
call "%VC8%\bin\amd64\vcvarsamd64.bat"
if errorlevel 1 exit /b 2
vcbuild.exe /rebuild /useenv /nologo NpcExt\NpcExt.vcproj "Release|x64"
if errorlevel 1 exit /b 3
endlocal
call "%VC8%\bin\vcvars32.bat"
if errorlevel 1 exit /b 4
for %%P in (CachedExt\CachedExt\CachedExt.vcproj L2Comm\L2CommExt\L2CommExt.vcproj LogD\LogDExt\LogDExt.vcproj) do (
    vcbuild.exe /rebuild /useenv /nologo "%%P" "Release|Win32"
    if errorlevel 1 exit /b 5
)
echo Service extensions built under build\
