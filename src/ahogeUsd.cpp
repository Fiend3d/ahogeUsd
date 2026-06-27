/**
 * ahogeUsd - Maya 2023+ native plugin
 *
 * Registers a UsdMayaPrimWriter for ahogeShape nodes so that Maya's
 * built-in USD exporter (File -> Export All / Export Selection) writes
 * them as BasisCurves with point, colour and width data.
 *
 * Usage:
 *     loadPlugin "ahogeUsd";
 *     // Then use Maya's built-in USD Export
 */

// --- Maya API ---
#include <maya/MFnPlugin.h>
#include <maya/MFnDependencyNode.h>
#include <maya/MFnFloatArrayData.h>
#include <maya/MPlug.h>
#include <maya/MObject.h>
#include <maya/MGlobal.h>
#include <maya/MFloatArray.h>
#include <maya/MString.h>

// --- MayaUSD API ---
#include <mayaUsd/fileio/primWriter.h>
#include <mayaUsd/fileio/primWriterRegistry.h>
#include <mayaUsd/fileio/jobs/jobArgs.h>

// --- USD API ---
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usdGeom/basisCurves.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usd/attribute.h>

PXR_NAMESPACE_OPEN_SCOPE

// Debug-print toggle
#define DEBUG_PRINT false

// ============================================================================
//  AhogeShapeWriter
// ============================================================================
//
//  Translates an ahogeShape Maya node into UsdGeom::BasisCurves.
//
//  The shape node is expected to expose these attributes:
//      numSegments   (int)    - number of segments per curve
//      outputPoints  (float[]) - flat array of point positions (xyz, xyz, ...)
//      outputColors  (float[]) - flat array of RGB colour values per vertex
//      outputWidths  (float[]) - flat array of width values per vertex
//
// ============================================================================
class AhogeShapeWriter : public UsdMayaPrimWriter
{
public:
    AhogeShapeWriter(
        const MFnDependencyNode& depNodeFn,
        const SdfPath&           usdPath,
        UsdMayaWriteJobContext&  jobCtx);

    ~AhogeShapeWriter() override = default;

    /// Main export method - called by the USD exporter for each time sample.
    void Write(const UsdTimeCode& usdTime) override;

#if defined(MAYAUSD_MINOR_VERSION) && MAYAUSD_MINOR_VERSION >= 25
    /// \brief Declare support for this export context.
    ///
    /// MayaUSD 0.25+ (Maya 2024+) requires a CanExport predicate to be
    /// registered alongside the writer factory.  Without it the exporter
    /// may skip the node entirely.
    static ContextSupport
    CanExport(const UsdMayaJobExportArgs& exportArgs, const MObject& exportObj)
    {
        return ContextSupport::Supported;
    }
#endif
};

AhogeShapeWriter::AhogeShapeWriter(
    const MFnDependencyNode& depNodeFn,
    const SdfPath&           usdPath,
    UsdMayaWriteJobContext&  jobCtx)
    : UsdMayaPrimWriter(depNodeFn, usdPath, jobCtx)
{
    // Define the BasisCurves prim on the stage so it exists before Write()
    UsdStageRefPtr stage = GetUsdStage();
    const SdfPath& path = GetUsdPath();

    if (!stage) {
#if DEBUG_PRINT
        MGlobal::displayWarning("AhogeShapeWriter: no USD stage available");
#endif
        return;
    }

    UsdGeomBasisCurves curve = UsdGeomBasisCurves::Define(stage, path);
    UsdPrim usdPrim = curve.GetPrim();

    if (usdPrim) {
        _SetUsdPrim(usdPrim);
#if DEBUG_PRINT
        MGlobal::displayInfo(
            MString("AhogeShapeWriter created for ") + MString(path.GetText()));
#endif
    }
}

