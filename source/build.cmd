@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VSCMD_VER exit /b 1
rc /nologo PlayTrace.rc || exit /b 1
cl /nologo /O1 /W4 /std:c++17 /utf-8 /MT /DUNICODE /D_UNICODE /guard:cf /EHsc PlayTrace.cpp PlayTrace.res /Fe:..\PlayTrace.exe /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /DYNAMICBASE /NXCOMPAT /CETCOMPAT
exit /b %errorlevel%
