# ahogeUsd

[![Maya 2023](https://img.shields.io/badge/Maya-2023-blue)](https://www.autodesk.com/maya)
[![Maya 2024](https://img.shields.io/badge/Maya-2024-blue)](https://www.autodesk.com/maya)
[![Maya 2025](https://img.shields.io/badge/Maya-2025-blue)](https://www.autodesk.com/maya)
[![Maya 2026](https://img.shields.io/badge/Maya-2026-blue)](https://www.autodesk.com/maya)
[![Maya 2027](https://img.shields.io/badge/Maya-2027-blue)](https://www.autodesk.com/maya)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-%2300599C)](https://en.cppreference.com/w/cpp/17)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

**ahogeUsd** is a MayaUSD plugin (`ahogeUsd.dll`) that seamlessly exports custom `ahogeShape` nodes to **UsdGeomBasisCurves** — cubic Catmull-Rom splines with per-vertex colour and width — via Maya's built-in USD export pipeline. It auto-loads with MayaUSD — no manual `loadPlugin` required.

Arnold-USD can export `ahoge` to USD. However, a custom export can be necessary sometimes. 

## Overview

Ahoge ([ArtStation/ahoge_hair](https://www.artstation.com/ahoge_hair) or [Boosty/ahoge](https://boosty.to/ahoge)) is a hair toolkit for Maya. 

`ahogeShape` node stores all geometry data in plain float attributes:

| Maya attribute      | Type      | Description                                 |
|---------------------|-----------|---------------------------------------------|
| `numSegments`       | `int`     | Number of segments per curve                |
| `outputPoints`      | `float[]` | Flat XYZ triple array of control points     |
| `outputColors`      | `float[]` | Flat RGB triple array of vertex colours     |
| `outputWidths`      | `float[]` | Per-vertex width values                     |

**ahogeUsd** bridges ahoge's native Maya data with the USD pipeline. Without it, Maya's built-in USD exporter silently skips `ahogeShape` nodes, losing all hair geometry. With the plugin loaded, every `ahogeShape` is automatically translated to a `UsdGeomBasisCurves` primitive — complete with cubic Catmull-Rom interpolation, per-vertex display colour, and width information — ready for downstream rendering, shading, or interchange in any USD-compatible application.

## Quick Start

### 1. Install the plugin

Copy the contents of the install directory (e.g. `C:\ahoge\ahogeUsd\maya2027\`) to a location of your choice. The directory must contain these files:

```
ahogeUsd.dll
mayaUsdPlugInfo.json
resources/
    plugInfo.json
```

### 2. Set MayaUSD plugin path (one-time)

`MAYA_PXR_PLUGINPATH_NAME` needs to be set so MayaUSD can discover the plugin. Edit `Maya.env` at `c:\Users\%USERNAME%\Documents\maya\2027\`:

```
MAYA_PXR_PLUGINPATH_NAME=C:\ahoge\ahogeUsd\maya2027\
MAYA_PLUG_IN_PATH=c:\ahoge\ahogeUsd\maya2027\
```

Restart Maya. The plugin auto-loads when MayaUSD initializes.

### 3. Export to USD

Use Maya's built-in USD exporter:

- **File → Export All** (exports the entire scene)
- **File → Export Selection** (exports only selected nodes)

Each `ahogeShape` node in the scene will appear as a `UsdGeomBasisCurves` prim with:

- `cubic` type and `catmullRom` basis
- `curveVertexCounts` = `numSegments` + 2 (padded for boundary conditions)
- `points` — control points with one extra point prepended and appended per curve
- `primvars:displayColor` — vertex-interpolated RGB
- `widths` — per-vertex float array

## Building from Source

### Prerequisites

| Requirement       | Details                                                      |
|-------------------|--------------------------------------------------------------|
| Visual Studio     | 2022 with Windows 10 SDK and C++ toolchain                   |
| Maya DevKit       | Version matching your Maya installation                      |
| MayaUSD           | Matching version for each Maya target (see table below)      |
| CMake             | 3.16+                                                        |

### MayaUSD versions

| Maya   | MayaUSD  | Python | Boost          | USD lib prefix |
|--------|----------|--------|----------------|----------------|
| 2023   | 0.19.0   | 3.9    | boost-1_70     | *(none)*       |
| 2024   | 0.25.0   | 3.10   | boost-1_76     | `usd_`         |
| 2025   | 0.30.0   | 3.11   | boost-1_81     | `usd_`         |
| 2026   | 0.31.0   | 3.11   | boost-1_82     | `usd_`         |
| 2027   | 0.36.0   | 3.13   | boost-1_88     | `usd_`         |

### Build scripts

**Build all versions at once:**

```bat
build_all.bat
```

This configures, builds, and installs `ahogeUsd.dll` + plugin manifests for Maya 2023–2027 into `C:\ahoge\ahogeUsd\mayaXXXX\`.

**Build a single version:**

```bat
build_maya2027.bat
```

Individual build scripts are provided for each Maya version (`build_maya2023.bat`–`build_maya2027.bat`).

### Manual CMake build

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64 ^
    -DMAYA_LOCATION="C:/maya_devkit/2027/windows" ^
    -DMAYAUSD_LOCATION="C:/Program Files/Autodesk/MayaUSD/Maya2027/0.36.0/mayausd" ^
    -DUSD_DEVKIT_DIR="C:/Program Files/Autodesk/MayaUSD/Maya2027/0.36.0/mayausd/USD/devkit_temp" ^
    -DMAYA_PYTHON_VERSION="313" ^
    -DMAYA_PYTHON_LIB="C:/Program Files/Autodesk/Maya2027/lib/python313.lib" ^
    -DBOOST_PYTHON_LIB_NAME="" ^
    -DUSD_LIB_PREFIX="usd_" ^
    -DUSD_BOOST_SUBDIR="boost-1_88"

cmake --build build --config Release
```

The build produces `ahogeUsd.dll` with manifest files alongside.

## Python

A standalone Python export script is available at [`python/example.py`](python/example.py). It mirrors the C++ plugin's logic and can be used inside Maya without loading `ahogeUsd.mll`.

```python
import example
example.export_ahoge_to_usd("C:/output/curves.usda")
```

See [`python/readme.md`](python/readme.md) for detailed documentation.

## License

This project is provided as-is under the terms of the MIT license.