void AhogeShapeWriter::Write(const UsdTimeCode& timeCode)
{
    UsdPrim usdPrim = GetUsdPrim();
    if (!usdPrim) {
#if DEBUG_PRINT
        MGlobal::displayWarning("No USD prim set");
#endif
        return;
    }

    UsdStageRefPtr stage = GetUsdStage();
    if (!stage) {
#if DEBUG_PRINT
        MGlobal::displayWarning("No USD stage available");
#endif
        return;
    }

    // Build a temporary MFnDependencyNode from the Maya object stored by the base class
    MFnDependencyNode depNodeFn(GetMayaObject());

    // Read numSegments attribute
    int numSegments = 0;
    {
        MPlug plug = depNodeFn.findPlug("numSegments", false);
        if (plug.isNull()) {
#if DEBUG_PRINT
            MGlobal::displayWarning("Could not find numSegments attribute");
#endif
            return;
        }
        numSegments = plug.asInt();
    }

    const int ptsPerCurve = numSegments + 1;

    // Read outputPoints attribute (flat MFloatArray via MFnFloatArrayData)
    MFloatArray ptsData;
    {
        MPlug plug = depNodeFn.findPlug("outputPoints", false);
        if (plug.isNull()) {
#if DEBUG_PRINT
            MGlobal::displayWarning("Could not find outputPoints attribute");
#endif
            return;
        }

        MObject ptsObj = plug.asMObject();
        if (ptsObj.isNull()) {
#if DEBUG_PRINT
            MGlobal::displayWarning("outputPoints MObject is null");
#endif
            return;
        }

        MFnFloatArrayData ptsFn(ptsObj);
        ptsData = ptsFn.array();
    }

    if (ptsData.length() == 0) {
#if DEBUG_PRINT
        MGlobal::displayWarning("No point data in outputPoints");
#endif
        return;
    }

    // Build points array with Catmull-Rom padding
    // 
    // The raw data is a flat array of xyz triples.  We group them by
    // ptsPerCurve, then prepend the first point and append the last
    // point to satisfy cubic Catmull-Rom boundary requirements.

    const int numCurves   = static_cast<int>(ptsData.length()) / (ptsPerCurve * 3);
    const int totalPoints = numCurves * (ptsPerCurve + 2);

    VtArray<GfVec3f> built;
    built.reserve(totalPoints);

    for (int c = 0; c < numCurves; ++c) {
        const int offset = c * ptsPerCurve * 3;

        // First point of the chunk (for padding)
        GfVec3f firstPt(ptsData[offset], ptsData[offset + 1], ptsData[offset + 2]);

        // Last point of the chunk (for padding)
        const int lastIdx = offset + (ptsPerCurve - 1) * 3;
        GfVec3f lastPt(ptsData[lastIdx], ptsData[lastIdx + 1], ptsData[lastIdx + 2]);

        // Pad beginning
        built.push_back(firstPt);

        // All interior points
        for (int i = 0; i < ptsPerCurve; ++i) {
            const int idx = offset + i * 3;
            built.push_back(GfVec3f(ptsData[idx], ptsData[idx + 1], ptsData[idx + 2]));
        }

        // Pad end
        built.push_back(lastPt);
    }

    // Get the BasisCurves prim and write point data
    UsdGeomBasisCurves curve(usdPrim);

    curve.GetPointsAttr().Set(built, timeCode);

    // Topology – write only once (no authored value yet)
    UsdAttribute vertexCountsAttr = curve.GetCurveVertexCountsAttr();
    if (!vertexCountsAttr.HasAuthoredValue()) {
        VtArray<int> vcounts(numCurves, ptsPerCurve + 2);
        curve.CreateCurveVertexCountsAttr(VtValue(vcounts));
        curve.CreateTypeAttr(VtValue(UsdGeomTokens->cubic));
        curve.CreateBasisAttr(VtValue(UsdGeomTokens->catmullRom));
    }

    // Display colour (vertex interpolated)
    {
        MPlug plug = depNodeFn.findPlug("outputColors", false);
        if (!plug.isNull()) {
            MObject colObj = plug.asMObject();
            if (!colObj.isNull()) {
                MFnFloatArrayData colFn(colObj);
                MFloatArray colData = colFn.array();

                if (colData.length() > 0) {
                    UsdGeomPrimvar primvar = curve.CreateDisplayColorPrimvar();
                    primvar.SetInterpolation(UsdGeomTokens->vertex);

                    VtArray<GfVec3f> colors;
                    const int numColors = static_cast<int>(colData.length()) / 3;
                    colors.reserve(numColors);
                    for (int i = 0; i < numColors; ++i) {
                        const int idx = i * 3;
                        colors.push_back(
                            GfVec3f(colData[idx], colData[idx + 1], colData[idx + 2]));
                    }
                    primvar.Set(colors, timeCode);
                }
            }
        }
    }

    // Widths
    {
        MPlug plug = depNodeFn.findPlug("outputWidths", false);
        if (!plug.isNull()) {
            MObject wObj = plug.asMObject();
            if (!wObj.isNull()) {
                MFnFloatArrayData wFn(wObj);
                MFloatArray widths = wFn.array();

                if (widths.length() > 0) {
                    VtArray<float> wArray;
                    wArray.reserve(widths.length());
                    for (unsigned int i = 0; i < widths.length(); ++i) {
                        wArray.push_back(widths[i]);
                    }
                    curve.GetWidthsAttr().Set(wArray, timeCode);
                }
            }
        }
    }

#if DEBUG_PRINT
    MGlobal::displayInfo(
        MString("AhogeShapeWriter: Successfully wrote ") + built.size()
        + " points to " + GetUsdPath().GetText());
#endif
}

