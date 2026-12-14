@echo off
REM Abraka Dabra build script (32-bit MinGW g++ dorkar)
cd /d "%~dp0"
g++ main.cpp -o AbrakaDabra.exe -O2 -DFREEGLUT_STATIC -I include -L lib -lfreeglut_static -lopengl32 -lglu32 -lwinmm -lgdi32 -static
if errorlevel 1 (
  echo.
  echo Build FAILED. Upore error ta dekho.
  pause
  exit /b 1
)
echo Build OK: AbrakaDabra.exe
