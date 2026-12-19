// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "CadFileIO.hpp"
#include "BezierCurve.hpp"
#include "VectorDoctor.hpp"
#include "TransformEngine.hpp"
#include "BiarcConverter.hpp"
#include "ArcOffsetEngine.hpp"
#include "SplineEngine.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <cmath>
#include <map>
#include <unordered_map>
#include <charconv>
#include <string_view>
#include <locale>
#include <algorithm>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QString>
#include <QTransform>
#include <QXmlStreamReader>

namespace degmill::geometry {

namespace {

std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

double parseDoubleC(std::string_view str, double defaultVal = 0.0) {
    while (!str.empty() && std::isspace(static_cast<unsigned char>(str.front()))) str.remove_prefix(1);
    while (!str.empty() && std::isspace(static_cast<unsigned char>(str.back()))) str.remove_suffix(1);
    if (str.empty()) return defaultVal;
    if (str.front() == '+') str.remove_prefix(1);
    double val = 0.0;
    auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), val);
    if (ec == std::errc()) {
        return val;
    }
    std::string s(str);
    std::istringstream ss(s);
    ss.imbue(std::locale::classic());
    if (ss >> val) return val;
    return defaultVal;
}

void appendSvgArc(
    Polyline& poly,
    Point2D p1,
    Point2D p2,
    double rx,
    double ry,
    double xAxisRotationDeg,
    bool largeArcFlag,
    bool sweepFlag
) {
    if (p1.distanceTo(p2) < 1e-9) return;
    if (std::abs(rx) < 1e-9 || std::abs(ry) < 1e-9) {
        poly.addPoint(p2);
        return;
    }

    rx = std::abs(rx);
    ry = std::abs(ry);
    const double phi = xAxisRotationDeg * (std::numbers::pi / 180.0);
    const double cosPhi = std::cos(phi);
    const double sinPhi = std::sin(phi);

    // Step 1: Compute (x1', y1')
    const double dx = (p1.x - p2.x) / 2.0;
    const double dy = (p1.y - p2.y) / 2.0;
    const double x1p = cosPhi * dx + sinPhi * dy;
    const double y1p = -sinPhi * dx + cosPhi * dy;

    // Ensure radii are large enough
    double lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lambda > 1.0) {
        double sqrtLambda = std::sqrt(lambda);
        rx *= sqrtLambda;
        ry *= sqrtLambda;
    }

    // Step 2: Compute (cx', cy')
    const double rxSq = rx * rx;
    const double rySq = ry * ry;
    const double x1pSq = x1p * x1p;
    const double y1pSq = y1p * y1p;

    double num = rxSq * rySq - rxSq * y1pSq - rySq * x1pSq;
    double den = rxSq * y1pSq + rySq * x1pSq;
    double sq = 0.0;
    if (den > 1e-12) {
        sq = std::sqrt(std::max(0.0, num / den));
    }
    const double sign = (largeArcFlag != sweepFlag) ? 1.0 : -1.0;
    const double cxp = sign * sq * (rx * y1p / ry);
    const double cyp = sign * sq * (-ry * x1p / rx);

    // Step 3: Compute (cx, cy)
    const double cx = cosPhi * cxp - sinPhi * cyp + (p1.x + p2.x) / 2.0;
    const double cy = sinPhi * cxp + cosPhi * cyp + (p1.y + p2.y) / 2.0;

    // Step 4: Compute theta1 and deltaTheta
    auto angleVec = [](double ux, double uy, double vx, double vy) {
        double dot = ux * vx + uy * vy;
        double len = std::hypot(ux, uy) * std::hypot(vx, vy);
        if (len < 1e-12) return 0.0;
        double cosVal = std::clamp(dot / len, -1.0, 1.0);
        double ang = std::acos(cosVal);
        if ((ux * vy - uy * vx) < 0.0) ang = -ang;
        return ang;
    };

    const double theta1 = angleVec(1.0, 0.0, (x1p - cxp) / rx, (y1p - cyp) / ry);
    double dTheta = angleVec((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry);

    if (!sweepFlag && dTheta > 0.0) {
        dTheta -= 2.0 * std::numbers::pi;
    } else if (sweepFlag && dTheta < 0.0) {
        dTheta += 2.0 * std::numbers::pi;
    }

    // Check if circular arc (no rotation or isotropic radius)
    const bool isCircular = (std::abs(rx - ry) / std::max(rx, ry) < 1e-4);

    if (isCircular) {
        if (std::abs(dTheta) <= std::numbers::pi + 1e-6) {
            double bulge = std::tan(dTheta * 0.25);
            if (!poly.empty()) {
                poly.nodeAt(poly.pointCount() - 1).outgoingSpan = SegmentType::Arc;
                poly.nodeAt(poly.pointCount() - 1).bulge = bulge;
            }
            poly.addPoint(p2);
        } else {
            // Split into two spans of dTheta / 2
            double halfTheta = dTheta * 0.5;
            double midAngle = theta1 + halfTheta;
            Point2D pMid(cx + rx * std::cos(midAngle), cy + ry * std::sin(midAngle));
            double bulge = std::tan(halfTheta * 0.25);
            if (!poly.empty()) {
                poly.nodeAt(poly.pointCount() - 1).outgoingSpan = SegmentType::Arc;
                poly.nodeAt(poly.pointCount() - 1).bulge = bulge;
            }
            Node2D midNode(pMid, NodeType::Smooth, SegmentType::Arc, bulge);
            poly.addNode(midNode);
            poly.addPoint(p2);
        }
    } else {
        // Elliptical arc: sample along ellipse parameter
        int segments = std::clamp(static_cast<int>(std::abs(dTheta) / (std::numbers::pi / 16.0)), 8, 64);
        for (int i = 1; i <= segments; ++i) {
            double t = static_cast<double>(i) / static_cast<double>(segments);
            double angle = theta1 + t * dTheta;
            double ex = rx * std::cos(angle);
            double ey = ry * std::sin(angle);
            double px = cx + cosPhi * ex - sinPhi * ey;
            double py = cy + sinPhi * ex + cosPhi * ey;
            poly.addPoint(px, py);
        }
    }
}

std::vector<Point2D> parseSvgPoints(std::string_view str) {
    std::vector<Point2D> pts;
    std::vector<double> vals;
    size_t idx = 0;
    const size_t len = str.size();
    while (idx < len) {
        char ch = str[idx];
        if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',') {
            idx++;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(ch)) || ch == '-' || ch == '+' || ch == '.') {
            size_t start = idx;
            if (ch == '-' || ch == '+') idx++;
            bool seenDot = false;
            while (idx < len && (std::isdigit(static_cast<unsigned char>(str[idx])) || (!seenDot && str[idx] == '.'))) {
                if (str[idx] == '.') seenDot = true;
                idx++;
            }
            if (idx < len && (str[idx] == 'e' || str[idx] == 'E')) {
                idx++;
                if (idx < len && (str[idx] == '-' || str[idx] == '+')) idx++;
                while (idx < len && std::isdigit(static_cast<unsigned char>(str[idx]))) idx++;
            }
            vals.push_back(parseDoubleC(str.substr(start, idx - start)));
        } else {
            idx++;
        }
    }
    for (size_t i = 0; i + 1 < vals.size(); i += 2) {
        pts.emplace_back(vals[i], vals[i + 1]);
    }
    return pts;
}

} // namespace

