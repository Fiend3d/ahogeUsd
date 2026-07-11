cmake_minimum_required(VERSION 3.16)
project(ahogeUsd VERSION 0.1.0 LANGUAGES CXX)

# ============================================================================
#  Project configuration
# ============================================================================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
#  Maya devkit location  (e.g. C:/maya_devkit/2023/windows)
# ---------------------------------------------------------------------------
if(NOT DEFINED MAYA_LOCATION)
    if(DEFINED ENV{MAYA_LOCATION})
        set(MAYA_LOCATION "$ENV{MAYA_LOCATION}")
    else()
        message(FATAL_ERROR
            "MAYA_LOCATION not set. Use the build_*.bat scripts or set:\n"
            "  -DMAYA_LOCATION=\"C:/maya_devkit/2023/windows\"")
    endif()
endif()
message(STATUS "MAYA_LOCATION: ${MAYA_LOCATION}")

# ---------------------------------------------------------------------------
#  MayaUSD devkit location
# ---------------------------------------------------------------------------
if(NOT DEFINED MAYAUSD_LOCATION)
    if(DEFINED ENV{MAYAUSD_LOCATION})
        set(MAYAUSD_LOCATION "$ENV{MAYAUSD_LOCATION}")
    else()
        message(FATAL_ERROR
            "MAYAUSD_LOCATION not set. Use the build_*.bat scripts or set:\n"
            "  -DMAYAUSD_LOCATION=\"C:/Program Files/Autodesk/MayaUSD/Maya2023/0.19.0/mayausd\"")
    endif()
endif()
message(STATUS "MAYAUSD_LOCATION: ${MAYAUSD_LOCATION}")

# ---------------------------------------------------------------------------
#  USD (pxr) location - expected at MAYAUSD_LOCATION/USD/devkit_temp/
# ---------------------------------------------------------------------------
if(NOT DEFINED USD_DEVKIT_DIR)
    if(DEFINED ENV{USD_DEVKIT_DIR})
        set(USD_DEVKIT_DIR "$ENV{USD_DEVKIT_DIR}")
    else()
        set(USD_DEVKIT_DIR "${MAYAUSD_LOCATION}/USD/devkit_temp")
    endif()
endif()
message(STATUS "USD_DEVKIT_DIR: ${USD_DEVKIT_DIR}")

# ============================================================================
#  Find Maya via the devkit's FindMaya.cmake
#  This sets: MAYA_INCLUDE_DIR, MAYA_LIBRARY_DIR, MAYA_BASE_DIR, MAYA_FOUND
# ============================================================================
list(APPEND CMAKE_MODULE_PATH "${MAYA_LOCATION}/cmake/modules")
find_package(Maya REQUIRED)

if(NOT MAYA_FOUND)
    message(FATAL_ERROR "FindMaya.cmake could not locate Maya headers/libs at ${MAYA_LOCATION}")
endif()

message(STATUS "MAYA_INCLUDE_DIR:  ${MAYA_INCLUDE_DIR}")
message(STATUS "MAYA_LIBRARY_DIR:  ${MAYA_LIBRARY_DIR}")

# ============================================================================
#  UFE (Unified Framework) - inside Maya devkit
#  Used by MayaUSD 0.25+ headers (proxyShapeBase.h -> ufe/ufe.h)
# ============================================================================
set(UFE_DEVKIT_DIR "${MAYA_LOCATION}/devkit/ufe")

find_path(UFE_INCLUDE_DIR
    ufe/ufe.h
    HINTS "${UFE_DEVKIT_DIR}/include"
    NO_DEFAULT_PATH
)

if(UFE_INCLUDE_DIR)
    message(STATUS "UFE headers: ${UFE_INCLUDE_DIR}")
else()
    message(WARNING "UFE headers not found at ${UFE_DEVKIT_DIR}/include")
endif()

find_library(UFE_LIBRARY
    NAMES ufe_9 ufe_8 ufe_7 ufe_6 ufe_5 ufe_4 ufe_3
    HINTS "${UFE_DEVKIT_DIR}/lib"
    NO_DEFAULT_PATH
)

if(UFE_LIBRARY)
    message(STATUS "UFE lib: ${UFE_LIBRARY}")
