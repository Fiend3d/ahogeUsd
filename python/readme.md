# Example

Exporting `ahoge` isn't difficult because we don't hide anything; all the data is stored right in Maya's attributes.

# example.py

Exports all visible [`ahogeShape`](https://openusd.org/release/api/class_usd_geom_basis_curves.html) Maya nodes in the current scene to a standalone USD file as `UsdGeomBasisCurves` with Catmull-Rom interpolation, per-vertex display colour, and widths.

## Usage

```python
import example
example.export_ahoge_to_usd("C:/output/curves.usda")
```

Requires Maya 2023+ and `ahoge` to be loaded.

## What it exports

| Maya attribute   | USD property                   | Description                |
|------------------|--------------------------------|----------------------------|
| `numSegments`    | `curveVertexCounts`, basis     | segments per curve         |
| `outputPoints`   | `points`                       | control-point positions    |
| `outputColors`   | `primvars:displayColor`        | per-vertex RGB color       |
| `outputWidths`   | `widths`                       | per-vertex width           |

Points are padded for Catmull-Rom: a curve of *n* segments → *n*+3 points (one extra at each end).

## `export_ahoge_to_usd(file_path)`

Writes every visible `ahogeShape` to a single USD stage, each as `/{sanitized_name}`.

| Param      | Type | Description                                 |
|------------|------|---------------------------------------------|
| `file_path`| str  | Path to output `.usd` / `.usda` / `.usdc`   |

See [`example.py`](example.py) for the full source.
