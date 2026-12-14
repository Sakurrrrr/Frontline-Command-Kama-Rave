@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "CSC=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
set "FLAGS=/nologo /codepage:65001 /optimize+"
set "FILES=src\Gameplay\*.cs src\Interface\*.cs src\Network\*.cs src\Rendering\*.cs src\Models\*.cs src\World\*.cs"
set "ASSETS=/resource:assets\ui\hangar-background.png,hangar.png /resource:assets\textures\oak.png,oak.png /resource:assets\textures\field.png,field.png"
if "%~1"=="" goto release
if /i "%~1"=="package" goto release
if /i "%~1"=="test" goto verify
if /i "%~1"=="net" goto verify
if /i "%~1"=="gpu" goto gpu
if /i "%~1"=="frame" goto frame
if /i "%~1"=="bench" goto bench
if /i "%~1"=="gallery" goto gallery
echo Usage: build.cmd [package^|test^|net^|gpu^|bench^|frame^|gallery]
popd
exit /b 2

:release
if not exist dist mkdir dist
"%CSC%" %FLAGS% /target:winexe /out:dist\FrontlineCommand-KamaRave.exe %FILES% %ASSETS% || goto failed
if /i not "%~1"=="package" goto done
if not exist artifacts\Package mkdir artifacts\Package
"%CSC%" %FLAGS% /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll /out:artifacts\Package\Package.exe tools\Package.cs || goto failed
artifacts\Package\Package.exe
goto done

:verify
set "ARGS="
if /i "%~1"=="net" set "ARGS=net"
call :run Verify tests\Test.cs %ARGS%
goto done
:gpu
call :run GpuTest tests\GpuTest.cs
goto done
:frame
call :run FrameTest tests\benchmarks\FrameTest.cs
goto done
:bench
call :run Bench tests\benchmarks\Bench.cs
goto done
:gallery
call :run Gallery tools\Gallery.cs
goto done

:run
if not exist artifacts\%1 mkdir artifacts\%1
"%CSC%" %FLAGS% /main:%1 /out:artifacts\%1\%1.exe %FILES% %ASSETS% %2 || exit /b 1
pushd artifacts\%1 || exit /b 1
.\%1.exe %3
set "RC=%errorlevel%"
popd
exit /b %RC%

:failed
popd
exit /b 1
:done
set "RC=%errorlevel%"
popd
exit /b %RC%
