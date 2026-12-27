@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "K=D:\WDK\Packages\Microsoft.Windows.WDK.x64.10.0.28000.3231\c"
set "S=D:\WDK\Packages\Microsoft.Windows.SDK.CPP.10.0.28000.1721\c"
set "V=10.0.28000.0"
cl /nologo /c /TC /kernel /W3 /O2 /GS /Zl /D_AMD64_ /DAMD64 /D_WIN64 /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=0x0A000008 /I"%K%\Include\%V%\km" /I"%K%\Include\%V%\km\crt" /I"%S%\Include\%V%\shared" Lab09mf.c
if errorlevel 1 exit /b 1
link /nologo /driver /kernel /subsystem:native /machine:x64 /entry:GsDriverEntry /nodefaultlib /out:Lab09mf.sys Lab09mf.obj /libpath:"%K%\Lib\%V%\km\x64" FltMgr.lib ntoskrnl.lib hal.lib BufferOverflowFastFailK.lib
if errorlevel 1 exit /b 1
dir Lab09mf.sys
