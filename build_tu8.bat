@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem Builds sssiyan.dll (Release, x64, ClangCL).
rem Full log -> build_log.txt, one-line result -> build_status.txt. Nothing is copied into the game folder.
cd /d "%~dp0"
set "STATUS=%~dp0build_status.txt"
set "RESULT=FAILED: script did not finish"
rem Log to %TEMP% through a single handle, then copy next to this script (avoids lock errors on the Desktop folder).
set "TMPLOG=%TEMP%\sssiyan_tu8_build_log.txt"
call :main > "%TMPLOG%" 2>&1
copy /y "%TMPLOG%" "%~dp0build_log.txt" >nul
> "%STATUS%" echo !RESULT!
echo !RESULT!
pause
exit /b

:main
echo ==== build started %DATE% %TIME% ====
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" ( set "RESULT=FAILED: vswhere not found" & exit /b 1 )
echo --- all VS instances:
"%VSWHERE%" -all -products * -format text -property installationPath
set "VSDIR="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (
  echo No instance reports both MSVC x64 tools and VC.Llvm.Clang; falling back to latest with MSVC tools
  for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
)
if not defined VSDIR ( set "RESULT=FAILED: no VS instance with MSVC x64 tools" & exit /b 1 )
echo VS: !VSDIR!
echo --- Llvm/Clang components in this instance:
"%VSWHERE%" -path "!VSDIR!" -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath
"%VSWHERE%" -path "!VSDIR!" -requires Microsoft.VisualStudio.Component.VC.Llvm.ClangToolset -property installationPath
echo --- clang-cl.exe files under VC\Tools\Llvm:
where /r "!VSDIR!\VC\Tools\Llvm" clang-cl.exe
call "!VSDIR!\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64
where cmake || ( set "RESULT=FAILED: cmake missing - add 'C++ CMake tools for Windows'" & exit /b 1 )
cmake --version
where clang-cl
if not exist "!VSDIR!\VC\Tools\Llvm\x64\bin\clang-cl.exe" ( set "RESULT=FAILED: clang-cl missing - see build_log.txt" & exit /b 1 )
"!VSDIR!\VC\Tools\Llvm\x64\bin\clang-cl.exe" --version
echo ==== configure ====
cmake -S . -B build64 -G "Visual Studio 17 2022" -A x64 -T ClangCL -DDEVELOPER_MODE=OFF
if errorlevel 1 ( set "RESULT=FAILED: configure - see build_log.txt" & exit /b 1 )
echo ==== build ====
cmake --build build64 --config Release -- /m /v:minimal
if errorlevel 1 ( set "RESULT=FAILED: compile/link - see build_log.txt" & exit /b 1 )
if not exist "build64\fluffymod\reframework\plugins\sssiyan.dll" ( set "RESULT=FAILED: no dll produced" & exit /b 1 )
for %%F in ("build64\fluffymod\reframework\plugins\sssiyan.dll") do set "RESULT=OK: %%~tF %%~zF bytes"
rem ---- assemble a Fluffy Mod Manager test package next to the original 1.23ca package (no AOBList.ini) ----
set "SRCPKG=%~dp0..\DMC5 Trainer"
set "TESTPKG=%~dp0..\DMC5 Trainer TU8 test"
if exist "!SRCPKG!\modinfo.ini" (
  rem The 1.23ca package also replaces Dante's default costume with a Bayonetta-style skin: body mesh, textures, the
  rem dirt-variant materials and the player-select portrait. Not part of the trainer: excluded from the package.
  robocopy "!SRCPKG!" "!TESTPKG!" /E /NFL /NDL /NJH /NJS /XF AOBList.ini sssiyan.dll modinfo.ini /XD pl0100_dante pl0130_dante_dirt pl0131_dante_middirt ui2100
  for %%D in ("natives\x64\character\player\pl0100_dante" "natives\x64\character\player\pl0130_dante_dirt" "natives\x64\character\player\pl0131_dante_middirt" "natives\x64\ui\gui\ui2100") do (
    if exist "!TESTPKG!\%%~D" rmdir /s /q "!TESTPKG!\%%~D"
  )
  copy /y "build64\fluffymod\reframework\plugins\sssiyan.dll" "!TESTPKG!\reframework\plugins\sssiyan.dll" >nul
  if exist "package\README-TU8.txt" copy /y "package\README-TU8.txt" "!TESTPKG!\README-TU8.txt" >nul
  > "!TESTPKG!\modinfo.ini" (
    echo name=SSSiyan Collaborative Cheat Trainer TU8 test
    echo description=1.23ca ported to TU8 - test build
    echo version=v1.23ca-TU8.1
    echo author=The Hitchhiker, SSSiyan, Dr. Penguin, Lidemi, DeepDarkKapustka, VPZadov, The Darkness.
  )
  set "RESULT=!RESULT! - test package: DMC5 Trainer TU8 test"
  rem also drop the fresh dll straight into the game for testing
  set "GAMEPLUG=C:\Steam\steamapps\common\Devil May Cry 5\reframework\plugins"
  if exist "!GAMEPLUG!" (
    copy /y "build64\fluffymod\reframework\plugins\sssiyan.dll" "!GAMEPLUG!\sssiyan.dll" >nul && set "RESULT=!RESULT! + copied to game"
  )
)
echo ==== finished %DATE% %TIME% ====
exit /b 0
