import maya.cmds as cmds

from pxr import Usd, UsdGeom, Gf, Vt


def export_ahoge_to_usd(file_path):
    """
    Export all visible ahogeShape nodes in the scene to a USD file.

    Parameters
    ----------
    file_path : str
        Full path to the output .usd / .usdc / .usda file.
    """
    nodes = cmds.ls(type="ahogeShape", visible=True)
    if not nodes:
        cmds.warning("No ahogeShape nodes found in scene.")
        return

    stage = Usd.Stage.CreateNew(file_path)
    if not stage:
        cmds.error(f"Failed to create USD stage at: {file_path}")
        return

    print(f"Found {len(nodes)} ahogeShape node(s). Exporting to {file_path}")

    for node in nodes:
        print(f"  Exporting: {node}")

        # Build a valid USD path from the node name
        safe_name = node.replace("|", "_").replace(":", "_").replace(" ", "_")
        prim_path = f"/{safe_name}"

        # ------------------------------------------------------------------
        #  Read numSegments
        # ------------------------------------------------------------------
        num_segments = cmds.getAttr(f"{node}.numSegments")
        pts_per_curve = num_segments + 1

        # ------------------------------------------------------------------
        #  Read outputPoints
        # ------------------------------------------------------------------
        pts_data = cmds.getAttr(f"{node}.outputPoints")
        if not pts_data or len(pts_data) == 0:
            cmds.warning(f"    Skipping {node}: empty outputPoints")
            continue

        # Build point array with Catmull-Rom padding
        raw = []
        for i in range(0, len(pts_data), 3):
            raw.append(Gf.Vec3f(pts_data[i], pts_data[i + 1], pts_data[i + 2]))

        num_curves = len(raw) // pts_per_curve

        built = []
        for c in range(num_curves):
            s = c * pts_per_curve
            e = s + pts_per_curve
            chunk = raw[s:e]

            if not chunk:
                continue

            # Pad ends for cubic Catmull-Rom
            built.append(chunk[0])
            built.extend(chunk)
            built.append(chunk[-1])

        # ------------------------------------------------------------------
        #  Define the BasisCurves prim
        # ------------------------------------------------------------------
        curve = UsdGeom.BasisCurves.Define(stage, prim_path)
        usd_prim = curve.GetPrim()

        # Write points
        curve.GetPointsAttr().Set(Vt.Vec3fArray(built))

        # Topology (write once)
        if not curve.GetCurveVertexCountsAttr().HasAuthoredValue():
            vcounts = [pts_per_curve + 2] * num_curves
            curve.CreateCurveVertexCountsAttr(Vt.IntArray(vcounts))
            curve.CreateTypeAttr(UsdGeom.Tokens.cubic)
            curve.CreateBasisAttr(UsdGeom.Tokens.catmullRom)

        # ------------------------------------------------------------------
        #  Display colour (vertex interpolated)
        # ------------------------------------------------------------------
        col_data = cmds.getAttr(f"{node}.outputColors")
        if col_data and len(col_data) > 0:
            primvar = curve.CreateDisplayColorPrimvar()
            primvar.SetInterpolation(UsdGeom.Tokens.vertex)

            colors = []
            for i in range(0, len(col_data), 3):
                colors.append(Gf.Vec3f(col_data[i], col_data[i + 1], col_data[i + 2]))

            primvar.Set(Vt.Vec3fArray(colors))

        # ------------------------------------------------------------------
        #  Widths
        # ------------------------------------------------------------------
        widths = cmds.getAttr(f"{node}.outputWidths")
        curve.GetWidthsAttr().Set(Vt.FloatArray(widths))

        print(f"    Wrote {len(built)} points for {prim_path}")

    # ------------------------------------------------------------------
    #  Save the stage
    # ------------------------------------------------------------------
    stage.GetRootLayer().Save()
    print(f"Export complete: {file_path}")


if __name__ == "__main__":
    export_ahoge_to_usd("d:/ahoge_export.usd")
