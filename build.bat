@echo off
REM Roguelike Survival - single-file build (MinGW gcc)
cd /d "%~dp0"
if not exist build mkdir build

gcc -std=c99 -O2 game.c -o build\game.exe -luser32 -lm

if errorlevel 1 (
    echo.
    echo [FAIL] Build failed.
    pause
    exit /b 1
)
echo.
echo [OK] -> build\game.exe