bool CadFileIO::importDXF(
    const std::string& filePath,
    std::vector<VectorLayer>& outLayers,
    const CadImportOptions& options
) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;

    std::map<std::string, std::vector<Polyline>> layerMap;
    std::string line;
    int code = -1;
    std::string value;

    bool inEntities = false;
    bool inHeader = false;
    bool hasInsUnits = false;
    int insUnitsVal = 0;
    std::string lastHeaderVar = "";
    double effectiveScale = options.scaleFactor;
    std::string currentEntity = "";
    std::string currentLayer = "0";

    // Entity state accumulators
    Point2D ptStart{0, 0}, ptEnd{0, 0}, ptCenter{0, 0};
    double radius = 0.0, angle1 = 0.0, angle2 = 0.0;
    bool isClosed = false;
    std::vector<Point2D> polyPts;
    std::vector<double> bulges;
    double currentBulge = 0.0;
    bool inVertex = false;

    // SPLINE accumulators
    std::vector<Point2D> splineControlPts;
    std::vector<Point2D> splineFitPts;
    std::vector<double> splineKnots;
    int splineDegree = 3;

    auto flushEntity = [&]() {
        if (currentEntity == "LINE") {
            Polyline linePoly(false);
            linePoly.addPoint(ptStart.x * effectiveScale, ptStart.y * effectiveScale);
            linePoly.addPoint(ptEnd.x * effectiveScale, ptEnd.y * effectiveScale);
            layerMap[currentLayer].push_back(linePoly);
        } else if (currentEntity == "CIRCLE") {
            Point2D c(ptCenter.x * effectiveScale, ptCenter.y * effectiveScale);
            layerMap[currentLayer].push_back(createCircle(c, radius * effectiveScale));
        } else if (currentEntity == "ARC") {
            Point2D c(ptCenter.x * effectiveScale, ptCenter.y * effectiveScale);
            double a1Rad = angle1 * (std::numbers::pi / 180.0);
            double a2Rad = angle2 * (std::numbers::pi / 180.0);
            layerMap[currentLayer].push_back(createArcCenter(c, radius * effectiveScale, a1Rad, a2Rad, false));
        } else if (currentEntity == "LWPOLYLINE" || currentEntity == "POLYLINE") {
            if (!polyPts.empty()) {
                while (bulges.size() < polyPts.size()) {
                    bulges.push_back(currentBulge);
                    currentBulge = 0.0;
                }
                Polyline poly(isClosed);
                for (size_t i = 0; i < polyPts.size(); ++i) {
                    Node2D node(Point2D(polyPts[i].x * effectiveScale, polyPts[i].y * effectiveScale));
                    const double b = (i < bulges.size()) ? bulges[i] : 0.0;
                    if (std::abs(b) > 1e-9) {
                        node.outgoingSpan = SegmentType::Arc;
                        node.bulge = b;
                    }
                    poly.addNode(node);
                }
                layerMap[currentLayer].push_back(poly);
            }
        } else if (currentEntity == "ELLIPSE") {
            Point2D c = ptCenter * effectiveScale;
            double a = std::hypot(ptEnd.x, ptEnd.y) * effectiveScale;
            double b = a * radius;
            double rotDeg = std::atan2(ptEnd.y, ptEnd.x) * (180.0 / std::numbers::pi);
            if (a > 1e-6 && b > 1e-6) {
                layerMap[currentLayer].push_back(createEllipse(c, a, b, rotDeg, 64));
            }
        } else if (currentEntity == "SPLINE") {
            if (splineControlPts.size() == 4 && splineDegree == 3) {
                // Exact cubic Bézier curve from 4-control-point degree-3 spline
                Polyline bezPoly(isClosed);
                Node2D startNode(splineControlPts[0] * effectiveScale, NodeType::Smooth);
                startNode.outgoingSpan = SegmentType::Bezier;
                startNode.hasHandleOut = true;
                startNode.handleOut = splineControlPts[1] * effectiveScale;
                bezPoly.addNode(startNode);

                Node2D endNode(splineControlPts[3] * effectiveScale, NodeType::Smooth);
                endNode.hasHandleIn = true;
                endNode.handleIn = splineControlPts[2] * effectiveScale;
                bezPoly.addNode(endNode);

                layerMap[currentLayer].push_back(bezPoly);
            } else if (splineControlPts.size() > 4 && splineDegree >= 2 && !splineKnots.empty()) {
                // Continuous B-Spline evaluation via De Boor's algorithm
                const int p = splineDegree;
                const int n = static_cast<int>(splineControlPts.size());
                const auto& U = splineKnots;
                if (U.size() >= static_cast<size_t>(n + p + 1)) {
                    std::vector<Point2D> evaluatedPts;
                    const double tMin = U[p];
                    const double tMax = U[n];
                    const int numSamples = std::max(24, (n - p) * 16);
                    for (int step = 0; step <= numSamples; ++step) {
                        double t = tMin + (tMax - tMin) * (static_cast<double>(step) / numSamples);
                        if (step == numSamples) t = tMax - 1e-9;
                        int k = p;
                        while (k < n && U[k + 1] <= t) ++k;
                        if (k >= n) k = n - 1;

                        std::vector<Point2D> d(p + 1);
                        for (int i = 0; i <= p; ++i) {
                            d[i] = splineControlPts[k - p + i];
                        }
                        for (int r = 1; r <= p; ++r) {
                            for (int i = p; i >= r; --i) {
                                int knotIdx = k - p + i;
                                double denom = U[knotIdx + p + 1 - r] - U[knotIdx];
                                double alpha = (std::abs(denom) > 1e-12) ? (t - U[knotIdx]) / denom : 0.0;
                                d[i] = d[i - 1] * (1.0 - alpha) + d[i] * alpha;
                            }
                        }
                        evaluatedPts.push_back(d[p] * effectiveScale);
                    }
                    if (evaluatedPts.size() >= 2) {
                        Polyline rawPoly(isClosed);
                        for (const auto& pt : evaluatedPts) rawPoly.addPoint(pt);
                        Polyline fitted = SplineEngine::splinePolyline(rawPoly, 0.010);
                        layerMap[currentLayer].push_back(fitted);
                    }
                } else {
                    Polyline poly(isClosed);
                    for (const auto& pt : splineControlPts) poly.addPoint(pt * effectiveScale);
                    layerMap[currentLayer].push_back(poly);
                }
            } else if (!splineFitPts.empty()) {
                Polyline fitPoly(isClosed);
                for (const auto& pt : splineFitPts) fitPoly.addPoint(pt * effectiveScale);
                Polyline fitted = SplineEngine::splinePolyline(fitPoly, 0.010);
                layerMap[currentLayer].push_back(fitted);
            } else if (polyPts.size() >= 2) {
                Polyline splinePoly(isClosed);
                for (const auto& p : polyPts) {
                    splinePoly.addPoint(p.x * effectiveScale, p.y * effectiveScale);
                }
                layerMap[currentLayer].push_back(splinePoly);
            }
        }
        currentEntity = "";
        polyPts.clear();
        splineControlPts.clear();
        splineFitPts.clear();
        splineKnots.clear();
        splineDegree = 3;
        bulges.clear();
        currentBulge = 0.0;
        isClosed = false;
        radius = 0.0;
        angle1 = 0.0;
        angle2 = 0.0;
        inVertex = false;
    };

    while (std::getline(file, line)) {
        std::string codeStr = trim(line);
        if (codeStr.empty()) continue;
        try {
            code = std::stoi(codeStr);
        } catch (...) {
            continue;
        }

        if (!std::getline(file, value)) break;
        value = trim(value);

        if (code == 0) {
            if (inEntities) {
                if (currentEntity == "POLYLINE" && value == "VERTEX") {
                    if (!polyPts.empty() && bulges.size() < polyPts.size()) {
                        bulges.push_back(currentBulge);
                        currentBulge = 0.0;
                    }
                    inVertex = true;
                } else if (value == "SEQEND") {
                    if (!polyPts.empty() && bulges.size() < polyPts.size()) {
                        bulges.push_back(currentBulge);
                        currentBulge = 0.0;
                    }
                    flushEntity();
                } else {
                    flushEntity();
                    if (value == "SECTION") {
                        // Next code 2 will tell us section name
                    } else if (value == "ENDSEC") {
                        inEntities = false;
                    } else if (value == "EOF") {
                        break;
                    } else {
                        currentEntity = value;
                        currentLayer = "0";
                    }
                }
            } else if (value == "SECTION") {
                // Next code 2
            } else if (value == "ENDSEC") {
                inEntities = false;
                inHeader = false;
            } else if (value == "EOF") {
                break;
            }
        } else if (code == 2 && value == "HEADER") {
            inHeader = true;
        } else if (inHeader) {
            if (code == 9) {
                lastHeaderVar = value;
            } else if (code == 70 && lastHeaderVar == "$INSUNITS") {
                try {
                    insUnitsVal = std::stoi(value);
                    hasInsUnits = true;
                    if (options.unitMode == VectorImportUnitMode::Auto &&
                        std::abs(options.scaleFactor - 1.0) < 1e-6) {
                        switch (insUnitsVal) {
                            case 1: effectiveScale = 25.4; break;   // Inches
                            case 2: effectiveScale = 304.8; break;  // Feet
                            case 4: effectiveScale = 1.0; break;    // Millimeters
                            case 5: effectiveScale = 10.0; break;   // Centimeters
                            case 6: effectiveScale = 1000.0; break; // Meters
                            default: break;
                        }
                    }
                } catch (...) {}
            }
        } else if (code == 2 && value == "ENTITIES") {
            if (options.unitMode != VectorImportUnitMode::Auto) {
                VectorImportMetadata dummyMeta;
                effectiveScale = unitModeToMmScale(options.unitMode, dummyMeta, options.defaultUnit) * options.scaleFactor;
            } else if (std::abs(options.scaleFactor - 1.0) < 1e-6 &&
                (!hasInsUnits || insUnitsVal == 0) &&
                options.defaultUnit == core::Unit::Inches) {
                effectiveScale = 25.4;
            }
            inEntities = true;
        } else if (inEntities) {
            if (code == 8) {
                currentLayer = value;
            } else if (code == 10) {
                double x = parseDoubleC(value);
                if (currentEntity == "LINE") ptStart.x = x;
                else if (currentEntity == "CIRCLE" || currentEntity == "ARC" || currentEntity == "ELLIPSE") ptCenter.x = x;
                else if (currentEntity == "LWPOLYLINE") {
                    if (!polyPts.empty() && bulges.size() < polyPts.size()) {
                        bulges.push_back(currentBulge);
                        currentBulge = 0.0;
                    }
                    polyPts.push_back(Point2D(x, 0.0));
                } else if (currentEntity == "POLYLINE" && inVertex) {
                    polyPts.push_back(Point2D(x, 0.0));
                } else if (currentEntity == "SPLINE") {
                    splineControlPts.push_back(Point2D(x, 0.0));
                }
            } else if (code == 20) {
                double y = parseDoubleC(value);
                if (currentEntity == "LINE") ptStart.y = y;
                else if (currentEntity == "CIRCLE" || currentEntity == "ARC" || currentEntity == "ELLIPSE") ptCenter.y = y;
                else if (currentEntity == "LWPOLYLINE" || (currentEntity == "POLYLINE" && inVertex)) {
                    if (!polyPts.empty()) polyPts.back().y = y;
                } else if (currentEntity == "SPLINE") {
                    if (!splineControlPts.empty()) splineControlPts.back().y = y;
                }
            } else if (code == 11) {
                double x = parseDoubleC(value);
                ptEnd.x = x;
                if (currentEntity == "SPLINE") {
                    splineFitPts.push_back(Point2D(x, 0.0));
                }
            } else if (code == 21) {
                double y = parseDoubleC(value);
                ptEnd.y = y;
                if (currentEntity == "SPLINE" && !splineFitPts.empty()) {
                    splineFitPts.back().y = y;
                }
            } else if (code == 40) {
                if (currentEntity == "SPLINE") {
                    splineKnots.push_back(parseDoubleC(value));
                } else {
                    radius = parseDoubleC(value);
                }
            } else if (code == 41) {
                angle1 = parseDoubleC(value);
            } else if (code == 42) {
                if (currentEntity == "ELLIPSE") {
                    angle2 = parseDoubleC(value);
                } else {
                    currentBulge = parseDoubleC(value);
                }
            } else if (code == 50) {
                angle1 = parseDoubleC(value);
            } else if (code == 51) {
                angle2 = parseDoubleC(value);
            } else if (code == 70) {
                int flags = 0;
                try { flags = std::stoi(value); } catch (...) {}
                if (flags & 1) isClosed = true;
            } else if (code == 71 && currentEntity == "SPLINE") {
                try { splineDegree = std::stoi(value); } catch (...) {}
            }
        }
    }
    flushEntity();

    outLayers.clear();
    for (auto& [name, polylines] : layerMap) {
        VectorLayer layer;
        layer.name = name;
        layer.color = "#000000";
        if (options.joinLinesIntoPolylines) {
            layer.polylines = VectorDoctor::autoJoin(polylines, options.joinTolerance);
        } else {
            layer.polylines = std::move(polylines);
        }
        outLayers.push_back(std::move(layer));
    }

    if (outLayers.empty()) {
        VectorLayer defaultLayer;
        defaultLayer.name = "Layer 0";
        outLayers.push_back(defaultLayer);
    }

    return true;
}