else()
    message(WARNING "UFE lib not found at ${UFE_DEVKIT_DIR}/lib (ufe_4/ufe_3)")
endif()

# Maya libs we need
set(MAYA_LIBS
    Foundation
    OpenMaya
    OpenMayaRender
    OpenMayaAnim
)
foreach(MAYA_LIB ${MAYA_LIBS})
    find_library(MAYA_${MAYA_LIB}_LIBRARY
        NAMES ${MAYA_LIB}
        PATHS "${MAYA_LIBRARY_DIR}"
        NO_DEFAULT_PATH
    )
    if(MAYA_${MAYA_LIB}_LIBRARY)
        list(APPEND MAYA_LIBRARIES ${MAYA_${MAYA_LIB}_LIBRARY})
        message(STATUS "Found Maya lib: ${MAYA_LIB} -> ${MAYA_${MAYA_LIB}_LIBRARY}")
    else()
        message(FATAL_ERROR "Maya library not found: ${MAYA_LIB}")
    endif()
endforeach()
message(STATUS "MAYA_LIBRARIES: ${MAYA_LIBRARIES}")

# ============================================================================
#  MayaUSD headers  (mayausd/MayaUSD/include/)
# ============================================================================
set(MAYAUSD_INCLUDE_DIR "${MAYAUSD_LOCATION}/MayaUSD/include")

if(EXISTS "${MAYAUSD_INCLUDE_DIR}/mayaUsd/mayaUsd.h")
    set(MAYAUSD_FOUND TRUE)
    message(STATUS "MayaUSD headers: ${MAYAUSD_INCLUDE_DIR}")
else()
    message(WARNING
        "MayaUSD C++ headers NOT FOUND at ${MAYAUSD_INCLUDE_DIR}.\n"
        "MayaUSD 2024 (0.25.0) does not ship headers in the install.\n"
        "Skipping MayaUSD header/linking.")
    set(MAYAUSD_FOUND FALSE)
endif()

# MayaUSD libraries
if(MAYAUSD_FOUND)
    set(MAYAUSD_LIB_DIR "${MAYAUSD_LOCATION}/MayaUSD/lib")
    set(MAYAUSD_LIB_NAMES mayaUsd mayaUsd_Schemas mayaUsd_Translators)

    foreach(MAYAUSD_LIB ${MAYAUSD_LIB_NAMES})
        find_library(MAYAUSD_${MAYAUSD_LIB}_LIBRARY
            NAMES ${MAYAUSD_LIB}
            PATHS "${MAYAUSD_LIB_DIR}"
            NO_DEFAULT_PATH
        )
        if(MAYAUSD_${MAYAUSD_LIB}_LIBRARY)
            list(APPEND MAYAUSD_LIBRARIES ${MAYAUSD_${MAYAUSD_LIB}_LIBRARY})
            message(STATUS "Found MayaUSD lib: ${MAYAUSD_LIB} -> ${MAYAUSD_${MAYAUSD_LIB}_LIBRARY}")
        else()
            message(WARNING "MayaUSD library not found: ${MAYAUSD_LIB}")
        endif()
    endforeach()
endif()

# ============================================================================
#  USD (PXR) headers from the devkit_temp
# ============================================================================
set(USD_INCLUDE_DIR "${USD_DEVKIT_DIR}/include")

if(NOT EXISTS "${USD_INCLUDE_DIR}/pxr/pxr.h")
    message(FATAL_ERROR
        "USD/pxr headers not found at ${USD_INCLUDE_DIR}/pxr/pxr.h\n"
        "Expected devkit_temp from MayaUSD USD directory.")
endif()
message(STATUS "USD_INCLUDE_DIR: ${USD_INCLUDE_DIR}")

# ============================================================================
#  USD (PXR) libraries from devkit_temp
# ============================================================================
set(USD_LIB_DIR "${USD_DEVKIT_DIR}/lib")

# Some USD devkits prefix their libs with "usd_":
#   MayaUSD 2023 (0.19.0) - bare names:  tf.lib, gf.lib, vt.lib ...
#   MayaUSD 2024 (0.25.0) - usd_ prefix: usd_tf.lib, usd_gf.lib, usd_vt.lib ...
#   MayaUSD 2025+  (0.30+) - usd_ prefix: usd_tf.lib, usd_gf.lib, usd_vt.lib ...
# Override by passing -DUSD_LIB_PREFIX="usd_" (or "" for bare).
if(NOT DEFINED USD_LIB_PREFIX)
    set(USD_LIB_PREFIX "")
