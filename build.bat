@echo off
setlocal
set "ROOT=%~dp0"
set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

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

cmake -S "%ROOT%" -B "%ROOT%build" -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build "%ROOT%build" --config Release || exit /b 1

echo.
echo [OK] Executable: %ROOT%build\Release\ScreenRecorder.exe
start "" "%ROOT%build\Release\ScreenRecorder.exe"
endlocal