bool CadFileIO::exportDXF(
    const std::string& filePath,
    const std::vector<VectorLayer>& layers,
    const CadExportOptions& options
) {
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file.imbue(std::locale::classic());

    // Header
    file << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1032\n0\nENDSEC\n";

    // Tables & Layers
    file << "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n70\n" << layers.size() << "\n";
    for (const auto& layer : layers) {
        file << "0\nLAYER\n2\n" << layer.name << "\n70\n0\n62\n7\n6\nCONTINUOUS\n";
    }
    file << "0\nENDTAB\n0\nENDSEC\n";

    // Entities
    file << "0\nSECTION\n2\nENTITIES\n";
    for (const auto& layer : layers) {
        for (const auto& poly : layer.polylines) {
            const size_t count = poly.pointCount();
            if (count < 2) continue;

            Polyline polyToExport = poly;
            bool hasBeziers = false;
            for (size_t i = 0; i < count; ++i) {
                const auto& n = poly.nodeAt(i);
                if (n.hasHandleOut || n.hasHandleIn || n.outgoingSpan == SegmentType::Bezier) {
                    hasBeziers = true;
                    break;
                }
            }
            if (hasBeziers) {
                const auto segs = BiarcConverter::convertPolyline(poly, 0.05);
                polyToExport = ArcOffsetEngine::toPolyline(segs, poly.isClosed());
            }

            const size_t exportCount = polyToExport.pointCount();
            if (exportCount < 2) continue;

            file << "0\nLWPOLYLINE\n";
            file << "8\n" << layer.name << "\n";
            file << "90\n" << exportCount << "\n";
            file << "70\n" << (polyToExport.isClosed() ? 1 : 0) << "\n";

            for (size_t i = 0; i < exportCount; ++i) {
                const auto& node = polyToExport.nodeAt(i);
                Point2D pt = node.point * options.scaleFactor;
                file << "10\n" << std::fixed << std::setprecision(6) << pt.x << "\n";
                file << "20\n" << std::fixed << std::setprecision(6) << pt.y << "\n";
                if (node.outgoingSpan == SegmentType::Arc && std::abs(node.bulge) > 1e-9) {
                    file << "42\n" << std::fixed << std::setprecision(6) << node.bulge << "\n";
                }
            }
        }
    }
    file << "0\nENDSEC\n0\nEOF\n";

    return true;
}

std::vector<Polyline> CadFileIO::parseSvgPath(const std::string& pathData) {
    std::vector<Polyline> polylines;
    Polyline currentPoly(false);
    Point2D currentPt(0, 0);
    Point2D subpathStart(0, 0);
    Point2D lastCtrlPt(0, 0);
    char lastCmd = '\0';

    std::vector<std::string> tokens;
    size_t idx = 0;
    const size_t len = pathData.length();

    while (idx < len) {
        char ch = pathData[idx];
        if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',') {
            idx++;
            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(ch))) {
            tokens.push_back(std::string(1, ch));
            idx++;
        } else if (std::isdigit(static_cast<unsigned char>(ch)) || ch == '-' || ch == '+' || ch == '.') {
            size_t start = idx;
            if (ch == '-' || ch == '+') idx++;
            bool seenDot = false;
            while (idx < len && (std::isdigit(static_cast<unsigned char>(pathData[idx])) || (!seenDot && pathData[idx] == '.'))) {
                if (pathData[idx] == '.') seenDot = true;
                idx++;
            }
            if (idx < len && (pathData[idx] == 'e' || pathData[idx] == 'E')) {
                idx++;
                if (idx < len && (pathData[idx] == '-' || pathData[idx] == '+')) idx++;
                while (idx < len && std::isdigit(static_cast<unsigned char>(pathData[idx]))) idx++;
            }
            tokens.push_back(pathData.substr(start, idx - start));
        } else {
            idx++;
        }
    }

    size_t tIdx = 0;
    auto nextNum = [&]() -> double {
        if (tIdx < tokens.size()) {
            return parseDoubleC(tokens[tIdx++]);
        }
        return 0.0;
    };
    auto nextArcFlag = [&]() -> bool {
        if (tIdx >= tokens.size()) return false;
        std::string& tok = tokens[tIdx];
        if (tok.size() > 1 && (tok[0] == '0' || tok[0] == '1')) {
            const bool flag = (tok[0] == '1');
            tok.erase(0, 1);
            return flag;
        }
        return parseDoubleC(tokens[tIdx++]) > 0.5;
    };

    while (tIdx < tokens.size()) {
        std::string tok = tokens[tIdx++];
        char cmd = tok[0];
        if (!std::isalpha(static_cast<unsigned char>(cmd))) {
            // Implicit repeated command
            tIdx--;
            if (lastCmd == 'M') cmd = 'L';
            else if (lastCmd == 'm') cmd = 'l';
            else cmd = lastCmd;
        }

        switch (cmd) {
        case 'M':
        case 'm': {
            if (!currentPoly.empty()) {
                polylines.push_back(currentPoly);
                currentPoly = Polyline(false);
            }
            double x = nextNum();
            double y = nextNum();
            if (cmd == 'm') {
                currentPt = currentPt + Point2D(x, y);
            } else {
                currentPt = Point2D(x, y);
            }
            subpathStart = currentPt;
            currentPoly.addPoint(currentPt);
            lastCmd = (cmd == 'M') ? 'L' : 'l';
            break;
        }
        case 'L':
        case 'l': {
            double x = nextNum();
            double y = nextNum();
            if (cmd == 'l') {
                currentPt = currentPt + Point2D(x, y);
            } else {
                currentPt = Point2D(x, y);
            }
            currentPoly.addPoint(currentPt);
            lastCmd = cmd;
            break;
        }
        case 'H':
        case 'h': {
            double x = nextNum();
            if (cmd == 'h') currentPt.x += x;
            else currentPt.x = x;
            currentPoly.addPoint(currentPt);
            lastCmd = cmd;
            break;
        }
        case 'V':
        case 'v': {
            double y = nextNum();
            if (cmd == 'v') currentPt.y += y;
            else currentPt.y = y;
            currentPoly.addPoint(currentPt);
            lastCmd = cmd;
            break;
        }
        case 'C':
        case 'c': {
            double x1 = nextNum(), y1 = nextNum();
            double x2 = nextNum(), y2 = nextNum();
            double x = nextNum(), y = nextNum();

            Point2D p1 = (cmd == 'c') ? currentPt + Point2D(x1, y1) : Point2D(x1, y1);
            Point2D p2 = (cmd == 'c') ? currentPt + Point2D(x2, y2) : Point2D(x2, y2);
            Point2D endPt = (cmd == 'c') ? currentPt + Point2D(x, y) : Point2D(x, y);

            if (currentPoly.empty()) {
                currentPoly.addPoint(currentPt);
            }
            auto& prevNode = currentPoly.nodes().back();
            prevNode.hasHandleOut = true;
            prevNode.handleOut = p1;
            prevNode.outgoingSpan = SegmentType::Bezier;
            prevNode.type = NodeType::Smooth;

            Node2D endNode(endPt, NodeType::Smooth);
            endNode.hasHandleIn = true;
            endNode.handleIn = p2;
            currentPoly.addNode(endNode);

            lastCtrlPt = p2;
            currentPt = endPt;
            lastCmd = cmd;
            break;
        }
        case 'S':
        case 's': {
            double x2 = nextNum(), y2 = nextNum();
            double x = nextNum(), y = nextNum();

            Point2D p1 = currentPt;
            if (lastCmd == 'C' || lastCmd == 'c' || lastCmd == 'S' || lastCmd == 's') {
                p1 = currentPt + (currentPt - lastCtrlPt);
            }

            Point2D p2 = (cmd == 's') ? currentPt + Point2D(x2, y2) : Point2D(x2, y2);
            Point2D endPt = (cmd == 's') ? currentPt + Point2D(x, y) : Point2D(x, y);

            if (currentPoly.empty()) {
                currentPoly.addPoint(currentPt);
            }
            auto& prevNode = currentPoly.nodes().back();
            prevNode.hasHandleOut = true;
            prevNode.handleOut = p1;
            prevNode.outgoingSpan = SegmentType::Bezier;
            prevNode.type = NodeType::Smooth;

            Node2D endNode(endPt, NodeType::Smooth);
            endNode.hasHandleIn = true;
            endNode.handleIn = p2;
            currentPoly.addNode(endNode);

            lastCtrlPt = p2;
            currentPt = endPt;
            lastCmd = cmd;
            break;
        }
        case 'Q':
        case 'q': {
            double x1 = nextNum(), y1 = nextNum();
            double x = nextNum(), y = nextNum();

            Point2D q = (cmd == 'q') ? currentPt + Point2D(x1, y1) : Point2D(x1, y1);
            Point2D endPt = (cmd == 'q') ? currentPt + Point2D(x, y) : Point2D(x, y);

            Point2D p1 = currentPt + (q - currentPt) * (2.0 / 3.0);
            Point2D p2 = endPt + (q - endPt) * (2.0 / 3.0);

            if (currentPoly.empty()) {
                currentPoly.addPoint(currentPt);
            }
            auto& prevNode = currentPoly.nodes().back();
            prevNode.hasHandleOut = true;
            prevNode.handleOut = p1;
            prevNode.outgoingSpan = SegmentType::Bezier;
            prevNode.type = NodeType::Smooth;

            Node2D endNode(endPt, NodeType::Smooth);
            endNode.hasHandleIn = true;
            endNode.handleIn = p2;
            currentPoly.addNode(endNode);

            lastCtrlPt = q;
            currentPt = endPt;
            lastCmd = cmd;
            break;
        }
        case 'T':
        case 't': {
            double x = nextNum(), y = nextNum();

            Point2D q = currentPt;
            if (lastCmd == 'Q' || lastCmd == 'q' || lastCmd == 'T' || lastCmd == 't') {
                q = currentPt + (currentPt - lastCtrlPt);
            }
            Point2D endPt = (cmd == 't') ? currentPt + Point2D(x, y) : Point2D(x, y);

            Point2D p1 = currentPt + (q - currentPt) * (2.0 / 3.0);
            Point2D p2 = endPt + (q - endPt) * (2.0 / 3.0);

            if (currentPoly.empty()) {
                currentPoly.addPoint(currentPt);
            }
            auto& prevNode = currentPoly.nodes().back();
            prevNode.hasHandleOut = true;
            prevNode.handleOut = p1;
            prevNode.outgoingSpan = SegmentType::Bezier;
            prevNode.type = NodeType::Smooth;

            Node2D endNode(endPt, NodeType::Smooth);
            endNode.hasHandleIn = true;
            endNode.handleIn = p2;
            currentPoly.addNode(endNode);

            lastCtrlPt = q;
            currentPt = endPt;
            lastCmd = cmd;
            break;
        }
        case 'A':
        case 'a': {
            // Arc: rx ry x-axis-rotation large-arc-flag sweep-flag x y
            double rx = nextNum();
            double ry = nextNum();
            double rotDeg = nextNum();
            bool largeArc = nextArcFlag();
            bool sweep = nextArcFlag();
            double x = nextNum();
            double y = nextNum();

            Point2D endPt = (cmd == 'a') ? currentPt + Point2D(x, y) : Point2D(x, y);

            appendSvgArc(currentPoly, currentPt, endPt, rx, ry, rotDeg, largeArc, sweep);

            currentPt = endPt;
            lastCmd = cmd;
            break;
        }
        case 'Z':
        case 'z': {
            currentPoly.setClosed(true);
            currentPt = subpathStart;
            polylines.push_back(currentPoly);
            currentPoly = Polyline(false);
            lastCmd = cmd;
            break;
        }
        default:
            break;
        }
    }

    if (!currentPoly.empty()) {
        polylines.push_back(currentPoly);
    }

    return polylines;
}

