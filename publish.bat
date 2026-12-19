@echo off
setlocal EnableExtensions
chcp 65001 >nul
set "ROOT=%~dp0"
set "DIST=%ROOT%dist"
set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

echo ============================================
echo  ScreenRecorder - Portable Package Builder
echo ============================================
echo.

REM ---- 1. Locate Visual Studio environment ----
if not exist "%VCVARS%" (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do (
        set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if not exist "%VCVARS%" (
    echo [ERROR] vcvars64.bat not found. Install Visual Studio 2022 C++ Build Tools first.
    exit /b 1
)
call "%VCVARS%" >nul || exit /b 1

REM ---- 2. Build Release ----
echo [1/4] Building Release...
cmake -S "%ROOT%" -B "%ROOT%build" -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build "%ROOT%build" --config Release || exit /b 1

REM ---- 3. Locate real ffmpeg.exe (skip Chocolatey shim) ----
echo [2/4] Locating ffmpeg.exe...
set "FFMPEG="
for %%P in (
    "%ProgramData%\chocolatey\lib\ffmpeg\tools\ffmpeg\bin\ffmpeg.exe"
    "C:\ffmpeg\bin\ffmpeg.exe"
    "%ROOT%ffmpeg.exe"
) do (
    if exist "%%~P" (
        for %%F in ("%%~P") do (
            if %%~zF GTR 1000000 set "FFMPEG=%%~fP"
        )
    )
)
if not defined FFMPEG (
    where ffmpeg >nul 2>&1 && for /f "delims=" %%i in ('where ffmpeg') do (
        for %%F in ("%%i") do if %%~zF GTR 1000000 set "FFMPEG=%%~fi"
    )
)
if not defined FFMPEG (
    echo [ERROR] ffmpeg.exe not found. Install ffmpeg via Chocolatey or place it in the project root.
    exit /b 1
)
echo       Using: %FFMPEG%

REM ---- 4. Assemble dist ----
echo [3/4] Assembling portable package...
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%" || exit /b 1

copy /y "%ROOT%build\Release\ScreenRecorder.exe" "%DIST%\" >nul || exit /b 1
copy /y "%FFMPEG%" "%DIST%\ffmpeg.exe" >nul || exit /b 1
copy /y "%ROOT%LICENSE" "%DIST%\LICENSE-ScreenRecorder.txt" >nul
copy /y "%ROOT%README.md" "%DIST%\README.txt" >nul

REM ffmpeg GPL license (try the Chocolatey package legal dir first)
set "FFLIC="
if exist "%ProgramData%\chocolatey\lib\ffmpeg\legal\LICENSE.txt" set "FFLIC=%ProgramData%\chocolatey\lib\ffmpeg\legal\LICENSE.txt"
if not defined FFLIC if exist "%ProgramData%\chocolatey\lib\ffmpeg\tools\ffmpeg\LICENSE" set "FFLIC=%ProgramData%\chocolatey\lib\ffmpeg\tools\ffmpeg\LICENSE"
if defined FFLIC (
    copy /y "%FFLIC%" "%DIST%\LICENSE-ffmpeg-GPL.txt" >nul
) else (
    echo [WARN] ffmpeg LICENSE not found; please add it manually to %DIST%
)

REM ---- 5. Done ----
echo [4/4] Done.
echo.
echo Package: %DIST%
dir /b "%DIST%"
echo.
echo Distribute the entire "dist" folder. ScreenRecorder.exe auto-detects
echo ffmpeg.exe in the same directory; no VC++ Redistributable required (/MT).
endlocal
