// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "NodeEditor.hpp"
#include "BezierCurve.hpp"
#include <algorithm>

namespace degmill::geometry {

NodeEditor::NodeEditor(std::vector<Polyline>& polylines)
    : m_polylines(polylines) {}

NodeSelection NodeEditor::hitTest(const Point2D& pos, double tolerance) const {
    // Check handles first
    for (size_t pi = 0; pi < m_polylines.size(); ++pi) {
        const auto& poly = m_polylines[pi];
        for (size_t ni = 0; ni < poly.pointCount(); ++ni) {
            const auto& node = poly.nodeAt(ni);
            if (node.hasHandleIn && node.handleIn.distanceTo(pos) <= tolerance) {
                return NodeSelection{static_cast<int>(pi), static_cast<int>(ni), SelectedElement::HandleIn};
            }
            if (node.hasHandleOut && node.handleOut.distanceTo(pos) <= tolerance) {
                return NodeSelection{static_cast<int>(pi), static_cast<int>(ni), SelectedElement::HandleOut};
            }
        }
    }

    // Check node vertices
    for (size_t pi = 0; pi < m_polylines.size(); ++pi) {
        const auto& poly = m_polylines[pi];
        for (size_t ni = 0; ni < poly.pointCount(); ++ni) {
            const auto& node = poly.nodeAt(ni);
            if (node.point.distanceTo(pos) <= tolerance) {
                return NodeSelection{static_cast<int>(pi), static_cast<int>(ni), SelectedElement::NodeVertex};
            }
        }
    }

    return NodeSelection{};
}

void NodeEditor::setSelection(const NodeSelection& sel) {
    m_selection = sel;
}

void NodeEditor::clearSelection() {
    m_selection = NodeSelection{};
}

const NodeSelection& NodeEditor::currentSelection() const noexcept {
    return m_selection;
}

bool NodeEditor::moveSelected(const Point2D& newPos) {
    if (!m_selection.isValid()) return false;
    if (m_selection.polylineIndex >= static_cast<int>(m_polylines.size())) return false;

    auto& poly = m_polylines[m_selection.polylineIndex];
    if (m_selection.nodeIndex >= static_cast<int>(poly.pointCount())) return false;

    auto& node = poly.nodeAt(m_selection.nodeIndex);

    switch (m_selection.element) {
    case SelectedElement::NodeVertex: {
        const Point2D delta = newPos - node.point;
        node.point = newPos;
        if (node.hasHandleIn) node.handleIn = node.handleIn + delta;
        if (node.hasHandleOut) node.handleOut = node.handleOut + delta;
        return true;
    }
    case SelectedElement::HandleIn: {
        node.handleIn = newPos;
        node.hasHandleIn = true;
        if (node.type == NodeType::Smooth) {
            CubicBezier::alignSmooth(node.point, node.handleIn, node.handleOut, true);
        } else if (node.type == NodeType::Symmetric) {
            CubicBezier::alignSymmetric(node.point, node.handleIn, node.handleOut, true);
        }
        return true;
    }
    case SelectedElement::HandleOut: {
        node.handleOut = newPos;
        node.hasHandleOut = true;
        if (node.type == NodeType::Smooth) {
            CubicBezier::alignSmooth(node.point, node.handleIn, node.handleOut, false);
        } else if (node.type == NodeType::Symmetric) {
            CubicBezier::alignSymmetric(node.point, node.handleIn, node.handleOut, false);
        }
        return true;
    }
    default:
        return false;
    }
}

bool NodeEditor::setNodeType(int polyIndex, int nodeIndex, NodeType newType) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    auto& poly = m_polylines[polyIndex];
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(poly.pointCount())) return false;

    auto& node = poly.nodeAt(nodeIndex);
    node.type = newType;

    const size_t n = poly.pointCount();
    const size_t selIdx = static_cast<size_t>(nodeIndex);
    const bool isClosed = poly.isClosed();
    const bool hasPrev = isClosed || (selIdx > 0);
    const bool hasNext = isClosed || (selIdx + 1 < n);
    const size_t prevIdx = (selIdx == 0) ? (isClosed ? n - 1 : 0) : selIdx - 1;
    const size_t nextIdx = (selIdx + 1 == n) ? (isClosed ? 0 : n - 1) : selIdx + 1;

    if (newType == NodeType::Corner) {
        if (hasPrev && !node.hasHandleIn) {
            auto& prevNode = poly.nodeAt(prevIdx);
            const Point2D vIn = prevNode.point - node.point;
            node.handleIn = node.point + vIn * (1.0 / 3.0);
            node.hasHandleIn = true;
            prevNode.outgoingSpan = SegmentType::Bezier;
            prevNode.bulge = 0.0;
            if (!prevNode.hasHandleOut) {
                prevNode.handleOut = prevNode.point + (node.point - prevNode.point) * (1.0 / 3.0);
                prevNode.hasHandleOut = true;
            }
        }
        if (hasNext && !node.hasHandleOut) {
            auto& nextNode = poly.nodeAt(nextIdx);
            const Point2D vOut = nextNode.point - node.point;
            node.handleOut = node.point + vOut * (1.0 / 3.0);
            node.hasHandleOut = true;
            node.outgoingSpan = SegmentType::Bezier;
            node.bulge = 0.0;
            if (!nextNode.hasHandleIn) {
                nextNode.handleIn = nextNode.point + (node.point - nextNode.point) * (1.0 / 3.0);
                nextNode.hasHandleIn = true;
            }
        }
    } else if (newType == NodeType::Smooth && node.hasHandleIn && node.hasHandleOut) {
        CubicBezier::alignSmooth(node.point, node.handleIn, node.handleOut, true);
    } else if (newType == NodeType::Symmetric && node.hasHandleIn && node.hasHandleOut) {
        CubicBezier::alignSymmetric(node.point, node.handleIn, node.handleOut, true);
    }
    return true;
}

