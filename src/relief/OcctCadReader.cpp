// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "OcctCadReader.hpp"
#include <algorithm>
#include <filesystem>
#include <vector>

#ifdef DEGMILL_HAS_OPENCASCADE
#include <IGESControl_Reader.hxx>
#include <STEPControl_Reader.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <IMeshTools_Parameters.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Face.hxx>
#include <TopLoc_Location.hxx>
#include <BRep_Tool.hxx>
#include <Poly_Triangulation.hxx>
#include <Poly_Triangle.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <Standard_Version.hxx>
#endif

namespace degmill::relief {

bool OcctCadReader::isAvailable() noexcept {
#ifdef DEGMILL_HAS_OPENCASCADE
    return true;
#else
    return false;
#endif
}

bool OcctCadReader::isSupportedFormat(const std::string& filePath) {
    namespace fs = std::filesystem;
    std::string ext = fs::path(filePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return (ext == ".igs" || ext == ".iges" || ext == ".stp" || ext == ".step");
}

bool OcctCadReader::importCadFile(
    const std::string& filePath,
    Mesh3D& outMesh,
    double linearDeflectionMm,
    double angularDeflectionRad,
    std::string* errorMsg
) {
    outMesh.clear();

    if (!std::filesystem::exists(filePath)) {
        if (errorMsg) *errorMsg = "File does not exist: " + filePath;
        return false;
    }

#ifndef DEGMILL_HAS_OPENCASCADE
    (void)linearDeflectionMm;
    (void)angularDeflectionRad;
    if (errorMsg) {
        *errorMsg = "OpenCASCADE (OCCT) support is not compiled into this build. "
                    "Install libocct-data-exchange-dev and recompile.";
    }
    return false;
#else
    namespace fs = std::filesystem;
    std::string ext = fs::path(filePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    TopoDS_Shape shape;

    if (ext == ".igs" || ext == ".iges") {
        IGESControl_Reader reader;
        const IFSelect_ReturnStatus status = reader.ReadFile(filePath.c_str());
        if (status != IFSelect_RetDone) {
            if (errorMsg) *errorMsg = "Failed to parse IGES file via OpenCASCADE (status " + std::to_string(status) + ").";
            return false;
        }
        reader.TransferRoots();
        shape = reader.OneShape();
    } else if (ext == ".stp" || ext == ".step") {
        STEPControl_Reader reader;
        const IFSelect_ReturnStatus status = reader.ReadFile(filePath.c_str());
        if (status != IFSelect_RetDone) {
            if (errorMsg) *errorMsg = "Failed to parse STEP file via OpenCASCADE (status " + std::to_string(status) + ").";
            return false;
        }
        reader.TransferRoots();
        shape = reader.OneShape();
    } else {
        if (errorMsg) *errorMsg = "Unsupported CAD format: " + ext;
        return false;
    }

    if (shape.IsNull()) {
        if (errorMsg) *errorMsg = "CAD shape transferred is null or empty.";
        return false;
    }


    // CAM-grade adaptive tessellation with parallel execution & interior surface deflection
    const Standard_Real linDef = (linearDeflectionMm > 1e-5) ? linearDeflectionMm : 0.01;
    const Standard_Real angDef = (angularDeflectionRad > 1e-4) ? angularDeflectionRad : 0.05;

    IMeshTools_Parameters params;
    params.Deflection = linDef;
    params.Angle = angDef;
    params.DeflectionInterior = linDef;
    params.AngleInterior = angDef;
    params.ControlSurfaceDeflection = Standard_True;
#if defined(OCC_VERSION_HEX) && (OCC_VERSION_HEX >= 0x070800)
    params.EnableControlSurfaceDeflectionAllSurfaces = Standard_True;
#endif
    params.InParallel = Standard_True;
    params.CleanModel = Standard_True;
    params.InternalVerticesMode = Standard_True;

    BRepMesh_IncrementalMesh mesher(shape, params);

    // Extract triangulated mesh from all faces
    for (TopExp_Explorer exp(shape, TopAbs_FACE); exp.More(); exp.Next()) {
        const TopoDS_Face face = TopoDS::Face(exp.Current());
        TopLoc_Location loc;
        const Handle(Poly_Triangulation)& tri = BRep_Tool::Triangulation(face, loc);
        if (tri.IsNull() || tri->NbTriangles() == 0 || tri->NbNodes() == 0) {
            continue;
        }

        const gp_Trsf& trsf = loc.Transformation();
        const bool isReversed = (face.Orientation() == TopAbs_REVERSED);
        const int nbNodes = tri->NbNodes();

        std::vector<core::Point3D> points(nbNodes + 1);
        for (int i = 1; i <= nbNodes; ++i) {
            gp_Pnt p = tri->Node(i);
            p.Transform(trsf);
            points[i] = core::Point3D(p.X(), p.Y(), p.Z());
        }

        const int nbTriangles = tri->NbTriangles();
        outMesh.triangles.reserve(outMesh.triangles.size() + nbTriangles);

        for (int i = 1; i <= nbTriangles; ++i) {
            Standard_Integer n1 = 0, n2 = 0, n3 = 0;
            tri->Triangle(i).Get(n1, n2, n3);
            if (n1 >= 1 && n1 <= nbNodes && n2 >= 1 && n2 <= nbNodes && n3 >= 1 && n3 <= nbNodes) {
                if (isReversed) {
                    outMesh.triangles.emplace_back(points[n1], points[n3], points[n2]);
                } else {
                    outMesh.triangles.emplace_back(points[n1], points[n2], points[n3]);
                }
            }
        }
    }

    if (outMesh.empty()) {
        if (errorMsg) *errorMsg = "No triangulated faces could be extracted from CAD shape.";
        return false;
    }

    return true;
#endif
}

} // namespace degmill::relief
