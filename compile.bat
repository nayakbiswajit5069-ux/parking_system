@echo off
cd /d "%~dp0"
set "PATH=C:\MinGW\bin;%PATH%"

echo ================================================
echo   CTC Parking - Compiling C++ Server...
echo ================================================

g++ -o server.exe server.cpp -lws2_32 -std=c++11 -static-libgcc -static-libstdc++

if %errorlevel% == 0 (
    echo.
    echo  Compiled successfully! server.exe is ready.
    echo  Now run: run.bat or server.exe
) else (
    echo.
    echo  ERROR: Compilation failed!
    echo  Make sure g++ is installed. 
)
pause