bool NodeEditor::insertNodeAlongSegment(int polyIndex, int segmentIndex, double t) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    auto& poly = m_polylines[polyIndex];
    const size_t count = poly.pointCount();
    if (count < 2) return false;

    const size_t maxSeg = poly.isClosed() ? count : (count - 1);
    if (segmentIndex < 0 || static_cast<size_t>(segmentIndex) >= maxSeg) return false;

    const size_t nextIndex = (segmentIndex + 1) % count;
    auto& nodeA = poly.nodeAt(segmentIndex);
    auto& nodeB = poly.nodeAt(nextIndex);

    if (nodeA.hasHandleOut || nodeB.hasHandleIn) {
        Point2D hA = nodeA.hasHandleOut ? nodeA.handleOut : nodeA.point;
        Point2D hB = nodeB.hasHandleIn ? nodeB.handleIn : nodeB.point;
        CubicBezier bez(nodeA.point, hA, hB, nodeB.point);
        auto [left, right] = bez.subdivide(t);

        nodeA.handleOut = left.p1;
        nodeA.hasHandleOut = true;

        Node2D midNode(left.p3, NodeType::Smooth);
        midNode.handleIn = left.p2;
        midNode.hasHandleIn = true;
        midNode.handleOut = right.p1;
        midNode.hasHandleOut = true;

        nodeB.handleIn = right.p2;
        nodeB.hasHandleIn = true;

        poly.nodes().insert(poly.nodes().begin() + segmentIndex + 1, midNode);
    } else {
        Point2D pt = nodeA.point + (nodeB.point - nodeA.point) * t;
        Node2D midNode(pt, NodeType::Corner);
        poly.nodes().insert(poly.nodes().begin() + segmentIndex + 1, midNode);
    }
    return true;
}

