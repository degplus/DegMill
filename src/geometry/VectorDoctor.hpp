// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>

namespace degmill::geometry {

struct OpenEndpointInfo {
    int polylineIndex{0};
    Point2D startPoint{0.0, 0.0};
    Point2D endPoint{0.0, 0.0};
    double gapDistance{0.0};
};

struct DuplicateNodeInfo {
    int polylineIndex{0};
    int nodeIndex1{0};
    int nodeIndex2{0};
    Point2D location{0.0, 0.0};
};

struct SelfIntersectionInfo {
    int polylineIndex{0};
    Point2D location{0.0, 0.0};
    int segmentIndex1{0};
    int segmentIndex2{0};
};

struct DuplicateVectorInfo {
    int primaryIndex{0};
    int duplicateIndex{0};
    Point2D representativePoint{0.0, 0.0};
};

struct DiagnosticReport {
    bool hasIssues{false};
    bool isOpen{false};
    std::vector<OpenEndpointInfo> openEndpoints;
    std::vector<DuplicateNodeInfo> duplicateNodes;
    std::vector<SelfIntersectionInfo> selfIntersections;
    std::vector<DuplicateVectorInfo> duplicateVectors;
    std::vector<Point2D> zeroLengthSegments;
};

struct RepairOptions {
    double tolerance{0.01};
    bool autoJoinEndpoints{true};
    bool removeDuplicates{true};
    bool resolveSelfIntersections{true};
};

class VectorDoctor {
public:
    static DiagnosticReport diagnose(const Polyline& poly, double tolerance = 0.01);
    static DiagnosticReport diagnoseLayer(const std::vector<Polyline>& paths, double tolerance = 0.01);

    static bool arePolylinesDuplicate(const Polyline& a, const Polyline& b, double tolerance = 0.01);
    static Polyline removeDuplicates(const Polyline& poly, double tolerance = 0.01);
    static std::vector<Polyline> deleteDuplicateVectors(const std::vector<Polyline>& paths, double tolerance = 0.01, size_t* outDeletedCount = nullptr);
    static std::vector<Polyline> autoJoin(const std::vector<Polyline>& paths, double tolerance = 0.05);
    static std::vector<Polyline> resolveSelfIntersections(const Polyline& poly);
    static std::vector<Polyline> repair(const Polyline& poly, const RepairOptions& options = {});
    static std::vector<Polyline> repairLayer(const std::vector<Polyline>& paths, const RepairOptions& options = {});
};

} // namespace degmill::geometry