endif()
message(STATUS "USD_LIB_PREFIX: '${USD_LIB_PREFIX}'")

# List all the USD libraries we need (always use bare names internally)
set(USD_LIB_NAMES
    # core
    tf gf vt js plug trace work arch sdf
    # stage / composition
    pcp kind ndr sdr ar
    # usd core schemas
    usd usdGeom usdVol usdMedia usdShade usdLux usdRender usdRi
    usdSkel usdUI usdUtils usdHydra usdPhysics
    # imaging
    hd hdSt hdx hf hgi hgiGL hgiInterop hio garch glf
    cameraUtil pxOsd
    # usdImaging
    usdImaging usdImagingGL usdRiImaging usdSkelImaging usdVolImaging
    usdviewq usdAppUtils
    # hdMtlx
    hdMtlx
)

foreach(USD_LIB ${USD_LIB_NAMES})
    find_library(USD_${USD_LIB}_LIBRARY
        NAMES "${USD_LIB_PREFIX}${USD_LIB}"
        PATHS "${USD_LIB_DIR}"
        NO_DEFAULT_PATH
    )
    if(USD_${USD_LIB}_LIBRARY)
        list(APPEND USD_LIBRARIES ${USD_${USD_LIB}_LIBRARY})
        message(STATUS "Found USD lib: ${USD_LIB} -> ${USD_${USD_LIB}_LIBRARY}")
    else()
        message(WARNING "USD library not found: ${USD_LIB_PREFIX}${USD_LIB}")
    endif()
endforeach()

message(STATUS "USD libs found: ${USD_LIBRARIES}")

# ============================================================================
#  USD boost headers - inside devkit_temp/include/boost-N/
# ============================================================================
# MayaUSD 2023 (0.19.0) - boost-1_70/
# MayaUSD 2024 (0.25.0) - boost-1_76/
# MayaUSD 2025 (0.30.0) - boost-1_81/
# MayaUSD 2026 (0.31.0) - boost-1_82/
# MayaUSD 2027 (0.36.0) - boost-1_88/
# Override by passing -DUSD_BOOST_SUBDIR="boost-1_76" (or "boost-1_70").
if(NOT DEFINED USD_BOOST_SUBDIR)
    set(USD_BOOST_SUBDIR "boost-1_70")
endif()

set(USD_BOOST_INCLUDE_DIR "${USD_DEVKIT_DIR}/include/${USD_BOOST_SUBDIR}")

if(EXISTS "${USD_BOOST_INCLUDE_DIR}/boost/any.hpp")
    message(STATUS "USD boost headers: ${USD_BOOST_INCLUDE_DIR}")
else()
    message(WARNING
        "USD boost headers not found at ${USD_BOOST_INCLUDE_DIR}\n"
        "      Set -DUSD_BOOST_SUBDIR=<subdir> (e.g. boost-1_76)")
endif()

# ============================================================================
#  Python include & library (needed by boost headers referenced from USD devkit)
# ============================================================================
# Maya Python version varies per Maya release:
#   Maya 2023 → Python 3.9  → Python39/
#   Maya 2024 → Python 3.10 → Python310/
#   Maya 2025 → Python 3.11 → Python311/
#   Maya 2026 → Python 3.11 → Python311/
#   Maya 2027 → Python 3.13 → Python313/
# Override by passing -DMAYA_PYTHON_VERSION=39 (or 310, 311, 313) etc.
if(NOT DEFINED MAYA_PYTHON_VERSION)
    set(MAYA_PYTHON_VERSION "39")
endif()

set(MAYA_PYTHON_INCLUDE_DIR "${MAYA_LOCATION}/include/Python${MAYA_PYTHON_VERSION}/Python")

if(EXISTS "${MAYA_PYTHON_INCLUDE_DIR}/pyconfig.h")
    message(STATUS "Maya Python${MAYA_PYTHON_VERSION} headers: ${MAYA_PYTHON_INCLUDE_DIR}")
