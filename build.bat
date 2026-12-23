@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
title MotionBlur - Build and Run
if exist "blur_x64.obj" goto object_ready
if exist "FASMW.EXE" goto open_editor
echo ERROR: Copy FASMW.EXE next to build.bat or compile blur_x64.asm manually.
goto failed
:open_editor
echo In FASMW press Ctrl+F9 to compile blur_x64.asm.
echo Save the output as blur_x64.obj in this folder, then close FASMW.
start "" /wait "%~dp0FASMW.EXE" "%~dp0blur_x64.asm"
if not exist "blur_x64.obj" goto no_object
:object_ready
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto no_vs
set "VSROOT="
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%V"
if not defined VSROOT goto no_vs
if not exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" goto no_vs
echo [1/4] Initializing Visual Studio x64 compiler...
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 goto failed
cd /d "%~dp0"
echo [2/4] Using blur_x64.obj compiled by FASMW...
echo [3/4] Compiling and linking...
cl /nologo /std:c++17 /EHsc /O2 /GL /utf-8 main.cpp blur_x64.obj /Fe:MotionBlur.exe /link /LTCG /MACHINE:X64 user32.lib gdi32.lib comctl32.lib
if errorlevel 1 goto failed
echo [4/4] Running self-test...
MotionBlur.exe --test
if errorlevel 1 goto failed
echo Build successful. Starting MotionBlur.exe...
start "" "%~dp0MotionBlur.exe"
exit /b 0
:no_object
echo ERROR: blur_x64.obj was not created. Compile the ASM file in FASMW first.
goto failed
:no_vs
echo ERROR: Visual Studio with Desktop development with C++ workload not found.
goto failed
:failed
echo Build or test failed. See the messages above.
pause
exit /b 1
