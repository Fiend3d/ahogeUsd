@echo off
setlocal enabledelayedexpansion

:: ============================================================================
::  ahogeUsd - Master build & install script
::  Builds for Maya 2023–2027, installs everything to C:\ahoge\ahogeUsd
:: ============================================================================

set INSTALL_DIR=C:\ahoge\ahogeUsd
set SCRIPT_DIR=%~dp0

:: --- Visual Studio environment (Enterprise) ---------------------------------
call "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if %ERRORLEVEL% neq 0 (
    echo [ERROR] Failed to set up VS 2022 environment
    exit /b 1
)

:: --- Ensure install directories exist ---------------------------------------
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"

:: --- Build & install each Maya version --------------------------------------
call :build_and_install 2023
call :build_and_install 2024
call :build_and_install 2025
call :build_and_install 2026
call :build_and_install 2027

echo ============================================================================
echo  ALL BUILDS COMPLETE - installed to %INSTALL_DIR%
echo ============================================================================
dir "%INSTALL_DIR%" /s /b
goto :eof


:: ============================================================================
::  build_and_install  <maya_version>
:: ============================================================================
:build_and_install
setlocal
set MAYA_VERSION=%~1
set BUILD_DIR=build_vs2022_maya%MAYA_VERSION%
set TARGET_DIR=%INSTALL_DIR%\maya%MAYA_VERSION%

echo ============================================================================
echo  Building ahogeUsd for Maya %MAYA_VERSION% ...
echo ============================================================================

:: --- Maya devkit location ---------------------------------------------------
set MAYA_LOCATION=C:\maya_devkit\%MAYA_VERSION%\windows

:: --- MayaUSD devkit location ------------------------------------------------
if "%MAYA_VERSION%"=="2023" set MAYAUSD_VERSION=0.19.0
if "%MAYA_VERSION%"=="2024" set MAYAUSD_VERSION=0.25.0
if "%MAYA_VERSION%"=="2025" set MAYAUSD_VERSION=0.30.0
if "%MAYA_VERSION%"=="2026" set MAYAUSD_VERSION=0.31.0
if "%MAYA_VERSION%"=="2027" set MAYAUSD_VERSION=0.36.0

set MAYAUSD_LOCATION=C:\Program Files\Autodesk\MayaUSD\Maya%MAYA_VERSION%\%MAYAUSD_VERSION%\mayausd

:: --- USD devkit (extracted from devkit.zip inside MayaUSD) -------------------
set USD_DEVKIT_DIR=%MAYAUSD_LOCATION%\USD\devkit_temp

:: --- Extract devkit.zip if devkit_temp is missing (Maya 2024+) ---------------
if not exist "%USD_DEVKIT_DIR%\include\pxr\pxr.h" (
    if exist "%MAYAUSD_LOCATION%\USD\devkit.zip" (
        echo     Extracting devkit.zip ...
        powershell -Command "Expand-Archive -LiteralPath \"%MAYAUSD_LOCATION%\USD\devkit.zip\" -DestinationPath \"%USD_DEVKIT_DIR%\" -Force" > nul
        if !ERRORLEVEL! neq 0 (
            echo [WARNING] Failed to extract devkit.zip for Maya %MAYA_VERSION%
        ) else (
            echo     devkit.zip extracted to %USD_DEVKIT_DIR%
        )
    ) else (
        echo [WARNING] devkit.zip not found at %MAYAUSD_LOCATION%\USD\devkit.zip
    )
) else (
    echo     USD devkit already extracted at %USD_DEVKIT_DIR%
)