std::string CadFileIO::exportSvgPath(const Polyline& poly) {
    if (poly.empty()) return "";

    std::ostringstream ss;
    ss.imbue(std::locale::classic());
    ss << std::fixed << std::setprecision(3);
    ss << "M " << poly.nodeAt(0).point.x << " " << poly.nodeAt(0).point.y;

    const size_t count = poly.pointCount();
    for (size_t i = 1; i < count; ++i) {
        const auto& prev = poly.nodeAt(i - 1);
        const auto& curr = poly.nodeAt(i);
        if (prev.outgoingSpan == SegmentType::Arc && std::abs(prev.bulge) > 1e-9) {
            const double d = prev.point.distanceTo(curr.point);
            if (d > 1e-9) {
                const double b = prev.bulge;
                const double r = (d * (1.0 + b * b)) / (4.0 * std::abs(b));
                const int largeArc = (std::abs(b) > 1.0) ? 1 : 0;
                const int sweep = (b > 0.0) ? 1 : 0;
                ss << " A " << r << " " << r << " 0 " << largeArc << " " << sweep << " " << curr.point.x << " " << curr.point.y;
            } else {
                ss << " L " << curr.point.x << " " << curr.point.y;
            }
        } else if (prev.outgoingSpan == SegmentType::Bezier && prev.hasHandleOut && curr.hasHandleIn) {
            ss << " C " << prev.handleOut.x << " " << prev.handleOut.y
               << " " << curr.handleIn.x << " " << curr.handleIn.y
               << " " << curr.point.x << " " << curr.point.y;
        } else {
            ss << " L " << curr.point.x << " " << curr.point.y;
        }
    }

    if (poly.isClosed() && count > 1) {
        const auto& last = poly.nodeAt(count - 1);
        const auto& first = poly.nodeAt(0);
        if (last.outgoingSpan == SegmentType::Arc && std::abs(last.bulge) > 1e-9) {
            const double d = last.point.distanceTo(first.point);
            if (d > 1e-9) {
                const double b = last.bulge;
                const double r = (d * (1.0 + b * b)) / (4.0 * std::abs(b));
                const int largeArc = (std::abs(b) > 1.0) ? 1 : 0;
                const int sweep = (b > 0.0) ? 1 : 0;
                ss << " A " << r << " " << r << " 0 " << largeArc << " " << sweep << " " << first.point.x << " " << first.point.y;
            }
        } else if (last.outgoingSpan == SegmentType::Bezier && last.hasHandleOut && first.hasHandleIn) {
            ss << " C " << last.handleOut.x << " " << last.handleOut.y
               << " " << first.handleIn.x << " " << first.handleIn.y
               << " " << first.point.x << " " << first.point.y;
        }
        ss << " Z";
    }

    return ss.str();
}