else()
    message(WARNING
        "Maya Python headers not found at ${MAYA_PYTHON_INCLUDE_DIR}\n"
        "      Set -DMAYA_PYTHON_VERSION=<ver> (e.g. 39, 310, 311)")
endif()

# Locate the Maya Python lib (e.g. python39.lib, python310.lib)
if(DEFINED MAYA_PYTHON_LIB)
    # Batch file provided the exact path
    set(MAYA_PYTHON_LIBRARY "${MAYA_PYTHON_LIB}")
    message(STATUS "Maya Python lib (from -D): ${MAYA_PYTHON_LIBRARY}")
else()
    # Auto-locate next to Maya's executable
    get_filename_component(MAYA_VERSION_DIR "${MAYA_LOCATION}" DIRECTORY)
    find_library(MAYA_PYTHON_LIBRARY
        NAMES "python${MAYA_PYTHON_VERSION}"
        PATHS "C:/Program Files/Autodesk/${MAYA_VERSION_DIR}/lib"
        NO_DEFAULT_PATH
    )
    if(MAYA_PYTHON_LIBRARY)
        message(STATUS "Maya Python lib (auto): ${MAYA_PYTHON_LIBRARY}")
    else()
        message(WARNING
            "python${MAYA_PYTHON_VERSION}.lib not found - linker may fail.\n"
            "      Set -DMAYA_PYTHON_LIB=\"C:/path/to/pythonXY.lib\"")
    endif()
endif()

# ============================================================================
#  Boost Python library (auto-linking disabled via BOOST_ALL_NO_LIB)
# ============================================================================
# The naming convention varies per MayaUSD version:
#   MayaUSD 2023 (0.19.0)  → boost_python39-vc141-mt-x64-1_70
#   MayaUSD 2024 (0.25.0)  → boost_python310-vc142-mt-x64-1_76
#   MayaUSD 2025 (0.30.0)  → boost_python311-vc143-mt-x64-1_81
#   MayaUSD 2026 (0.31.0)  → consolidated into usd_boost.lib (BOOST_PYTHON_LIB_NAME="")
#   MayaUSD 2027 (0.36.0)  → consolidated into usd_boost.lib (BOOST_PYTHON_LIB_NAME="")
# Pass -DBOOST_PYTHON_LIB_NAME=<fullname> from the batch file.
if(NOT DEFINED BOOST_PYTHON_LIB_NAME)
    set(BOOST_PYTHON_LIB_NAME "boost_python39-vc141-mt-x64-1_70")
endif()

# MayaUSD 0.31+ (Maya 2026+) consolidated boost python symbols into
# usd_boost.lib; there is no separate boost_python*.lib.
# Additionally, usd_python.lib provides Boost.Python converter symbols
# (e.g. VtArray <-> Python conversions) needed for MayaUSD 0.31+.
# Pass an empty BOOST_PYTHON_LIB_NAME to use usd_boost.lib + usd_python.lib instead.
if("${BOOST_PYTHON_LIB_NAME}" STREQUAL "")
    set(USD_BOOST_PYTHON_LIBS)
    foreach(USD_BOOST_PYTHON_LIB usd_boost usd_python)
        find_library(USD_BOOST_PYTHON_LIB_${USD_BOOST_PYTHON_LIB}
            NAMES ${USD_BOOST_PYTHON_LIB}
            PATHS "${USD_DEVKIT_DIR}/lib"
            NO_DEFAULT_PATH
        )
        if(USD_BOOST_PYTHON_LIB_${USD_BOOST_PYTHON_LIB})
            list(APPEND USD_BOOST_PYTHON_LIBS ${USD_BOOST_PYTHON_LIB_${USD_BOOST_PYTHON_LIB}})
            message(STATUS "Found ${USD_BOOST_PYTHON_LIB}: ${USD_BOOST_PYTHON_LIB_${USD_BOOST_PYTHON_LIB}}")
        else()
            message(WARNING
                "${USD_BOOST_PYTHON_LIB}.lib not found at ${USD_DEVKIT_DIR}/lib\n"
                "      Needed for Boost.Python symbols in MayaUSD 0.31+")
        endif()
    endforeach()
    if(USD_BOOST_PYTHON_LIBS)
        set(BOOST_PYTHON_LIBRARY ${USD_BOOST_PYTHON_LIBS})
        message(STATUS "Boost Python libs: ${BOOST_PYTHON_LIBRARY}")
    endif()
