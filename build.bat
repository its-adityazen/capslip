@echo off
setlocal

if not exist dist mkdir dist

where g++ >nul 2>&1
if %errorlevel%==0 (
    echo Building with g++...
    g++ -std=c++17 -O2 -Wall -Wextra -Werror -municode -mwindows -static -static-libgcc -static-libstdc++ src\main.cpp -luser32 -lshell32 -o dist\capslip.exe
    if %errorlevel% neq 0 exit /b %errorlevel%
    echo Built dist\capslip.exe
    exit /b 0
)

where cl >nul 2>&1
if %errorlevel%==0 (
    echo Building with MSVC cl...
    cl /nologo /std:c++17 /O2 /W4 /WX /MT /DUNICODE /D_UNICODE src\main.cpp /Fe:dist\capslip.exe /link /SUBSYSTEM:WINDOWS user32.lib shell32.lib
    if %errorlevel% neq 0 exit /b %errorlevel%
    del /q main.obj 2>nul
    echo Built dist\capslip.exe
    exit /b 0
)

echo Error: No C++ compiler found (g++ or MSVC cl).
echo Install MinGW-w64 or Visual Studio Build Tools, or use GitHub Actions to build releases.
exit /b 1