bool NodeEditor::deleteSelectedNode() {
    if (!m_selection.isValid()) return false;
    if (m_selection.polylineIndex >= static_cast<int>(m_polylines.size())) return false;

    auto& poly = m_polylines[m_selection.polylineIndex];
    if (m_selection.nodeIndex >= static_cast<int>(poly.pointCount())) return false;

    poly.nodes().erase(poly.nodes().begin() + m_selection.nodeIndex);
    clearSelection();
    return true;
}

bool NodeEditor::splitPathAtSelectedNode() {
    if (!m_selection.isValid()) return false;
    if (m_selection.polylineIndex >= static_cast<int>(m_polylines.size())) return false;

    const int pi = m_selection.polylineIndex;
    const int ni = m_selection.nodeIndex;
    auto& poly = m_polylines[pi];
    const size_t count = poly.pointCount();
    if (count < 2) return false;

    if (poly.isClosed()) {
        std::vector<Node2D> reordered;
        reordered.reserve(count + 1);
        for (size_t i = 0; i < count; ++i) {
            reordered.push_back(poly.nodeAt((ni + i) % count));
        }
        reordered.push_back(poly.nodeAt(ni));
        poly.nodes() = std::move(reordered);
        poly.setClosed(false);
        clearSelection();
        return true;
    } else {
        if (ni > 0 && ni < static_cast<int>(count) - 1) {
            Polyline poly2(false);
            for (size_t i = ni; i < count; ++i) {
                poly2.addNode(poly.nodeAt(i));
            }
            poly.nodes().erase(poly.nodes().begin() + ni + 1, poly.nodes().end());
            m_polylines.insert(m_polylines.begin() + pi + 1, poly2);
            clearSelection();
            return true;
        }
    }
    return false;
}

bool NodeEditor::joinEndpoints(int polyIndex1, int polyIndex2, double tolerance) {
    if (polyIndex1 < 0 || polyIndex1 >= static_cast<int>(m_polylines.size())) return false;
    if (polyIndex2 < 0 || polyIndex2 >= static_cast<int>(m_polylines.size())) return false;

    if (polyIndex1 == polyIndex2) {
        auto& poly = m_polylines[polyIndex1];
        if (poly.pointCount() >= 3 && !poly.isClosed()) {
            if (poly.nodeAt(0).point.distanceTo(poly.nodeAt(poly.pointCount() - 1).point) <= tolerance) {
                poly.setClosed(true);
                return true;
            }
        }
        return false;
    }

    auto& p1 = m_polylines[polyIndex1];
    auto& p2 = m_polylines[polyIndex2];
    if (p1.empty() || p2.empty() || p1.isClosed() || p2.isClosed()) return false;

    Point2D s1 = p1.nodeAt(0).point;
    Point2D e1 = p1.nodeAt(p1.pointCount() - 1).point;
    Point2D s2 = p2.nodeAt(0).point;
    Point2D e2 = p2.nodeAt(p2.pointCount() - 1).point;

    // Case 1: e1 connects to s2
    if (e1.distanceTo(s2) <= tolerance) {
        for (size_t i = 0; i < p2.pointCount(); ++i) {
            p1.addNode(p2.nodeAt(i));
        }
        m_polylines.erase(m_polylines.begin() + polyIndex2);
        return true;
    }

    // Case 2: e1 connects to e2 (reverse p2)
    if (e1.distanceTo(e2) <= tolerance) {
        for (int i = static_cast<int>(p2.pointCount()) - 1; i >= 0; --i) {
            p1.addNode(p2.nodeAt(i));
        }
        m_polylines.erase(m_polylines.begin() + polyIndex2);
        return true;
    }

    // Case 3: s1 connects to e2 (p2 then p1)
    if (s1.distanceTo(e2) <= tolerance) {
        for (size_t i = 0; i < p1.pointCount(); ++i) {
            p2.addNode(p1.nodeAt(i));
        }
        m_polylines[polyIndex1] = p2;
        m_polylines.erase(m_polylines.begin() + polyIndex2);
        return true;
    }

    // Case 4: s1 connects to s2 (reverse p1 then append p2)
    if (s1.distanceTo(s2) <= tolerance) {
        p1.reverse();
        for (size_t i = 0; i < p2.pointCount(); ++i) {
            p1.addNode(p2.nodeAt(i));
        }
        m_polylines.erase(m_polylines.begin() + polyIndex2);
        return true;
    }

    return false;
}

