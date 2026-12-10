@echo off
rem Builds fix\build\d3d9.dll. Needs the free Visual Studio Build Tools (C++), nothing else.
setlocal
set VSDEV="C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist %VSDEV% set VSDEV="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
call %VSDEV% -arch=x64 -no_logo || (echo VsDevCmd not found & exit /b 1)
if not exist "%~dp0build" mkdir "%~dp0build"
pushd "%~dp0build"
ml64 /nologo /c /Fo stubs.obj "%~dp0stubs.asm" || (popd & echo ASM FAILED & exit /b 1)
cl /nologo /O2 /W3 /EHsc /MT /LD /Fe:d3d9.dll "%~dp0sc2dragfix_d3d9.cpp" stubs.obj /link /DEF:"%~dp0d3d9.def" || (popd & echo BUILD FAILED & exit /b 1)
del *.obj *.exp *.lib 2>nul
popd
echo Built %~dp0build\d3d9.dll
