// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "MeshProjector.hpp"
#include <string>

namespace degmill::relief {

class IgesReader {
public:
    [[nodiscard]] static bool importIges(
        const std::string& filePath,
        Mesh3D& outMesh,
        std::string* errorMsg = nullptr
    );
};

} // namespace degmill::relief
