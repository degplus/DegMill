// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <string>
#include <vector>
#include <memory>
#include "core/Types.hpp"
#include "core/Polyline.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/ReliefTypes.hpp"
#include "db/ToolDatabase.hpp"
#include "cam/Toolpath.hpp"

namespace degmill::io {

struct LegacyArtReliefLayerInfo {
    std::string name;
    bool isBackRelief{false};
    bool isVisible{true};
    relief::BlendMode blendMode{relief::BlendMode::Add};
    relief::HeightfieldMatrix matrix;
    float maxZ{0.0f};
    float minZ{0.0f};
};

struct LegacyArtModelInfo {
    int widthPoints{0};
    int heightPoints{0};
    double physicalWidthMm{100.0};
    double physicalHeightMm{100.0};
    double thicknessMm{15.0};
    core::ZZeroPosition zZeroPosition{core::ZZeroPosition::Top};
    double topOffsetMm{0.0};
    double bottomOffsetMm{0.0};
    core::OriginPosition originPosition{core::OriginPosition::BottomLeft};
    std::string version{""};
    std::vector<std::string> layerNames;
    std::vector<std::string> layerColors;
    std::vector<uint32_t> layerIds;
    bool hasVectors{false};
    size_t vectorCount{0};
    bool hasRelief{false};
    float maxZMm{0.0f};
    float minZMm{0.0f};
    bool hasToolpaths{false};
    bool hasPreview{false};
    std::vector<uint8_t> previewBgraData;
};

class LegacyArtReader {
public:
    LegacyArtReader() = default;
    ~LegacyArtReader() = default;

    // 1. Read Legacy .art Standalone Relief (.rlf)
    static bool loadRlfFile(
        const std::string& filePath,
        relief::HeightfieldMatrix& outRelief,
        std::string* errorMsg = nullptr
    );

    // Parse raw Legacy RLF binary stream
    static bool parseRlfData(
        const std::vector<uint8_t>& rlfBytes,
        relief::HeightfieldMatrix& outRelief,
        float* outMaxZ = nullptr,
        float* outMinZ = nullptr,
        std::string* errorMsg = nullptr,
        const std::string& h1FromVersionA = "",
        const std::string& h2FromVersionA = "",
        const uint8_t* ivFromVersionA = nullptr,
        uint32_t modeVal = 0
    );

    // 2. Read Legacy .art Project (.art)
    static bool inspectArtFile(
        const std::string& filePath,
        LegacyArtModelInfo& outInfo,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFile(
        const std::string& filePath,
        LegacyArtModelInfo& outInfo,
        relief::HeightfieldMatrix& outRelief,
        std::vector<core::Polyline>& outVectors,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFileLayers(
        const std::string& filePath,
        LegacyArtModelInfo& outInfo,
        std::vector<core::VectorLayer>& outLayers,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFileLayers(
        const std::string& filePath,
        LegacyArtModelInfo& outInfo,
        std::vector<core::VectorLayer>& outLayers,
        relief::HeightfieldMatrix* outRelief,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFileRelief(
        const std::string& filePath,
        LegacyArtModelInfo& outInfo,
        relief::HeightfieldMatrix& outRelief,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFileAllReliefLayers(
        const std::string& filePath,
        LegacyArtModelInfo& outInfo,
        std::vector<LegacyArtReliefLayerInfo>& outLayers,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFileToolpaths(
        const std::string& filePath,
        std::vector<cam::Toolpath>& outToolpaths,
        std::string* errorMsg = nullptr
    );

    static bool loadArtFileToolpathReferences(
        const std::string& filePath,
        const LegacyArtModelInfo& modelInfo,
        const std::vector<core::VectorLayer>& vectorLayers,
        std::vector<cam::Toolpath>& outToolpaths,
        std::string* errorMsg = nullptr
    );

    // 3. Read Legacy .art Tool Database (.tdb)
    static bool loadTdbFile(
        const std::string& filePath,
        std::vector<db::ToolDefinition>& outTools,
        std::string* errorMsg = nullptr
    );
};

} // namespace degmill::io
