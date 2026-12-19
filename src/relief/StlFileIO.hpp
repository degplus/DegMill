// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "MeshProjector.hpp"
#include <string>

namespace degmill::relief {

enum class MeshExportFormat {
    WavefrontObj = 0,
    BinaryStl = 1,
    AsciiStl = 2
};

class StlFileIO {
public:
    // Importers
    static bool importStl(const std::string& filePath, Mesh3D& outMesh, std::string* errorMsg = nullptr);
    static bool importStlFromData(const uint8_t* data, size_t sizeBytes, Mesh3D& outMesh, std::string* errorMsg = nullptr);
    static bool importObj(const std::string& filePath, Mesh3D& outMesh, std::string* errorMsg = nullptr);
    static bool importObjFromData(const std::string& content, Mesh3D& outMesh, std::string* errorMsg = nullptr);

    // Path helper: enforces extension matching the user-selected export format dropdown
    [[nodiscard]] static std::string normalizeMeshExportPath(const std::string& filePath, MeshExportFormat format);

    // Exporter
    static bool exportHeightfieldToStl(
        const HeightfieldMatrix& matrix,
        const std::string& filePath,
        bool binary = true,
        bool createSolidBase = false,
        double baseZ = 0.0,
        std::string* errorMsg = nullptr
    );
};

} // namespace degmill::relief
