@echo off
setlocal enabledelayedexpansion

:: ============================================================================
::  ahogeUsd — Build script for Maya 2026
::  MayaUSD 0.31.0 / Python 3.11 / Boost 1.82 vc143
::
::  NOTE: The USD devkit (headers/libs) comes inside devkit.zip and must be
::  extracted to devkit_temp BEFORE running this script:
::
::      powershell -Command "Expand-Archive -LiteralPath ^
::          \"%MAYAUSD_LOCATION%\USD\devkit.zip\" ^
::          -DestinationPath \"%MAYAUSD_LOCATION%\USD\devkit_temp\" -Force"
::
::  NOTE: MayaUSD 0.31+ consolidates boost_python into usd_boost.lib, so
::  BOOST_PYTHON_LIB_NAME is left empty.
:: ============================================================================

set MAYA_VERSION=2026
set BUILD_DIR=build_vs2022_maya%MAYA_VERSION%

:: --- Maya devkit location --------------------------------------------------
set MAYA_LOCATION=C:\maya_devkit\%MAYA_VERSION%\windows

:: --- MayaUSD devkit location -----------------------------------------------
set MAYAUSD_LOCATION=C:\Program Files\Autodesk\MayaUSD\Maya%MAYA_VERSION%\0.31.0\mayausd

:: --- USD devkit (extracted from USD/devkit.zip inside MayaUSD) --------------
set USD_DEVKIT_DIR=%MAYAUSD_LOCATION%\USD\devkit_temp

:: --- Version-specific parameters -------------------------------------------
set MAYA_PYTHON_VERSION=311
set MAYA_PYTHON_LIB=C:\Program Files\Autodesk\Maya%MAYA_VERSION%\lib\python311.lib
set BOOST_PYTHON_LIB_NAME=
set USD_LIB_PREFIX=usd_
set USD_BOOST_SUBDIR=boost-1_82

:: --- Visual Studio environment (Enterprise) ---------------------------------
call "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"

:: --- Create build directory ------------------------------------------------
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

:: --- Build -----------------------------------------------------------------
cmake --build . --config Release

popd