PXR_NAMESPACE_CLOSE_SCOPE

// Maya plugin entry points
MStatus initializePlugin(MObject mobject)
{
    MFnPlugin plugin(mobject, "Vlad Tagintsev", "0.1.0", "Any");

    // Register the writer at runtime.  No TF_REGISTRY_FUNCTION_WITH_TAG
    // macro is used - static-init is not reliably discovered when loaded
    // via Maya's loadPlugin().  Fully-qualified pxr:: names are required
    // here because this function is outside PXR_NAMESPACE_OPEN_SCOPE.
#if defined(MAYAUSD_MINOR_VERSION) && MAYAUSD_MINOR_VERSION >= 25
    // MayaUSD 0.25+ (Maya 2024+):  Register with a CanExport predicate,
    // otherwise the exporter may skip our node.
    pxr::UsdMayaPrimWriterRegistry::Register(
        "ahogeShape",
        pxr::AhogeShapeWriter::CanExport,
        [](const MFnDependencyNode& depNodeFn,
           const pxr::SdfPath&           usdPath,
           pxr::UsdMayaWriteJobContext&  jobCtx)
            -> pxr::UsdMayaPrimWriterSharedPtr {
            return std::make_shared<pxr::AhogeShapeWriter>(depNodeFn, usdPath, jobCtx);
        });
#else
    // MayaUSD 0.19 (Maya 2023) - no CanExport support.
    pxr::UsdMayaPrimWriterRegistry::Register(
        "ahogeShape",
        [](const MFnDependencyNode& depNodeFn,
           const pxr::SdfPath&           usdPath,
           pxr::UsdMayaWriteJobContext&  jobCtx)
            -> pxr::UsdMayaPrimWriterSharedPtr {
            return std::make_shared<pxr::AhogeShapeWriter>(depNodeFn, usdPath, jobCtx);
        });
#endif

#if DEBUG_PRINT
    MGlobal::displayInfo("ahogeUsd loaded - ahogeShape USD writer registered");
#endif
    return MS::kSuccess;
}

/**
 * Called when the plugin is unloaded.
 *
 * There is no C++ Unregister() API on UsdMayaPrimWriterRegistry, so we
 * overwrite the entry with a null factory.  This prevents the stale lambda
 * (which captures this DLL's code) from being invoked.
 */
MStatus uninitializePlugin(MObject /*mobject*/)
{
    // Null-out the writer factory so the exporter won't invoke stale code.
    pxr::UsdMayaPrimWriterRegistry::Register(
        "ahogeShape",
        pxr::UsdMayaPrimWriterRegistry::WriterFactoryFn());

#if DEBUG_PRINT
    MGlobal::displayInfo("ahogeUsd unloaded - ahogeShape USD writer removed");
#endif
    return MS::kSuccess;
}