bool NodeEditor::closePolyline(int polyIndex) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    m_polylines[polyIndex].setClosed(true);
    return true;
}

bool NodeEditor::convertSpanToBezier(int polyIndex, int segmentIndex) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    auto& poly = m_polylines[polyIndex];
    const size_t count = poly.pointCount();
    if (count < 2) return false;
    const size_t maxSeg = poly.isClosed() ? count : (count - 1);
    if (segmentIndex < 0 || static_cast<size_t>(segmentIndex) >= maxSeg) return false;

    const size_t nextIndex = (segmentIndex + 1) % count;
    auto& nA = poly.nodeAt(segmentIndex);
    auto& nB = poly.nodeAt(nextIndex);

    nA.outgoingSpan = SegmentType::Bezier;
    nA.bulge = 0.0;
    nA.handleOut = nA.point + (nB.point - nA.point) * (1.0 / 3.0);
    nA.hasHandleOut = true;
    nB.handleIn = nA.point + (nB.point - nA.point) * (2.0 / 3.0);
    nB.hasHandleIn = true;
    return true;
}

bool NodeEditor::convertSpanToLine(int polyIndex, int segmentIndex) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    auto& poly = m_polylines[polyIndex];
    const size_t count = poly.pointCount();
    if (count < 2) return false;
    const size_t maxSeg = poly.isClosed() ? count : (count - 1);
    if (segmentIndex < 0 || static_cast<size_t>(segmentIndex) >= maxSeg) return false;

    const size_t nextIndex = (segmentIndex + 1) % count;
    auto& nA = poly.nodeAt(segmentIndex);
    auto& nB = poly.nodeAt(nextIndex);

    nA.outgoingSpan = SegmentType::Line;
    nA.bulge = 0.0;
    nA.hasHandleOut = false;
    nB.hasHandleIn = false;
    return true;
}

bool NodeEditor::convertSpanToArc(int polyIndex, int segmentIndex, double bulge) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    auto& poly = m_polylines[polyIndex];
    const size_t count = poly.pointCount();
    if (count < 2) return false;
    const size_t maxSeg = poly.isClosed() ? count : (count - 1);
    if (segmentIndex < 0 || static_cast<size_t>(segmentIndex) >= maxSeg) return false;

    const size_t nextIndex = (segmentIndex + 1) % count;
    auto& nA = poly.nodeAt(segmentIndex);
    auto& nB = poly.nodeAt(nextIndex);

    nA.outgoingSpan = SegmentType::Arc;
    if (std::abs(bulge) < 1e-6) {
        bulge = 0.41421356237309503; // ~90 deg arc (tan(pi/8))
    }
    nA.bulge = bulge;
    nA.hasHandleOut = false;
    nB.hasHandleIn = false;
    return true;
}

bool NodeEditor::setSpanBulge(int polyIndex, int segmentIndex, double bulge) {
    if (polyIndex < 0 || polyIndex >= static_cast<int>(m_polylines.size())) return false;
    auto& poly = m_polylines[polyIndex];
    const size_t count = poly.pointCount();
    if (count < 2) return false;
    const size_t maxSeg = poly.isClosed() ? count : (count - 1);
    if (segmentIndex < 0 || static_cast<size_t>(segmentIndex) >= maxSeg) return false;

    auto& nA = poly.nodeAt(segmentIndex);
    nA.outgoingSpan = SegmentType::Arc;
    nA.bulge = bulge;
    return true;
}

} // namespace degmill::geometry
