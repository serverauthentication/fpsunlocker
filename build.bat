@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

cl.exe /nologo /O2 /W3 /MT ^
    /Fe:fpscap.exe ^
    fpscap.c ^
    user32.lib kernel32.lib wininet.lib

if %ERRORLEVEL% EQU 0 (
    echo.
    echo Build succeeded: fpscap.exe
) else (
    echo Build FAILED.
)
pause
