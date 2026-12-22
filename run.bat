@echo off
cd /d "%~dp0"
set "PATH=C:\MinGW\bin;%PATH%"

echo ================================================
echo   CTC Parking - C++ Backend Server
echo ================================================
echo Starting server.exe...
echo Server running at: http://localhost:3000
echo Press Ctrl + C to stop the server.
echo.

server.exe

if %errorlevel% neq 0 (
    echo.
    echo server.exe exited or failed. Recompiling...
    g++ -o server.exe server.cpp -lws2_32 -std=c++11 -static-libgcc -static-libstdc++
    if %errorlevel% equ 0 (
        echo Compilation successful! Running...
        server.exe
    ) else (
        echo Compilation failed.
    )
)
pause