namespace {

double svgUnitFactorToMm(const QString& unit) noexcept {
    const QString u = unit.trimmed().toLower();
    if (u == QStringLiteral("mm")) return 1.0;
    if (u == QStringLiteral("cm")) return 10.0;
    if (u == QStringLiteral("in")) return 25.4;
    if (u == QStringLiteral("pt")) return 25.4 / 72.0;
    if (u == QStringLiteral("pc")) return 25.4 / 6.0;
    if (u == QStringLiteral("px")) return 25.4 / 96.0;
    return 1.0;
}

bool parseSvgLengthAttr(const QString& raw, double& outVal, QString& outUnit) {
    const QString s = raw.trimmed();
    if (s.isEmpty()) return false;
    static const QRegularExpression re(QStringLiteral("^([+-]?(?:\\d+\\.?\\d*|\\.\\d+)(?:[eE][+-]?\\d+)?)\\s*([a-zA-Z%]*)$"));
    const QRegularExpressionMatch m = re.match(s);
    if (!m.hasMatch()) return false;
    bool ok = false;
    const double v = m.captured(1).toDouble(&ok);
    if (!ok) return false;
    outVal = v;
    outUnit = m.captured(2).trimmed().toLower();
    return true;
}

QTransform parseSvgTransform(const QString& attr) {
    QTransform result;
    if (attr.trimmed().isEmpty()) return result;
    static const QRegularExpression cmdRe(QStringLiteral("([a-zA-Z]+)\\s*\\(([^)]*)\\)"));
    static const QRegularExpression numRe(QStringLiteral("[+-]?(?:\\d+\\.?\\d*|\\.\\d+)(?:[eE][+-]?\\d+)?"));
    QRegularExpressionMatchIterator it = cmdRe.globalMatch(attr);
    while (it.hasNext()) {
        const QRegularExpressionMatch cm = it.next();
        const QString op = cm.captured(1).toLower();
        std::vector<double> args;
        QRegularExpressionMatchIterator nit = numRe.globalMatch(cm.captured(2));
        while (nit.hasNext()) {
            bool ok = false;
            const double v = nit.next().captured(0).toDouble(&ok);
            if (ok) args.push_back(v);
        }
        QTransform step;
        if (op == QStringLiteral("matrix") && args.size() >= 6) {
            step = QTransform(args[0], args[1], args[2], args[3], args[4], args[5]);
        } else if (op == QStringLiteral("translate") && !args.empty()) {
            step.translate(args[0], args.size() >= 2 ? args[1] : 0.0);
        } else if (op == QStringLiteral("scale") && !args.empty()) {
            step.scale(args[0], args.size() >= 2 ? args[1] : args[0]);
        } else if (op == QStringLiteral("rotate") && !args.empty()) {
            const double deg = args[0];
            if (args.size() >= 3) {
                step.translate(args[1], args[2]);
                step.rotate(deg);
                step.translate(-args[1], -args[2]);
            } else {
                step.rotate(deg);
            }
        } else if (op == QStringLiteral("skewx") && !args.empty()) {
            step.shear(std::tan(args[0] * std::numbers::pi / 180.0), 0.0);
        } else if (op == QStringLiteral("skewy") && !args.empty()) {
            step.shear(0.0, std::tan(args[0] * std::numbers::pi / 180.0));
        }
        result = step * result;
    }
    return result;
}

void applyQTransformToPolyline(Polyline& poly, const QTransform& xf) {
    if (xf.isIdentity() || poly.empty()) return;

    // If transform has non-uniform scale or shear, convert circular arcs to cubic Beziers first
    // so elliptical distortion remains exact.
    const double det = xf.determinant();
    const double sx = std::hypot(xf.m11(), xf.m12());
    const double sy = std::hypot(xf.m21(), xf.m22());
    const double shear = xf.m11() * xf.m21() + xf.m12() * xf.m22();
    const bool similarity = (std::abs(sx - sy) <= 1e-4 * std::max(1.0, std::max(sx, sy))) &&
                            (std::abs(shear) <= 1e-4 * std::max(1.0, sx * sy));

    if (!similarity) {
        Polyline converted(poly.isClosed());
        const size_t n = poly.pointCount();
        bool prevWasArcConverted = false;
        for (size_t i = 0; i < n; ++i) {
            Node2D node = poly.nodeAt(i);
            const size_t nextIdx = (i + 1 < n) ? i + 1 : 0;
            const bool hasOutgoing = (i + 1 < n) || (poly.isClosed() && n > 1);
            if (hasOutgoing && node.outgoingSpan == SegmentType::Arc && std::abs(node.bulge) > 1e-9) {
                const auto beziers = Polyline::arcToBeziers(node.point, poly.nodeAt(nextIdx).point, node.bulge);
                if (!beziers.empty()) {
                    if (converted.empty()) {
                        Node2D first(node.point, NodeType::Smooth, SegmentType::Bezier, 0.0);
                        first.hasHandleOut = true;
                        first.handleOut = beziers[0].p1;
                        converted.addNode(first);
                    } else {
                        auto& prev = converted.nodes().back();
                        prev.outgoingSpan = SegmentType::Bezier;
                        prev.hasHandleOut = true;
                        prev.handleOut = beziers[0].p1;
                    }
                    for (size_t b = 0; b < beziers.size(); ++b) {
                        if (b + 1 < beziers.size()) {
                            Node2D mid(beziers[b].p3, NodeType::Smooth, SegmentType::Bezier, 0.0);
                            mid.hasHandleIn = true;
                            mid.handleIn = beziers[b].p2;
                            mid.hasHandleOut = true;
                            mid.handleOut = beziers[b + 1].p1;
                            converted.addNode(mid);
                        } else if (i + 1 < n) {
                            Node2D endN(beziers[b].p3, NodeType::Smooth);
                            endN.hasHandleIn = true;
                            endN.handleIn = beziers[b].p2;
                            converted.addNode(endN);
                        } else if (!converted.empty()) {
                            converted.nodes().front().hasHandleIn = true;
                            converted.nodes().front().handleIn = beziers[b].p2;
                        }
                    }
                    prevWasArcConverted = true;
                    continue;
                }
            }
            if (prevWasArcConverted && !converted.empty()) {
                auto& tail = converted.nodes().back();
                tail.outgoingSpan = node.outgoingSpan;
                tail.bulge = node.bulge;
                if (node.hasHandleOut) {
                    tail.hasHandleOut = true;
                    tail.handleOut = node.handleOut;
                }
                if (node.type == NodeType::Corner) {
                    tail.type = NodeType::Corner;
                }
            } else if (converted.empty() || i > 0) {
                converted.addNode(node);
            }
            prevWasArcConverted = false;
        }
        poly = std::move(converted);
    }

    auto xformPt = [&xf](const Point2D& p) {
        const QPointF qp = xf.map(QPointF(p.x, p.y));
        return Point2D(qp.x(), qp.y());
    };

    for (auto& node : poly.nodes()) {
        node.point = xformPt(node.point);
        if (node.hasHandleIn) node.handleIn = xformPt(node.handleIn);
        if (node.hasHandleOut) node.handleOut = xformPt(node.handleOut);
        if (node.outgoingSpan == SegmentType::Arc && det < 0.0) {
            node.bulge = -node.bulge;
        }
    }
}

Polyline createEllipticalRoundedRect(double x, double y, double w, double h, double rx, double ry) {
    rx = std::clamp(rx, 0.0, w * 0.5);
    ry = std::clamp(ry, 0.0, h * 0.5);
    if (rx <= 1e-4 || ry <= 1e-4) {
        return createRectangle({x, y}, w, h);
    }
    if (std::abs(rx - ry) <= 1e-4) {
        return createRectangle({x, y}, w, h, rx, CornerType::Fillet);
    }

    constexpr double kKappa = 0.5522847498307936;
    const double kx = rx * kKappa;
    const double ky = ry * kKappa;
    const bool flatH = (w - 2.0 * rx) > 1e-4;
    const bool flatV = (h - 2.0 * ry) > 1e-4;

    Polyline poly(true);
    auto appendCorner = [&](const Point2D& startPt, const Point2D& h1, const Point2D& h2, const Point2D& endPt, bool mergeStart) {
        if (!mergeStart) {
            Node2D nStart(startPt, NodeType::Smooth, SegmentType::Bezier, 0.0);
            nStart.hasHandleOut = true;
            nStart.handleOut = h1;
            poly.addNode(nStart);
        } else if (!poly.empty()) {
            auto& prev = poly.nodes().back();
            prev.outgoingSpan = SegmentType::Bezier;
            prev.hasHandleOut = true;
            prev.handleOut = h1;
            prev.type = NodeType::Smooth;
        }
        Node2D nEnd(endPt, NodeType::Smooth, SegmentType::Line, 0.0);
        nEnd.hasHandleIn = true;
        nEnd.handleIn = h2;
        poly.addNode(nEnd);
    };

    // Top-Right corner: (x+w-rx, y) -> (x+w, y+ry)
    appendCorner(
        Point2D(x + w - rx, y),
        Point2D(x + w - rx + kx, y),
        Point2D(x + w, y + ry - ky),
        Point2D(x + w, y + ry),
        false
    );
    // Bottom-Right corner: (x+w, y+h-ry) -> (x+w-rx, y+h)
    appendCorner(
        Point2D(x + w, y + h - ry),
        Point2D(x + w, y + h - ry + ky),
        Point2D(x + w - rx + kx, y + h),
        Point2D(x + w - rx, y + h),
        !flatV
    );
    // Bottom-Left corner: (x+rx, y+h) -> (x, y+h-ry)
    appendCorner(
        Point2D(x + rx, y + h),
        Point2D(x + rx - kx, y + h),
        Point2D(x, y + h - ry + ky),
        Point2D(x, y + h - ry),
        !flatH
    );
    // Top-Left corner: (x, y+ry) -> (x+rx, y)
    if (flatV) {
        Node2D tlStart(Point2D(x, y + ry), NodeType::Smooth, SegmentType::Bezier, 0.0);
        tlStart.hasHandleOut = true;
        tlStart.handleOut = Point2D(x, y + ry - ky);
        poly.addNode(tlStart);
    } else if (!poly.empty()) {
        auto& prev = poly.nodes().back();
        prev.outgoingSpan = SegmentType::Bezier;
        prev.hasHandleOut = true;
        prev.handleOut = Point2D(x, y + ry - ky);
    }
    if (flatH) {
        Node2D tlEnd(Point2D(x + rx, y), NodeType::Smooth, SegmentType::Line, 0.0);
        tlEnd.hasHandleIn = true;
        tlEnd.handleIn = Point2D(x + rx - kx, y);
        poly.addNode(tlEnd);
    } else if (!poly.empty()) {
        poly.nodes().front().hasHandleIn = true;
        poly.nodes().front().handleIn = Point2D(x + rx - kx, y);
    }

    return poly;
}

bool parseSvgDocument(
    const std::string& filePath,
    std::vector<VectorLayer>& outLayers,
    VectorImportMetadata& outMeta,
    const CadImportOptions& options
) {
    QFile file(QString::fromStdString(filePath));
    if (!file.open(QIODevice::ReadOnly)) return false;

    outLayers.clear();
    outMeta = VectorImportMetadata{};
    outMeta.isSvg = true;

    struct GroupState {
        int layerIdx{-1};
        QTransform transform;
    };
    struct DefNode {
        QString id;
        QTransform localXf;
        std::vector<Polyline> polys;
        std::vector<DefNode> children;
    };

    std::vector<GroupState> stack;
    std::vector<VectorLayer> rawLayers;
    std::unordered_map<std::string, DefNode> defsById;
    std::vector<DefNode> defStack;
    int defsDepth = 0;
    int defaultLayerIdx = -1;
    double baseUserUnitToMm = (options.defaultUnit == core::Unit::Inches) ? 25.4 : 1.0;

    auto ensureLayer = [&](const std::string& name) -> int {
        VectorLayer l;
        l.name = name;
        l.color = "#000000";
        rawLayers.push_back(std::move(l));
        return static_cast<int>(rawLayers.size()) - 1;
    };

    auto readSvgCoord = [&](const QString& raw, double defaultVal = 0.0) -> double {
        double v = defaultVal;
        QString u;
        if (!parseSvgLengthAttr(raw, v, u)) return defaultVal;
        if (u.isEmpty() || u == QStringLiteral("%")) return v;
        if (baseUserUnitToMm > 1e-9) {
            return (v * svgUnitFactorToMm(u)) / baseUserUnitToMm;
        }
        return v * svgUnitFactorToMm(u);
    };

    auto appendDefNodeToPolys = [&](auto& self, const DefNode& dn, const QTransform& parentXf, std::vector<Polyline>& out, int depth) -> void {
        if (depth > 16) return;
        const QTransform combined = dn.localXf * parentXf;
        for (const auto& p : dn.polys) {
            Polyline copy = p;
            applyQTransformToPolyline(copy, combined);
            out.push_back(std::move(copy));
        }
        for (const auto& ch : dn.children) {
            self(self, ch, combined, out, depth + 1);
        }
    };

    bool sawSvgRoot = false;
    QXmlStreamReader xml(&file);
    xml.setNamespaceProcessing(false);
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const QString tag = xml.name().toString().toLower();
            const QXmlStreamAttributes attrs = xml.attributes();

            if (tag == QStringLiteral("svg") && !sawSvgRoot) {
                sawSvgRoot = true;
                outMeta.valid = true;
                double wVal = 0.0, hVal = 0.0;
                QString wUnit, hUnit;
                const bool hasW = parseSvgLengthAttr(attrs.value(QStringLiteral("width")).toString(), wVal, wUnit);
                const bool hasH = parseSvgLengthAttr(attrs.value(QStringLiteral("height")).toString(), hVal, hUnit);

                double vbW = 0.0, vbH = 0.0;
                const QString vbStr = attrs.value(QStringLiteral("viewBox")).toString().trimmed();
                if (!vbStr.isEmpty()) {
                    static const QRegularExpression sep(QStringLiteral("[\\s,]+"));
                    const QStringList parts = vbStr.split(sep, Qt::SkipEmptyParts);
                    if (parts.size() >= 4) {
                        vbW = parts[2].toDouble();
                        vbH = parts[3].toDouble();
                    }
                }

                const QString parStr = attrs.value(QStringLiteral("preserveAspectRatio")).toString().trimmed().toLower();
                const bool preserveAspect = !parStr.contains(QStringLiteral("none"));

                auto isPhysical = [](const QString& u) {
                    return u == QStringLiteral("mm") || u == QStringLiteral("cm") ||
                           u == QStringLiteral("in") || u == QStringLiteral("pt") ||
                           u == QStringLiteral("pc");
                };
                auto isExplicit = [&](const QString& u) {
                    return isPhysical(u) || u == QStringLiteral("px");
                };

                const bool wExplicit = hasW && isExplicit(wUnit);
                const bool hExplicit = hasH && isExplicit(hUnit);
                const double scaleX = wExplicit
                    ? ((vbW > 1e-6) ? ((wVal * svgUnitFactorToMm(wUnit)) / vbW) : svgUnitFactorToMm(wUnit))
                    : 0.0;
                const double scaleY = hExplicit
                    ? ((vbH > 1e-6) ? ((hVal * svgUnitFactorToMm(hUnit)) / vbH) : svgUnitFactorToMm(hUnit))
                    : 0.0;

                if (wExplicit || hExplicit) {
                    outMeta.hasExplicitUnit = true;
                    outMeta.preserveAspectRatio = preserveAspect;
                    if (wExplicit && hExplicit) {
                        if (!preserveAspect) {
                            outMeta.detectedScaleXToMm = scaleX;
                            outMeta.detectedScaleYToMm = scaleY;
                            outMeta.detectedScaleToMm = scaleX;
                        } else {
                            const double uni = std::min(scaleX, scaleY);
                            outMeta.detectedScaleXToMm = uni;
                            outMeta.detectedScaleYToMm = uni;
                            outMeta.detectedScaleToMm = uni;
                        }
                    } else {
                        const double uni = wExplicit ? scaleX : scaleY;
                        outMeta.detectedScaleXToMm = uni;
                        outMeta.detectedScaleYToMm = uni;
                        outMeta.detectedScaleToMm = uni;
                    }

                    const QString& primaryUnit = wExplicit ? wUnit : hUnit;
                    if (primaryUnit == QStringLiteral("in")) {
                        outMeta.detectedUnit = VectorImportUnitMode::Inches;
                        outMeta.detectedUnitLabel = "Inches (in)";
                    } else if (primaryUnit == QStringLiteral("cm")) {
                        outMeta.detectedUnit = VectorImportUnitMode::Centimeters;
                        outMeta.detectedUnitLabel = "Centimeters (cm)";
                    } else if (primaryUnit == QStringLiteral("px")) {
                        outMeta.detectedUnit = VectorImportUnitMode::Pixels96Dpi;
                        outMeta.detectedUnitLabel = "Pixels (px, 96 DPI)";
                    } else {
                        outMeta.detectedUnit = VectorImportUnitMode::Millimeters;
                        outMeta.detectedUnitLabel = "Millimeters (mm)";
                    }
                    baseUserUnitToMm = outMeta.detectedScaleToMm;
                } else {
                    outMeta.hasExplicitUnit = false;
                    outMeta.preserveAspectRatio = true;
                    outMeta.detectedUnit = (options.defaultUnit == core::Unit::Inches)
                        ? VectorImportUnitMode::Inches
                        : VectorImportUnitMode::Millimeters;
                    outMeta.detectedUnitLabel = (options.defaultUnit == core::Unit::Inches)
                        ? "Unitless (Default: in)"
                        : "Unitless (Default: mm)";
                    outMeta.detectedScaleToMm = (options.defaultUnit == core::Unit::Inches) ? 25.4 : 1.0;
                    outMeta.detectedScaleXToMm = outMeta.detectedScaleToMm;
                    outMeta.detectedScaleYToMm = outMeta.detectedScaleToMm;
                    baseUserUnitToMm = outMeta.detectedScaleToMm;
                }
                continue;
            }

            if (tag == QStringLiteral("image")) {
                outMeta.ignoredImageCount++;
                xml.skipCurrentElement();
                continue;
            }

            if (tag == QStringLiteral("clippath") ||
                tag == QStringLiteral("mask") || tag == QStringLiteral("pattern") ||
                tag == QStringLiteral("lineargradient") || tag == QStringLiteral("radialgradient") ||
                tag == QStringLiteral("filter") ||
                tag == QStringLiteral("metadata") || tag == QStringLiteral("namedview") ||
                tag.endsWith(QStringLiteral(":namedview")) ||
                tag == QStringLiteral("style") || tag == QStringLiteral("title") ||
                tag == QStringLiteral("desc")) {
                xml.skipCurrentElement();
                continue;
            }

            if (tag == QStringLiteral("defs")) {
                defsDepth++;
                DefNode rootDef;
                defStack.push_back(std::move(rootDef));
                continue;
            }

            if (defsDepth > 0 && (tag == QStringLiteral("g") || tag == QStringLiteral("symbol"))) {
                DefNode gDef;
                gDef.id = attrs.value(QStringLiteral("id")).toString().trimmed();
                gDef.localXf = parseSvgTransform(attrs.value(QStringLiteral("transform")).toString());
                defStack.push_back(std::move(gDef));
                continue;
            }

            const QTransform parentXf = stack.empty() ? QTransform() : stack.back().transform;
            if (tag == QStringLiteral("g")) {
                const QTransform localXf = parseSvgTransform(attrs.value(QStringLiteral("transform")).toString());
                const QTransform combinedXf = localXf * parentXf;
                const bool isExplicitLayer =
                    stack.empty() ||
                    attrs.value(QStringLiteral("inkscape:groupmode")).toString().compare(QStringLiteral("layer"), Qt::CaseInsensitive) == 0;

                int layerIdx = stack.empty() ? -1 : stack.back().layerIdx;
                if (isExplicitLayer || layerIdx < 0) {
                    QString label = attrs.value(QStringLiteral("inkscape:label")).toString();
                    if (label.isEmpty()) label = attrs.value(QStringLiteral("data-name")).toString();
                    if (label.isEmpty()) label = attrs.value(QStringLiteral("id")).toString();
                    if (label.isEmpty()) label = QStringLiteral("Layer %1").arg(rawLayers.size() + 1);
                    layerIdx = ensureLayer(label.toStdString());
                }
                stack.push_back(GroupState{layerIdx, combinedXf});
                continue;
            }

            const QTransform localXf = parseSvgTransform(attrs.value(QStringLiteral("transform")).toString());
            const QTransform totalXf = (defsDepth > 0) ? localXf : (localXf * parentXf);

            std::vector<Polyline> parsed;
            if (tag == QStringLiteral("path")) {
                const QString d = attrs.value(QStringLiteral("d")).toString();
                if (!d.isEmpty()) {
                    parsed = CadFileIO::parseSvgPath(d.toStdString());
                }
            } else if (tag == QStringLiteral("rect")) {
                const double x = readSvgCoord(attrs.value(QStringLiteral("x")).toString(), 0.0);
                const double y = readSvgCoord(attrs.value(QStringLiteral("y")).toString(), 0.0);
                const double w = readSvgCoord(attrs.value(QStringLiteral("width")).toString(), 0.0);
                const double h = readSvgCoord(attrs.value(QStringLiteral("height")).toString(), 0.0);
                const QString rxStr = attrs.value(QStringLiteral("rx")).toString().trimmed();
                const QString ryStr = attrs.value(QStringLiteral("ry")).toString().trimmed();
                double rx = rxStr.isEmpty() ? 0.0 : readSvgCoord(rxStr, 0.0);
                double ry = ryStr.isEmpty() ? 0.0 : readSvgCoord(ryStr, 0.0);
                if (rx > 0.0 && ryStr.isEmpty()) ry = rx;
                if (ry > 0.0 && rxStr.isEmpty()) rx = ry;
                if (w > 0.0 && h > 0.0) {
                    parsed.push_back(createEllipticalRoundedRect(x, y, w, h, rx, ry));
                }
            } else if (tag == QStringLiteral("circle")) {
                const double cx = readSvgCoord(attrs.value(QStringLiteral("cx")).toString(), 0.0);
                const double cy = readSvgCoord(attrs.value(QStringLiteral("cy")).toString(), 0.0);
                const double r  = readSvgCoord(attrs.value(QStringLiteral("r")).toString(), 0.0);
                if (r > 0.0) parsed.push_back(createCircle({cx, cy}, r));
            } else if (tag == QStringLiteral("ellipse")) {
                const double cx = readSvgCoord(attrs.value(QStringLiteral("cx")).toString(), 0.0);
                const double cy = readSvgCoord(attrs.value(QStringLiteral("cy")).toString(), 0.0);
                const double rx = readSvgCoord(attrs.value(QStringLiteral("rx")).toString(), 0.0);
                const double ry = readSvgCoord(attrs.value(QStringLiteral("ry")).toString(), 0.0);
                if (rx > 0.0 && ry > 0.0) {
                    if (std::abs(rx - ry) < 1e-4) parsed.push_back(createCircle({cx, cy}, rx));
                    else parsed.push_back(createEllipse({cx, cy}, rx, ry, 0.0, 64));
                }
            } else if (tag == QStringLiteral("line")) {
                const double x1 = readSvgCoord(attrs.value(QStringLiteral("x1")).toString(), 0.0);
                const double y1 = readSvgCoord(attrs.value(QStringLiteral("y1")).toString(), 0.0);
                const double x2 = readSvgCoord(attrs.value(QStringLiteral("x2")).toString(), 0.0);
                const double y2 = readSvgCoord(attrs.value(QStringLiteral("y2")).toString(), 0.0);
                Polyline lp(false);
                lp.addPoint(x1, y1);
                lp.addPoint(x2, y2);
                parsed.push_back(std::move(lp));
            } else if (tag == QStringLiteral("polygon") || tag == QStringLiteral("polyline")) {
                const QString ptsStr = attrs.value(QStringLiteral("points")).toString();
                if (!ptsStr.isEmpty()) {
                    const auto pts = parseSvgPoints(ptsStr.toStdString());
                    const bool closed = (tag == QStringLiteral("polygon"));
                    if (pts.size() >= (closed ? 3u : 2u)) {
                        Polyline poly(closed);
                        for (const auto& p : pts) poly.addPoint(p);
                        parsed.push_back(std::move(poly));
                    }
                }
            } else if (tag == QStringLiteral("use")) {
                QString href = attrs.value(QStringLiteral("href")).toString().trimmed();
                if (href.isEmpty()) href = attrs.value(QStringLiteral("xlink:href")).toString().trimmed();
                if (href.startsWith(QLatin1Char('#'))) href.remove(0, 1);
                if (!href.isEmpty()) {
                    const auto it = defsById.find(href.toStdString());
                    if (it != defsById.end()) {
                        const double ux = readSvgCoord(attrs.value(QStringLiteral("x")).toString(), 0.0);
                        const double uy = readSvgCoord(attrs.value(QStringLiteral("y")).toString(), 0.0);
                        const QTransform useXf = QTransform::fromTranslate(ux, uy) * totalXf;
                        appendDefNodeToPolys(appendDefNodeToPolys, it->second, useXf, parsed, 0);
                    }
                }
            }

            if (defsDepth > 0) {
                const QString defId = attrs.value(QStringLiteral("id")).toString().trimmed();
                if (!parsed.empty() && (!defId.isEmpty() || !defStack.empty())) {
                    DefNode item;
                    item.id = defId;
                    if (tag != QStringLiteral("use")) {
                        item.localXf = localXf;
                    }
                    item.polys = std::move(parsed);
                    if (!defId.isEmpty()) {
                        defsById[defId.toStdString()] = item;
                    }
                    if (!defStack.empty()) {
                        defStack.back().children.push_back(std::move(item));
                    }
                }
            } else if (!parsed.empty()) {
                int targetLayer = stack.empty() ? defaultLayerIdx : stack.back().layerIdx;
                if (targetLayer < 0) {
                    defaultLayerIdx = ensureLayer("SVG Import");
                    targetLayer = defaultLayerIdx;
                }
                for (auto& p : parsed) {
                    if (tag != QStringLiteral("use")) {
                        applyQTransformToPolyline(p, totalXf);
                    }
                    rawLayers[targetLayer].polylines.push_back(std::move(p));
                }
            }
        } else if (token == QXmlStreamReader::EndElement) {
            const QString endTag = xml.name().toString().toLower();
            if (defsDepth > 0) {
                if (endTag == QStringLiteral("defs")) {
                    defsDepth--;
                    if (!defStack.empty()) {
                        defStack.pop_back();
                    }
                } else if ((endTag == QStringLiteral("g") || endTag == QStringLiteral("symbol")) && !defStack.empty()) {
                    DefNode finished = std::move(defStack.back());
                    defStack.pop_back();
                    if (!finished.id.isEmpty()) {
                        defsById[finished.id.toStdString()] = finished;
                    }
                    if (!defStack.empty()) {
                        defStack.back().children.push_back(std::move(finished));
                    }
                }
            } else if (endTag == QStringLiteral("g") && !stack.empty()) {
                stack.pop_back();
            }
        }
    }

    if (!sawSvgRoot && xml.hasError()) {
        return false;
    }

    const double effectiveScale = CadFileIO::unitModeToMmScale(options.unitMode, outMeta, options.defaultUnit) * options.scaleFactor;
    double effScaleX = effectiveScale;
    double effScaleY = effectiveScale;
    if (options.unitMode == VectorImportUnitMode::Auto && !outMeta.preserveAspectRatio) {
        effScaleX = outMeta.detectedScaleXToMm * options.scaleFactor;
        effScaleY = outMeta.detectedScaleYToMm * options.scaleFactor;
    }
    const bool anisotropicScale =
        std::abs(effScaleX - effScaleY) > 1e-6 * std::max(1.0, std::max(effScaleX, effScaleY));

    BoundingBox2D rawBBox;
    for (auto& layer : rawLayers) {
        if (layer.polylines.empty()) continue;
        for (const auto& poly : layer.polylines) {
            rawBBox.expandToInclude(poly.boundingBox());
        }
        for (auto& poly : layer.polylines) {
            if (anisotropicScale) {
                applyQTransformToPolyline(poly, QTransform::fromScale(effScaleX, effScaleY));
            } else {
                TransformEngine::scale(poly, effScaleX, effScaleY, {0, 0});
            }
        }
        if (options.joinLinesIntoPolylines) {
            layer.polylines = VectorDoctor::autoJoin(layer.polylines, options.joinTolerance);
        }
        outLayers.push_back(std::move(layer));
    }

    if (rawBBox.isValid) {
        outMeta.rawWidthMm = rawBBox.width();
        outMeta.rawHeightMm = rawBBox.height();
    }
    outMeta.layerCount = static_cast<int>(outLayers.size());
    for (const auto& l : outLayers) {
        outMeta.contourCount += static_cast<int>(l.polylines.size());
    }
    outMeta.valid = sawSvgRoot || (outMeta.contourCount > 0);

    if (outLayers.empty()) {
        VectorLayer emptyLayer;
        emptyLayer.name = "SVG Import";
        emptyLayer.color = "#000000";
        outLayers.push_back(emptyLayer);
    }

    // Invert Y-axis so SVG (+Y down) matches CAD (+Y up) upright coordinate orientation
    BoundingBox2D totalBBox;
    for (const auto& layer : outLayers) {
        for (const auto& poly : layer.polylines) {
            totalBBox.expandToInclude(poly.boundingBox());
        }
    }

    if (totalBBox.isValid) {
        const double ySum = totalBBox.minPoint.y + totalBBox.maxPoint.y;
        for (auto& layer : outLayers) {
            for (auto& poly : layer.polylines) {
                for (auto& node : poly.nodes()) {
                    node.point.y = ySum - node.point.y;
                    if (node.hasHandleIn)  node.handleIn.y = ySum - node.handleIn.y;
                    if (node.hasHandleOut) node.handleOut.y = ySum - node.handleOut.y;
                    if (node.outgoingSpan == SegmentType::Arc) {
                        node.bulge = -node.bulge;
                    }
                }
            }
        }
    }

    return true;
}

} // namespace

