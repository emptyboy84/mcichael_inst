@echo off
echo Killing existing Win32BasicApp.exe (if running)...
taskkill /F /IM Win32BasicApp.exe 2>nul
echo Building the Win32 API application using g++...
set PATH=C:\msys64\ucrt64\bin;%PATH%
"C:\msys64\ucrt64\bin\g++.exe" main.cpp -o Win32BasicApp.exe -lwinmm -lgdi32 -B "C:\msys64\ucrt64\lib\gcc\x86_64-w64-mingw32\15.2.0"
if %errorlevel% neq 0 (
    echo Build failed!
    pause
    exit /b %errorlevel%
)
echo Build complete! Running the application...
Win32BasicApp.exe
pause
