@echo off
cd /d "%~dp0"
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSROOT="
for /f "tokens=*" %%I in ('"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist build mkdir build
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /LD driver.cpp /Fobuild\driver.obj /Febuild\PCFFT-ASIO.dll /link ole32.lib uuid.lib /EXPORT:DllGetClassObject /EXPORT:DllCanUnloadNow
if errorlevel 1 exit /b 1
rc /nologo /fo build\driver.res driver.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE main.cpp build\driver.res /Fobuild\main.obj /FePCFFT-2.exe /link /subsystem:windows dwmapi.lib uxtheme.lib ole32.lib mmdevapi.lib user32.lib gdi32.lib comctl32.lib shell32.lib advapi32.lib


if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /DNOMINMAX /DUNICODE /D_UNICODE check.cpp /Fobuild\check.obj /Febuild\check.exe /link ole32.lib uuid.lib
