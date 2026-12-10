@echo off
rem Makes the release zip: dist\SC2DragFix-v<version>.zip
rem   fix\build\d3d9.dll   the tested release DLL (a fresh build has another timestamp, so another SHA-256)
rem   dxvk\d3d9.dll        x64\d3d9.dll from the official DXVK release, unmodified
rem   SC2DragFix-Setup.exe built by installer\build-release.cmd
rem Both DLLs are checked against the SHA-256 in here.
setlocal
set VER=1.3.1
set DLLSHA=0d0edabbe856e9e3954c120bf48bee2b863fd2e5079bd7aad7127118cc55aa79
set DXVKSHA=4dfa75535232d7197e20d03a04e4929883d0c8090338cd3d6a9d611d9bedb3db
set HERE=%~dp0
set NAME=SC2DragFix-v%VER%
set STAGE=%HERE%dist\%NAME%
set ZIP=%HERE%dist\%NAME%.zip
set SETUP=%HERE%installer\target\release\SC2DragFix-Setup.exe
for %%F in ("%HERE%fix\build\d3d9.dll" "%HERE%dxvk\d3d9.dll" "%SETUP%") do if not exist %%F (echo %%F not found & exit /b 1)
powershell -NoProfile -Command "if ((Get-FileHash '%HERE%fix\build\d3d9.dll').Hash -ne '%DLLSHA%') { exit 1 }" || (echo fix\build\d3d9.dll is not the tested release DLL & exit /b 1)
powershell -NoProfile -Command "if ((Get-FileHash '%HERE%dxvk\d3d9.dll').Hash -ne '%DXVKSHA%') { exit 1 }" || (echo dxvk\d3d9.dll is not the DXVK release this version ships & exit /b 1)
if exist "%STAGE%" rmdir /s /q "%STAGE%"
set "DROP=%STAGE%\Drag and drop"
mkdir "%DROP%" || exit /b 1
copy /y "%SETUP%" "%STAGE%\" >nul || exit /b 1
copy /y "%HERE%fix\build\d3d9.dll" "%DROP%\" >nul || exit /b 1
copy /y "%HERE%dxvk\d3d9.dll" "%DROP%\d3d9_real.dll" >nul || exit /b 1
rem The same ini Setup writes, so Setup can also remove a drag and drop install.
(
  echo [inproc]
  echo mode=fixhook
  echo hud_zone=1
  echo backend=bundled
  echo dxvk_sha256=%DXVKSHA%
) > "%DROP%\sc2dragfix_inproc.ini"
rem Text files go into the zip with Windows line endings.
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; foreach ($f in 'README.txt','LICENSE.txt','THIRD-PARTY.txt') { $src = Join-Path '%HERE%' $(if ($f -eq 'LICENSE.txt') { 'LICENSE' } else { $f }); $t = [IO.File]::ReadAllText($src) -replace \"`r?`n\", \"`r`n\"; [IO.File]::WriteAllText((Join-Path '%STAGE%' $f), $t, (New-Object Text.UTF8Encoding($false))) }" || (echo PACKAGING FAILED & exit /b 1)
if exist "%ZIP%" del "%ZIP%"
rem Windows' own tar: Compress-Archive writes backslashes into the zip.
"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP%" -C "%HERE%dist" "%NAME%" || (echo PACKAGING FAILED & exit /b 1)
rmdir /s /q "%STAGE%"
echo Packaged %ZIP%
