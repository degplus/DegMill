// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "MeshProjector.hpp"
#include <string>

namespace degmill::relief {

/**
 * @brief Industrial CAD file reader for IGES (.igs/.iges) and STEP (.step/.stp)
 *        powered by OpenCASCADE Technology (OCCT) kernel.
 */
class OcctCadReader {
public:
    /**
     * @brief Import an IGES or STEP file into a triangulated 3D mesh.
     * @param filePath Path to the CAD file.
     * @param outMesh Output 3D mesh populated with triangles.
     * @param linearDeflectionMm Linear deflection tolerance for meshing (default 0.02 mm).
     * @param angularDeflectionRad Angular deflection tolerance for meshing (default 0.08 rad / ~4.6 deg).
     * @param errorMsg Optional output error message if import fails.
     * @return true on success with non-empty mesh, false otherwise.
     */
    [[nodiscard]] static bool importCadFile(
        const std::string& filePath,
        Mesh3D& outMesh,
        double linearDeflectionMm = 0.01,
        double angularDeflectionRad = 0.05,
        std::string* errorMsg = nullptr
    );

    /**
     * @brief Checks if the given file extension is supported by this reader.
     */
    [[nodiscard]] static bool isSupportedFormat(const std::string& filePath);

    /**
     * @brief Checks if OpenCASCADE support was compiled into the binary.
     */
    [[nodiscard]] static bool isAvailable() noexcept;
};

} // namespace degmill::relief
