@echo off
rem ============================================================
rem  deploy_seeta.bat - copy SeetaFace6 DLLs and models next to the exe
rem  Usage: deploy_seeta.bat <build_output_dir>   (called by .pro POST_LINK)
rem  Root dir: env SEETA_ROOT, else default D:\Qt\tools\SeetaFace6
rem  Always returns 0 so it never breaks the build.
rem ============================================================

set SRC=D:\Qt\tools\SeetaFace6
if not "%SEETA_ROOT%"=="" set SRC=%SEETA_ROOT%

if not exist "%SRC%\lib" (
    echo [deploy] SeetaFace6 lib not found: %SRC%\lib , skip
    exit /b 0
)

copy /Y "%SRC%\lib\*.dll" "%~1\" >nul
if errorlevel 1 (
    echo [deploy] copy DLL failed
    exit /b 0
)
echo [deploy] SeetaFace6 DLLs copied to %~1

if exist "%SRC%\models" (
    if not exist "%~1\models\" (
        xcopy /I /Y /Q "%SRC%\models" "%~1\models" >nul
        echo [deploy] models copied to %~1\models
    ) else (
        echo [deploy] models dir already exists, skip
    )
) else (
    echo [deploy] models dir not found %SRC%\models , runtime falls back to abs path
)

exit /b 0