double CadFileIO::unitModeToMmScale(
    VectorImportUnitMode mode,
    const VectorImportMetadata& meta,
    core::Unit fallbackUnit
) noexcept {
    switch (mode) {
        case VectorImportUnitMode::Millimeters: return 1.0;
        case VectorImportUnitMode::Inches:      return 25.4;
        case VectorImportUnitMode::Centimeters: return 10.0;
        case VectorImportUnitMode::Pixels96Dpi: return 25.4 / 96.0;
        case VectorImportUnitMode::Pixels72Dpi: return 25.4 / 72.0;
        case VectorImportUnitMode::Auto:
        default:
            if (meta.valid && meta.hasExplicitUnit && meta.detectedScaleToMm > 1e-9) {
                return meta.detectedScaleToMm;
            }
            return (fallbackUnit == core::Unit::Inches) ? 25.4 : 1.0;
    }
}

DetectedVectorFileFormat CadFileIO::detectVectorFileFormat(const std::string& filePath) {
    const QString ext = QFileInfo(QString::fromStdString(filePath)).suffix().toLower();
    if (ext == QStringLiteral("svg")) return DetectedVectorFileFormat::Svg;
    if (ext == QStringLiteral("dxf")) return DetectedVectorFileFormat::Dxf;
    if (ext == QStringLiteral("deg")) return DetectedVectorFileFormat::DegProject;
    if (ext == QStringLiteral("art")) return DetectedVectorFileFormat::LegacyArt;

    QFile file(QString::fromStdString(filePath));
    if (!file.open(QIODevice::ReadOnly)) {
        return DetectedVectorFileFormat::Unknown;
    }
    const QByteArray head = file.read(4096);
    if (head.size() >= 4 &&
        static_cast<unsigned char>(head[0]) == 0x50 &&
        static_cast<unsigned char>(head[1]) == 0x4B &&
        static_cast<unsigned char>(head[2]) == 0x03 &&
        static_cast<unsigned char>(head[3]) == 0x04) {
        return DetectedVectorFileFormat::DegProject;
    }
    if (head.size() >= 8 &&
        static_cast<unsigned char>(head[0]) == 0xD0 &&
        static_cast<unsigned char>(head[1]) == 0xCF &&
        static_cast<unsigned char>(head[2]) == 0x11 &&
        static_cast<unsigned char>(head[3]) == 0xE0) {
        return DetectedVectorFileFormat::LegacyArt;
    }

    QByteArray text = head;
    if (text.startsWith("\xEF\xBB\xBF")) {
        text.remove(0, 3);
    }
    const QString snippet = QString::fromUtf8(text).trimmed().toLower();
    if (snippet.contains(QStringLiteral("<svg")) ||
        (snippet.startsWith(QStringLiteral("<?xml")) && snippet.contains(QStringLiteral("svg")))) {
        return DetectedVectorFileFormat::Svg;
    }
    if (snippet.contains(QStringLiteral("section")) &&
        (snippet.contains(QStringLiteral("entities")) || snippet.contains(QStringLiteral("header")))) {
        return DetectedVectorFileFormat::Dxf;
    }
    return DetectedVectorFileFormat::Unknown;
}