:: --- Version-specific parameters -------------------------------------------
if "%MAYA_VERSION%"=="2023" (
    set MAYA_PYTHON_VERSION=39
    set MAYA_PYTHON_LIB=C:\Program Files\Autodesk\Maya%MAYA_VERSION%\lib\python39.lib
    set BOOST_PYTHON_LIB_NAME=boost_python39-vc141-mt-x64-1_70
    set USD_LIB_PREFIX=
    set USD_BOOST_SUBDIR=boost-1_70
)
if "%MAYA_VERSION%"=="2024" (
    set MAYA_PYTHON_VERSION=310
    set MAYA_PYTHON_LIB=C:\Program Files\Autodesk\Maya%MAYA_VERSION%\lib\python310.lib
    set BOOST_PYTHON_LIB_NAME=boost_python310-vc142-mt-x64-1_76
    set USD_LIB_PREFIX=usd_
    set USD_BOOST_SUBDIR=boost-1_76
)
if "%MAYA_VERSION%"=="2025" (
    set MAYA_PYTHON_VERSION=311
    set MAYA_PYTHON_LIB=C:\Program Files\Autodesk\Maya%MAYA_VERSION%\lib\python311.lib
    set BOOST_PYTHON_LIB_NAME=boost_python311-vc143-mt-x64-1_81
    set USD_LIB_PREFIX=usd_
    set USD_BOOST_SUBDIR=boost-1_81
)
if "%MAYA_VERSION%"=="2026" (
    set MAYA_PYTHON_VERSION=311
    set MAYA_PYTHON_LIB=C:\Program Files\Autodesk\Maya%MAYA_VERSION%\lib\python311.lib
    set BOOST_PYTHON_LIB_NAME=
    set USD_LIB_PREFIX=usd_
    set USD_BOOST_SUBDIR=boost-1_82
)
if "%MAYA_VERSION%"=="2027" (
    set MAYA_PYTHON_VERSION=313
    set MAYA_PYTHON_LIB=C:\Program Files\Autodesk\Maya%MAYA_VERSION%\lib\python313.lib
    set BOOST_PYTHON_LIB_NAME=
    set USD_LIB_PREFIX=usd_
    set USD_BOOST_SUBDIR=boost-1_88
)

:: --- Create build directory -------------------------------------------------
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
pushd "%BUILD_DIR%"

:: --- Configure -------------------------------------------------------------
cmake .. ^
    -G "Visual Studio 17 2022" ^
    -A x64 ^
    -DMAYA_LOCATION="%MAYA_LOCATION%" ^
    -DMAYAUSD_LOCATION="%MAYAUSD_LOCATION%" ^
    -DUSD_DEVKIT_DIR="%USD_DEVKIT_DIR%" ^
    -DMAYA_PYTHON_VERSION="%MAYA_PYTHON_VERSION%" ^
    -DMAYA_PYTHON_LIB="%MAYA_PYTHON_LIB%" ^
    -DBOOST_PYTHON_LIB_NAME="%BOOST_PYTHON_LIB_NAME%" ^
    -DUSD_LIB_PREFIX="%USD_LIB_PREFIX%" ^
    -DUSD_BOOST_SUBDIR="%USD_BOOST_SUBDIR%"

if %ERRORLEVEL% neq 0 (
    echo [ERROR] CMake configuration failed for Maya %MAYA_VERSION%
    popd
    exit /b 1
)

:: --- Build -----------------------------------------------------------------
cmake --build . --config Release

if %ERRORLEVEL% neq 0 (
    echo [ERROR] Build failed for Maya %MAYA_VERSION%
    popd
    exit /b 1
)

popd

:: --- Install ---------------------------------------------------------------
if not exist "%TARGET_DIR%" mkdir "%TARGET_DIR%"

copy /Y "%BUILD_DIR%\Release\ahogeUsd.mll" "%TARGET_DIR%\ahogeUsd.mll"
if %ERRORLEVEL% equ 0 (
    echo     ahogeUsd.mll -^> %TARGET_DIR%\ahogeUsd.mll
) else (
    echo [WARNING] Could not copy ahogeUsd.mll for Maya %MAYA_VERSION%
)

copy /Y "%SCRIPT_DIR%\mayaUsdPlugInfo.json" "%TARGET_DIR%\mayaUsdPlugInfo.json"
if %ERRORLEVEL% equ 0 (
    echo     mayaUsdPlugInfo.json -^> %TARGET_DIR%\mayaUsdPlugInfo.json
) else (
    echo [WARNING] Could not copy mayaUsdPlugInfo.json
)

if not exist "%TARGET_DIR%\resources" mkdir "%TARGET_DIR%\resources"
copy /Y "%SCRIPT_DIR%\resources\plugInfo.json" "%TARGET_DIR%\resources\plugInfo.json"
if %ERRORLEVEL% equ 0 (
    echo     resources\plugInfo.json -^> %TARGET_DIR%\resources\plugInfo.json
) else (
    echo [WARNING] Could not copy resources\plugInfo.json
)

echo ----------------------------------------------------------------------------
echo  Maya %MAYA_VERSION% done
echo ----------------------------------------------------------------------------
exit /b 0