else()
    find_library(BOOST_PYTHON_LIBRARY
        NAMES ${BOOST_PYTHON_LIB_NAME}
        PATHS "${USD_DEVKIT_DIR}/lib"
        NO_DEFAULT_PATH
    )
    if(BOOST_PYTHON_LIBRARY)
        message(STATUS "Boost Python lib: ${BOOST_PYTHON_LIBRARY}")
    else()
        message(WARNING
            "${BOOST_PYTHON_LIB_NAME} not found at ${USD_DEVKIT_DIR}/lib\n"
            "      Set -DBOOST_PYTHON_LIB_NAME=<fullname> from the batch file.")
    endif()
endif()

# ============================================================================
#  Plugin target
# ============================================================================
add_library(ahogeUsd SHARED src/ahogeUsd.cpp)

target_include_directories(ahogeUsd PRIVATE
    ${MAYA_INCLUDE_DIR}
    ${USD_INCLUDE_DIR}
    ${USD_BOOST_INCLUDE_DIR}
    ${MAYA_PYTHON_INCLUDE_DIR}
    ${UFE_INCLUDE_DIR}
)

if(MAYAUSD_FOUND)
    target_include_directories(ahogeUsd PRIVATE ${MAYAUSD_INCLUDE_DIR})
endif()

target_link_directories(ahogeUsd PRIVATE
    "${MAYA_LIBRARY_DIR}"
    "${USD_LIB_DIR}"
)

target_link_libraries(ahogeUsd PRIVATE
    ${MAYA_LIBRARIES}
    ${USD_LIBRARIES}
    ${MAYA_PYTHON_LIBRARY}
    ${BOOST_PYTHON_LIBRARY}
    ${UFE_LIBRARY}
)

if(MAYAUSD_FOUND)
    target_link_libraries(ahogeUsd PRIVATE ${MAYAUSD_LIBRARIES})
endif()

# ============================================================================
#  Output a .dll (loadable by USD / MayaUSD plugin system)
# ============================================================================
set_target_properties(ahogeUsd PROPERTIES
    SUFFIX ".mll"
    PREFIX ""
    COMPILE_FLAGS "/GR /EHs /bigobj /MD /DNOMINMAX /DBOOST_ALL_NO_LIB /DMFB_ALT_PACKAGE_NAME=ahogeUsd"
    LINK_FLAGS "/export:initializePlugin /export:uninitializePlugin /OPT:NOREF"
)

# ============================================================================
#  Copy plugin manifest files alongside the .dll for development builds
# ============================================================================
add_custom_command(TARGET ahogeUsd POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/mayaUsdPlugInfo.json"
        "$<TARGET_FILE_DIR:ahogeUsd>/mayaUsdPlugInfo.json"
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:ahogeUsd>/resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/resources/plugInfo.json"
        "$<TARGET_FILE_DIR:ahogeUsd>/resources/plugInfo.json"
    COMMENT "Copying plugin manifest files"
)

# ============================================================================
#  Help / info target
# ============================================================================
add_custom_target(info
    COMMAND ${CMAKE_COMMAND} -E echo "========================================="
    COMMAND ${CMAKE_COMMAND} -E echo " ahogeUsd build configuration"
    COMMAND ${CMAKE_COMMAND} -E echo "========================================="
    COMMAND ${CMAKE_COMMAND} -E echo "MAYA_LOCATION:     ${MAYA_LOCATION}"
    COMMAND ${CMAKE_COMMAND} -E echo "MAYAUSD_LOCATION:  ${MAYAUSD_LOCATION}"
    COMMAND ${CMAKE_COMMAND} -E echo "USD_DEVKIT_DIR:    ${USD_DEVKIT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "MAYA_INCLUDE_DIR:  ${MAYA_INCLUDE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "MAYAUSD_FOUND:     ${MAYAUSD_FOUND}"
    COMMAND ${CMAKE_COMMAND} -E echo "USD_INCLUDE_DIR:   ${USD_INCLUDE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "OUTPUT:            ahogeUsd.mll"
    COMMAND ${CMAKE_COMMAND} -E echo "========================================="
)