VectorImportMetadata CadFileIO::inspectVectorFile(
    const std::string& filePath,
    core::Unit fallbackUnit
) {
    VectorImportMetadata meta;
    if (detectVectorFileFormat(filePath) == DetectedVectorFileFormat::Svg) {
        std::vector<VectorLayer> layers;
        CadImportOptions opts;
        opts.defaultUnit = fallbackUnit;
        opts.unitMode = VectorImportUnitMode::Millimeters; // Extract raw 1:1 user units for live scaling
        opts.joinLinesIntoPolylines = false;
        parseSvgDocument(filePath, layers, meta, opts);
        return meta;
    }

    // DXF inspection
    meta.isSvg = false;
    std::ifstream file(filePath);
    if (!file.is_open()) return meta;

    std::string line;
    int code = -1;
    std::string lastHeaderVar;
    bool inHeader = false;
    int insUnits = 0;
    bool hasInsUnits = false;
    while (std::getline(file, line)) {
        line = trim(line);
        try { code = std::stoi(line); } catch (...) { continue; }
        std::string value;
        if (!std::getline(file, value)) break;
        value = trim(value);
        if (code == 0 && value == "SECTION") continue;
        if (code == 2 && value == "HEADER") { inHeader = true; continue; }
        if (code == 0 && value == "ENDSEC") { inHeader = false; continue; }
        if (code == 2 && value == "ENTITIES") break;
        if (inHeader) {
            if (code == 9) lastHeaderVar = value;
            else if (code == 70 && lastHeaderVar == "$INSUNITS") {
                try { insUnits = std::stoi(value); hasInsUnits = true; } catch (...) {}
            }
        }
    }
    file.close();

    if (hasInsUnits && insUnits != 0) {
        meta.hasExplicitUnit = true;
        switch (insUnits) {
            case 1:
                meta.detectedUnit = VectorImportUnitMode::Inches;
                meta.detectedUnitLabel = "Inches ($INSUNITS=1)";
                meta.detectedScaleToMm = 25.4;
                break;
            case 2:
                meta.detectedUnit = VectorImportUnitMode::Inches;
                meta.detectedUnitLabel = "Feet ($INSUNITS=2)";
                meta.detectedScaleToMm = 304.8;
                break;
            case 5:
                meta.detectedUnit = VectorImportUnitMode::Centimeters;
                meta.detectedUnitLabel = "Centimeters ($INSUNITS=5)";
                meta.detectedScaleToMm = 10.0;
                break;
            case 6:
                meta.detectedUnit = VectorImportUnitMode::Millimeters;
                meta.detectedUnitLabel = "Meters ($INSUNITS=6)";
                meta.detectedScaleToMm = 1000.0;
                break;
            case 4:
            default:
                meta.detectedUnit = VectorImportUnitMode::Millimeters;
                meta.detectedUnitLabel = "Millimeters ($INSUNITS=4)";
                meta.detectedScaleToMm = 1.0;
                break;
        }
    } else {
        meta.hasExplicitUnit = false;
        meta.detectedUnit = (fallbackUnit == core::Unit::Inches)
            ? VectorImportUnitMode::Inches
            : VectorImportUnitMode::Millimeters;
        meta.detectedUnitLabel = (fallbackUnit == core::Unit::Inches)
            ? "Unitless (Default: in)"
            : "Unitless (Default: mm)";
        meta.detectedScaleToMm = (fallbackUnit == core::Unit::Inches) ? 25.4 : 1.0;
    }

    std::vector<VectorLayer> rawLayers;
    CadImportOptions rawOpts;
    rawOpts.unitMode = VectorImportUnitMode::Millimeters;
    rawOpts.joinLinesIntoPolylines = false;
    if (importDXF(filePath, rawLayers, rawOpts)) {
        BoundingBox2D rawBBox;
        for (const auto& l : rawLayers) {
            for (const auto& p : l.polylines) {
                rawBBox.expandToInclude(p.boundingBox());
                meta.contourCount++;
            }
        }
        meta.layerCount = static_cast<int>(rawLayers.size());
        if (rawBBox.isValid) {
            meta.rawWidthMm = rawBBox.width();
            meta.rawHeightMm = rawBBox.height();
        }
        meta.valid = true;
    }
    return meta;
}

