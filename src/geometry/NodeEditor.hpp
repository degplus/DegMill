// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>

namespace degmill::geometry {

enum class SelectedElement {
    None,
    NodeVertex,
    HandleIn,
    HandleOut
};

struct NodeSelection {
    int polylineIndex{-1};
    int nodeIndex{-1};
    SelectedElement element{SelectedElement::None};

    constexpr bool isValid() const noexcept {
        return polylineIndex >= 0 && nodeIndex >= 0 && element != SelectedElement::None;
    }

    constexpr bool operator==(const NodeSelection& other) const noexcept {
        return polylineIndex == other.polylineIndex &&
               nodeIndex == other.nodeIndex &&
               element == other.element;
    }
};

class NodeEditor {
public:
    explicit NodeEditor(std::vector<Polyline>& polylines);

    [[nodiscard]] NodeSelection hitTest(const Point2D& pos, double tolerance = 5.0) const;
    void setSelection(const NodeSelection& sel);
    void clearSelection();
    [[nodiscard]] const NodeSelection& currentSelection() const noexcept;

    bool moveSelected(const Point2D& newPos);
    bool setNodeType(int polyIndex, int nodeIndex, NodeType newType);
    bool insertNodeAlongSegment(int polyIndex, int segmentIndex, double t);
    bool deleteSelectedNode();
    bool splitPathAtSelectedNode();
    bool joinEndpoints(int polyIndex1, int polyIndex2, double tolerance = 0.1);
    bool closePolyline(int polyIndex);
    bool convertSpanToBezier(int polyIndex, int segmentIndex);
    bool convertSpanToLine(int polyIndex, int segmentIndex);
    bool convertSpanToArc(int polyIndex, int segmentIndex, double bulge = 0.41421356237309503);
    bool setSpanBulge(int polyIndex, int segmentIndex, double bulge);

private:
    std::vector<Polyline>& m_polylines;
    NodeSelection m_selection;
};

} // namespace degmill::geometry
