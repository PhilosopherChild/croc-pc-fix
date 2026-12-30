@echo off
setlocal
cd /d "%~dp0"
if not exist dist mkdir dist
"%SystemRoot%\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x86 /optimize+ /debug- /out:dist\ApplyCrocFix.exe /resource:src\CrocFix.def,CrocFix.def /reference:System.Windows.Forms.dll src\Patch.cs src\Installer.cs
if errorlevel 1 exit /b 1
if /i "%~1"=="patcher" exit /b 0
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x86" (
    echo Run build.cmd from an x86 Native Tools Command Prompt for Visual Studio.
    exit /b 1
)
if not exist obj mkdir obj
pushd obj
cl /nologo /W3 /O2 /MT /LD /D_CRT_SECURE_NO_WARNINGS ..\src\fix.cpp ..\src\pad.cpp user32.lib gdi32.lib winmm.lib advapi32.lib uuid.lib /link /out:..\dist\CrocFix.dll /implib:CrocFix.lib /DEF:..\src\CrocFix.def
if errorlevel 1 exit /b 1
popd
echo Built dist\ApplyCrocFix.exe and dist\CrocFix.dll