bool CadFileIO::importSVG(
    const std::string& filePath,
    std::vector<VectorLayer>& outLayers,
    const CadImportOptions& options
) {
    VectorImportMetadata meta;
    return parseSvgDocument(filePath, outLayers, meta, options);
}

bool CadFileIO::exportSVG(
    const std::string& filePath,
    const std::vector<VectorLayer>& layers,
    const CadExportOptions& options
) {
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file.imbue(std::locale::classic());

    BoundingBox2D totalBBox;
    for (const auto& layer : layers) {
        for (const auto& poly : layer.polylines) {
            Polyline pScaled = poly;
            TransformEngine::scale(pScaled, options.scaleFactor, options.scaleFactor, {0, 0});
            totalBBox.expandToInclude(pScaled.boundingBox());
        }
    }

    if (!totalBBox.isValid) {
        totalBBox = BoundingBox2D(0, 0, 100, 100);
    }

    const double ySum = totalBBox.minPoint.y + totalBBox.maxPoint.y;
    const double widthMm = std::max(totalBBox.width(), 0.001);
    const double heightMm = std::max(totalBBox.height(), 0.001);

    auto sanitizeXmlId = [](const std::string& name, size_t index) -> std::string {
        std::string safeId = "layer_" + std::to_string(index);
        for (char c : name) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
                safeId += c;
            } else {
                safeId += '_';
            }
        }
        return safeId;
    };

    auto escapeXmlAttr = [](const std::string& str) -> std::string {
        std::string out;
        for (char c : str) {
            if (c == '&') out += "&amp;";
            else if (c == '<') out += "&lt;";
            else if (c == '>') out += "&gt;";
            else if (c == '\"') out += "&quot;";
            else if (c == '\'') out += "&apos;";
            else out += c;
        }
        return out;
    };

    file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    file << "<svg xmlns=\"http://www.w3.org/2000/svg\""
         << " width=\"" << std::fixed << std::setprecision(4) << widthMm << "mm\""
         << " height=\"" << heightMm << "mm\""
         << " viewBox=\""
         << totalBBox.minPoint.x << " " << totalBBox.minPoint.y << " "
         << widthMm << " " << heightMm << "\">\n";

    size_t layerIdx = 0;
    for (const auto& layer : layers) {
        std::string safeId = sanitizeXmlId(layer.name, layerIdx++);
        std::string safeName = escapeXmlAttr(layer.name);
        const std::string strokeColor = layer.color.empty() ? "#000000" : layer.color;
        file << "  <g id=\"" << safeId << "\" data-name=\"" << safeName
             << "\" stroke=\"" << strokeColor
             << "\" fill=\"none\" stroke-width=\"1.0\">\n";
        for (const auto& poly : layer.polylines) {
            Polyline pExport = poly;
            TransformEngine::scale(pExport, options.scaleFactor, options.scaleFactor, {0, 0});
            for (auto& node : pExport.nodes()) {
                node.point.y = ySum - node.point.y;
                if (node.hasHandleIn) node.handleIn.y = ySum - node.handleIn.y;
                if (node.hasHandleOut) node.handleOut.y = ySum - node.handleOut.y;
            }
            file << "    <path d=\"" << exportSvgPath(pExport) << "\" fill=\"none\" stroke=\"" << strokeColor
                 << "\" stroke-width=\"1.0\" style=\"fill:none;stroke:" << strokeColor
                 << ";stroke-width:1.0;fill-rule:evenodd\" />\n";
        }
        file << "  </g>\n";
    }

    file << "</svg>\n";
    return true;
}

} // namespace degmill::geometry
