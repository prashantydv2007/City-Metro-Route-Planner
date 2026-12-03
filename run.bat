@echo off
cd /d "%~dp0"
echo ==================================================
echo Compiling City Metro Route Planner...
echo ==================================================
gcc main.c graph.c -o metro_planner.exe -lshell32
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo Compilation failed! Please check if GCC is installed.
    pause
    exit /b %ERRORLEVEL%
)
echo Running Metro Route Planner...
echo.
metro_planner.exe
echo.
pause
