@echo off
rem Builds and runs the self-tests: the HUD outline (test_hud.cpp) and the drag guard
rem (test_guard.cpp). Not part of the DLL.
setlocal
set VSDEV="C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist %VSDEV% set VSDEV="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
call %VSDEV% -arch=x64 -no_logo || (echo VsDevCmd not found & exit /b 1)
if not exist "%~dp0build" mkdir "%~dp0build"
pushd "%~dp0build"
set RC=0
for %%T in (test_hud test_guard) do (
    cl /nologo /O2 /W3 /EHsc /MT /Fe:%%T.exe "%~dp0%%T.cpp" || (popd & echo TEST BUILD FAILED & exit /b 1)
    "%~dp0build\%%T.exe" || set RC=1
    del %%T.obj %%T.exe 2>nul
)
popd
exit /b %RC%
