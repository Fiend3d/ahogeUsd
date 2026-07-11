/**
 * ahogeUsd - MayaUSD translator plugin
 *
 * Registers a UsdMayaPrimWriter for ahogeShape nodes so that Maya's
 * built-in USD exporter writes them as BasisCurves with point, colour
 * and width data.
 *
 * Auto-loaded by MayaUSD via MAYA_PXR_PLUGINPATH_NAME -> mayaUsdPlugInfo.json
 * -> plugInfo.json.  The mayaPlugin entry tells MayaUSD to call loadPlugin(),
 * which triggers initializePlugin() -> PrimWriter registration.
 */

// --- Maya API ---
#include <maya/MFnDependencyNode.h>
#include <maya/MFnFloatArrayData.h>
#include <maya/MFnPlugin.h>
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
#include <pxr/base/tf/registryManager.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usd/attribute.h>

PXR_NAMESPACE_OPEN_SCOPE

// Debug-print toggle
#define DEBUG_PRINT false

// ============================================================================
//  AhogeShapeWriter
// ============================================================================
class AhogeShapeWriter : public UsdMayaPrimWriter
{
public:
    AhogeShapeWriter(
        const MFnDependencyNode& depNodeFn,
        const SdfPath&           usdPath,
        UsdMayaWriteJobContext&  jobCtx);

    ~AhogeShapeWriter() override = default;

    void Write(const UsdTimeCode& usdTime) override;

#if defined(MAYAUSD_MINOR_VERSION) && MAYAUSD_MINOR_VERSION >= 25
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
    UsdStageRefPtr stage = GetUsdStage();
    const SdfPath& path = GetUsdPath();

    if (!stage) {
        return;
    }

    UsdGeomBasisCurves curve = UsdGeomBasisCurves::Define(stage, path);
    UsdPrim usdPrim = curve.GetPrim();

    if (usdPrim) {
        _SetUsdPrim(usdPrim);
    }
}

void AhogeShapeWriter::Write(const UsdTimeCode& timeCode)
{
    UsdPrim usdPrim = GetUsdPrim();
    if (!usdPrim) {
        return;
    }

    UsdStageRefPtr stage = GetUsdStage();
    if (!stage) {
        return;
    }

    MFnDependencyNode depNodeFn(GetMayaObject());

    int numSegments = 0;
    {
        MPlug plug = depNodeFn.findPlug("numSegments", false);
        if (plug.isNull()) {
            return;
        }
        numSegments = plug.asInt();
    }

    const int ptsPerCurve = numSegments + 1;

    MFloatArray ptsData;
    {
        MPlug plug = depNodeFn.findPlug("outputPoints", false);
        if (plug.isNull()) {
            return;
        }

        MObject ptsObj = plug.asMObject();
        if (ptsObj.isNull()) {
            return;
        }

        MFnFloatArrayData ptsFn(ptsObj);
        ptsData = ptsFn.array();
    }

    if (ptsData.length() == 0) {
        return;
    }

    const int numCurves   = static_cast<int>(ptsData.length()) / (ptsPerCurve * 3);
    const int totalPoints = numCurves * (ptsPerCurve + 2);

    VtArray<GfVec3f> built;
    built.reserve(totalPoints);

    for (int c = 0; c < numCurves; ++c) {
        const int offset = c * ptsPerCurve * 3;

        GfVec3f firstPt(ptsData[offset], ptsData[offset + 1], ptsData[offset + 2]);

        const int lastIdx = offset + (ptsPerCurve - 1) * 3;
        GfVec3f lastPt(ptsData[lastIdx], ptsData[lastIdx + 1], ptsData[lastIdx + 2]);

        built.push_back(firstPt);

        for (int i = 0; i < ptsPerCurve; ++i) {
            const int idx = offset + i * 3;
            built.push_back(GfVec3f(ptsData[idx], ptsData[idx + 1], ptsData[idx + 2]));
        }

        built.push_back(lastPt);
    }

    UsdGeomBasisCurves curve(usdPrim);

    curve.GetPointsAttr().Set(built, timeCode);

    UsdAttribute vertexCountsAttr = curve.GetCurveVertexCountsAttr();
    if (!vertexCountsAttr.HasAuthoredValue()) {
        VtArray<int> vcounts(numCurves, ptsPerCurve + 2);
        curve.CreateCurveVertexCountsAttr(VtValue(vcounts));
        curve.CreateTypeAttr(VtValue(UsdGeomTokens->cubic));
        curve.CreateBasisAttr(VtValue(UsdGeomTokens->catmullRom));
    }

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
}

// ============================================================================
//  PrimWriter registration function
//  Called by TfRegistryManager when SubscribeTo<UsdMayaPrimWriterRegistry>()
//  is triggered.  Registering inside this call chain allows
//  TfRegistryManager::AddFunctionForUnload to track the unload function,
//  avoiding the "Couldn't add unload function" error.
// ============================================================================
static void AhogeShapeWriter_RegisterFn(UsdMayaPrimWriterRegistry*, void*)
{
#if defined(MAYAUSD_MINOR_VERSION) && MAYAUSD_MINOR_VERSION >= 25
    UsdMayaPrimWriterRegistry::Register(
        "ahogeShape",
        AhogeShapeWriter::CanExport,
        [](const MFnDependencyNode& depNodeFn,
           const SdfPath&           usdPath,
           UsdMayaWriteJobContext&  jobCtx) -> UsdMayaPrimWriterSharedPtr {
            return std::make_shared<AhogeShapeWriter>(depNodeFn, usdPath, jobCtx);
        });
#else
    UsdMayaPrimWriterRegistry::Register(
        "ahogeShape",
        [](const MFnDependencyNode& depNodeFn,
           const SdfPath&           usdPath,
           UsdMayaWriteJobContext&  jobCtx) -> UsdMayaPrimWriterSharedPtr {
            return std::make_shared<AhogeShapeWriter>(depNodeFn, usdPath, jobCtx);
        });
#endif
}

PXR_NAMESPACE_CLOSE_SCOPE

// ============================================================================
//  Maya plugin entry points
//  MayaUSD calls loadPlugin() via "mayaPlugin" in plugInfo.json.
//
//  We manually register our writer function with TfRegistryManager and then
//  trigger it via SubscribeTo.  This bypasses the ARCH_CONSTRUCTOR / .pxrctor
//  mechanism (which gets stripped by the linker on Windows) while keeping
//  the Register() call inside the SubscribeTo call chain so that
//  AddFunctionForUnload works correctly.
// ============================================================================
MStatus initializePlugin(MObject mobject)
{
    MFnPlugin plugin(mobject, "Vlad Tagintsev", "0.2.0", "Any");

    pxr::Tf_RegistryInitCtor("ahogeUsd");

    pxr::Tf_RegistryInit::Add(
        "ahogeUsd",
        reinterpret_cast<pxr::TfRegistryManager::RegistrationFunctionType>(
            pxr::AhogeShapeWriter_RegisterFn),
        "UsdMayaPrimWriterRegistry");

    pxr::TfRegistryManager::GetInstance().SubscribeTo<
        pxr::UsdMayaPrimWriterRegistry>();

    return MS::kSuccess;
}

MStatus uninitializePlugin(MObject /*mobject*/)
{
    pxr::Tf_RegistryInitDtor("ahogeUsd");
    return MS::kSuccess;
}
