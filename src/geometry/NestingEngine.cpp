// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "NestingEngine.hpp"
#include "TransformEngine.hpp"
#include "ClipperEngine.hpp"
#include <algorithm>
#include <cmath>

namespace degmill::geometry {

namespace {

struct Instance {
    NestPart part;
    double area{0.0};
    double maxDimension{0.0};
};

struct PartOrientation {
    Polyline outline;
    double rotationDeg{0.0};
    bool isMirrored{false};
};

std::vector<PartOrientation> generateOrientations(
    const Polyline& originalOutline,
    const std::vector<double>& rotations,
    bool allowMirror
) {
    std::vector<PartOrientation> orientations;
    orientations.reserve(rotations.size() * (allowMirror ? 2 : 1));

    std::vector<bool> mirrorOptions = {false};
    if (allowMirror) mirrorOptions.push_back(true);

    for (bool mirrored : mirrorOptions) {
        Polyline base = originalOutline;
        if (mirrored) {
            TransformEngine::mirror(base, 'x', 0.0);
            if (base.isClosed() && base.isClockwise()) {
                base.reverse();
            }
        }
        for (double rot : rotations) {
            Polyline cand = base;
            if (std::abs(rot) > 1e-4) {
                TransformEngine::rotate(cand, rot, {0, 0});
            }
            BoundingBox2D b = cand.boundingBox();
            TransformEngine::translate(cand, -b.minPoint.x, -b.minPoint.y);
            orientations.push_back(PartOrientation{std::move(cand), rot, mirrored});
        }
    }
    return orientations;
}

std::vector<Polyline> transformPartHoles(
    const std::vector<Polyline>& holes,
    const Polyline& originalOutline,
    double rotDeg,
    const Point2D& finalPos,
    bool isMirrored = false
) {
    std::vector<Polyline> result;
    if (holes.empty()) return result;

    Polyline rOutline = originalOutline;
    if (isMirrored) {
        TransformEngine::mirror(rOutline, 'x', 0.0);
        if (rOutline.isClosed() && rOutline.isClockwise()) {
            rOutline.reverse();
        }
    }
    if (std::abs(rotDeg) > 1e-4) {
        TransformEngine::rotate(rOutline, rotDeg, {0, 0});
    }
    const BoundingBox2D rBBox = rOutline.boundingBox();
    const double dx = -rBBox.minPoint.x + finalPos.x;
    const double dy = -rBBox.minPoint.y + finalPos.y;

    result.reserve(holes.size());
    for (const auto& h : holes) {
        Polyline hCopy = h;
        if (isMirrored) {
            TransformEngine::mirror(hCopy, 'x', 0.0);
            if (hCopy.isClosed() && !hCopy.isClockwise()) {
                hCopy.reverse(); // holes are CW
            }
        }
        if (std::abs(rotDeg) > 1e-4) {
            TransformEngine::rotate(hCopy, rotDeg, {0, 0});
        }
        TransformEngine::translate(hCopy, dx, dy);
        result.push_back(std::move(hCopy));
    }
    return result;
}

std::vector<double> computeBaseRotations(const NestConfig& config) {
    if (config.rotationStepDeg <= 0.0) {
        return config.defaultRotations.empty() ? std::vector<double>{0.0} : config.defaultRotations;
    }
    if (!config.defaultRotations.empty() && config.rotationStepDeg == 90.0 && config.defaultRotations != std::vector<double>{0.0, 90.0, 180.0, 270.0}) {
        return config.defaultRotations;
    }
    const double step = std::clamp(config.rotationStepDeg, 0.5, 360.0);
    std::vector<double> rots;
    for (double d = 0.0; d < 359.999; d += step) {
        rots.push_back(d);
    }
    if (rots.empty()) rots = {0.0};
    return rots;
}

bool checkCollision(
    const Polyline& cand,
    const std::vector<PlacedPart>& sheetParts,
    int sheetIdx,
    double clearance
) {
    std::vector<Polyline> obstacles;
    obstacles.reserve(sheetParts.size());
    for (const auto& pl : sheetParts) {
        if (pl.sheetIndex == sheetIdx && !pl.nestedInHole) {
            obstacles.push_back(pl.placedOutline);
        }
    }
    return ClipperEngine::checkCollision(cand, obstacles, clearance);
}

bool isPolygonInsideBoundary(const Polyline& inner, const std::vector<Polyline>& insetBoundary) {
    return ClipperEngine::isContainedIn(inner, insetBoundary);
}

NestResult nestGuillotine(
    const std::vector<Instance>& instances,
    const NestSheet& sheet,
    const NestConfig& config,
    double margin,
    double clearance
) {
    NestResult result;
    // Container mode: shelves are computed in local coordinates (origin at container bbox min)
    // and each candidate is verified against the inset container vector.
    const bool isContainer = sheet.containerVector.has_value() &&
                             sheet.containerVector->isClosed() &&
                             sheet.containerVector->pointCount() >= 3;
    BoundingBox2D cBox;
    std::vector<Polyline> insetContainers;
    if (isContainer) {
        cBox = sheet.containerVector->boundingBox();
        insetContainers = ClipperEngine::offset({*sheet.containerVector}, -margin);
    }
    const double areaW = isContainer ? cBox.width() : sheet.width;
    const double areaH = isContainer ? cBox.height() : sheet.height;
    const double stepW = areaW - margin;
    const double stepH = areaH - margin;
    auto fitsContainer = [&](const Polyline& originCand, double px, double py) {
        if (!isContainer) return true;
        Polyline world = originCand;
        TransformEngine::translate(world, cBox.minPoint.x + px, cBox.minPoint.y + py);
        return isPolygonInsideBoundary(world, insetContainers);
    };
    if (stepW <= margin || stepH <= margin || (isContainer && insetContainers.empty())) {
        for (const auto& inst : instances) {
            result.unplacedPartIds.push_back(inst.part.id);
        }
        return result;
    }

    const auto baseRotations = computeBaseRotations(config);

    if (config.guillotineDirection == GuillotineDirection::AlongX) {
        struct ShelfX {
            int sheetIndex{0};
            double y{0.0};
            double height{0.0};
            double currentX{0.0};
        };

        std::vector<ShelfX> shelves;
        int currentSheet = 0;

        for (const auto& inst : instances) {
            const auto& part = inst.part;
            const auto& rotations = part.allowedRotations.empty() ? baseRotations : part.allowedRotations;
            const bool canMirror = part.allowMirror.value_or(config.allowMirroring);
            const auto orientations = generateOrientations(part.outline, rotations, canMirror);

            bool placed = false;
            int bestShelfIdx = -1;
            double bestWaste = 1e9;
            double bestRot = 0.0;
            bool bestMirrored = false;
            Polyline bestCand;
            Point2D bestPos;

            // 1. Try best fit on existing shelves
            for (size_t sIdx = 0; sIdx < shelves.size(); ++sIdx) {
                auto& shelf = shelves[sIdx];
                for (const auto& orient : orientations) {
                    Polyline cand = orient.outline;
                    const double rot = orient.rotationDeg;
                    const bool mirrored = orient.isMirrored;

                    const double w = cand.boundingBox().width();
                    const double h = cand.boundingBox().height();

                    if (h <= shelf.height + 1e-4 && (shelf.currentX + w) <= stepW + 1e-4 && fitsContainer(cand, shelf.currentX, shelf.y)) {
                        double waste = (shelf.height - h);
                        if (waste < bestWaste - 1e-4 || (std::abs(waste - bestWaste) <= 1e-4 && shelf.sheetIndex < (bestShelfIdx >= 0 ? shelves[bestShelfIdx].sheetIndex : 9999))) {
                            bestWaste = waste;
                            bestShelfIdx = static_cast<int>(sIdx);
                            bestRot = rot;
                            bestMirrored = mirrored;
                            bestPos = Point2D(shelf.currentX, shelf.y);
                            bestCand = cand;
                            TransformEngine::translate(bestCand, bestPos.x, bestPos.y);
                        }
                    }
                }
            }

            if (bestShelfIdx >= 0) {
                auto& shelf = shelves[bestShelfIdx];
                BoundingBox2D candBBox = bestCand.boundingBox();
                shelf.currentX = candBBox.maxPoint.x + clearance;

                PlacedPart pRes;
                pRes.partId = part.id;
                pRes.sheetIndex = shelf.sheetIndex;
                pRes.position = bestPos;
                pRes.rotationDeg = bestRot;
                pRes.isMirrored = bestMirrored;
                pRes.placedOutline = bestCand;

                pRes.placedHoles = transformPartHoles(part.holes, part.outline, bestRot, bestPos, bestMirrored);

                result.placedParts.push_back(pRes);
                result.totalPartArea += inst.area;
                placed = true;
            }

            // 2. Try creating a new shelf on existing sheets
            if (!placed) {
                for (int shIdx = 0; shIdx <= currentSheet && !placed; ++shIdx) {
                    double topY = margin;
                    for (const auto& shelf : shelves) {
                        if (shelf.sheetIndex == shIdx) {
                            topY = std::max(topY, shelf.y + shelf.height + clearance);
                        }
                    }

                    for (const auto& orient : orientations) {
                        Polyline cand = orient.outline;
                        const double rot = orient.rotationDeg;
                        const bool mirrored = orient.isMirrored;

                        const double w = cand.boundingBox().width();
                        const double h = cand.boundingBox().height();

                        if ((topY + h) <= stepH + 1e-4 && (margin + w) <= stepW + 1e-4 && fitsContainer(cand, margin, topY)) {
                            Point2D pos(margin, topY);
                            TransformEngine::translate(cand, pos.x, pos.y);

                            ShelfX newShelf;
                            newShelf.sheetIndex = shIdx;
                            newShelf.y = topY;
                            newShelf.height = h;
                            newShelf.currentX = margin + w + clearance;
                            shelves.push_back(newShelf);

                            PlacedPart pRes;
                            pRes.partId = part.id;
                            pRes.sheetIndex = shIdx;
                            pRes.position = pos;
                            pRes.rotationDeg = rot;
                            pRes.isMirrored = mirrored;
                            pRes.placedOutline = cand;

                            pRes.placedHoles = transformPartHoles(part.holes, part.outline, rot, pos, mirrored);

                            result.placedParts.push_back(pRes);
                            result.totalPartArea += inst.area;
                            placed = true;
                            break;
                        }
                    }
                }
            }

            // 3. Allocate a new sheet (never for a single container)
            if (!placed && !isContainer) {
                currentSheet++;
                int shIdx = currentSheet;

                for (const auto& orient : orientations) {
                    Polyline cand = orient.outline;
                    const double rot = orient.rotationDeg;
                    const bool mirrored = orient.isMirrored;

                    const double w = cand.boundingBox().width();
                    const double h = cand.boundingBox().height();

                    if ((margin + h) <= stepH + 1e-4 && (margin + w) <= stepW + 1e-4 && fitsContainer(cand, margin, margin)) {
                        Point2D pos(margin, margin);
                        TransformEngine::translate(cand, pos.x, pos.y);

                        ShelfX newShelf;
                        newShelf.sheetIndex = shIdx;
                        newShelf.y = margin;
                        newShelf.height = h;
                        newShelf.currentX = margin + w + clearance;
                        shelves.push_back(newShelf);

                        PlacedPart pRes;
                        pRes.partId = part.id;
                        pRes.sheetIndex = shIdx;
                        pRes.position = pos;
                        pRes.rotationDeg = rot;
                        pRes.isMirrored = mirrored;
                        pRes.placedOutline = cand;

                        pRes.placedHoles = transformPartHoles(part.holes, part.outline, rot, pos, mirrored);

                        result.placedParts.push_back(pRes);
                        result.totalPartArea += inst.area;
                        placed = true;
                        break;
                    }
                }
            }

            if (!placed) {
                result.unplacedPartIds.push_back(part.id);
            }
        }
    } else {
        // AlongY: vertical through-cuts (columns)
        struct ColumnY {
            int sheetIndex{0};
            double x{0.0};
            double width{0.0};
            double currentY{0.0};
        };

        std::vector<ColumnY> columns;
        int currentSheet = 0;

        for (const auto& inst : instances) {
            const auto& part = inst.part;
            const auto& rotations = part.allowedRotations.empty() ? baseRotations : part.allowedRotations;
            const bool canMirror = part.allowMirror.value_or(config.allowMirroring);
            const auto orientations = generateOrientations(part.outline, rotations, canMirror);

            bool placed = false;
            int bestColIdx = -1;
            double bestWaste = 1e9;
            double bestRot = 0.0;
            bool bestMirrored = false;
            Polyline bestCand;
            Point2D bestPos;

            // 1. Try best fit on existing columns
            for (size_t cIdx = 0; cIdx < columns.size(); ++cIdx) {
                auto& col = columns[cIdx];
                for (const auto& orient : orientations) {
                    Polyline cand = orient.outline;
                    const double rot = orient.rotationDeg;
                    const bool mirrored = orient.isMirrored;

                    const double w = cand.boundingBox().width();
                    const double h = cand.boundingBox().height();

                    if (w <= col.width + 1e-4 && (col.currentY + h) <= stepH + 1e-4 && fitsContainer(cand, col.x, col.currentY)) {
                        double waste = (col.width - w);
                        if (waste < bestWaste - 1e-4 || (std::abs(waste - bestWaste) <= 1e-4 && col.sheetIndex < (bestColIdx >= 0 ? columns[bestColIdx].sheetIndex : 9999))) {
                            bestWaste = waste;
                            bestColIdx = static_cast<int>(cIdx);
                            bestRot = rot;
                            bestMirrored = mirrored;
                            bestPos = Point2D(col.x, col.currentY);
                            bestCand = cand;
                            TransformEngine::translate(bestCand, bestPos.x, bestPos.y);
                        }
                    }
                }
            }

            if (bestColIdx >= 0) {
                auto& col = columns[bestColIdx];
                BoundingBox2D candBBox = bestCand.boundingBox();
                col.currentY = candBBox.maxPoint.y + clearance;

                PlacedPart pRes;
                pRes.partId = part.id;
                pRes.sheetIndex = col.sheetIndex;
                pRes.position = bestPos;
                pRes.rotationDeg = bestRot;
                pRes.isMirrored = bestMirrored;
                pRes.placedOutline = bestCand;

                pRes.placedHoles = transformPartHoles(part.holes, part.outline, bestRot, bestPos, bestMirrored);

                result.placedParts.push_back(pRes);
                result.totalPartArea += inst.area;
                placed = true;
            }

            // 2. Try creating a new column on existing sheets
            if (!placed) {
                for (int shIdx = 0; shIdx <= currentSheet && !placed; ++shIdx) {
                    double rightX = margin;
                    for (const auto& col : columns) {
                        if (col.sheetIndex == shIdx) {
                            rightX = std::max(rightX, col.x + col.width + clearance);
                        }
                    }

                    for (const auto& orient : orientations) {
                        Polyline cand = orient.outline;
                        const double rot = orient.rotationDeg;
                        const bool mirrored = orient.isMirrored;

                        const double w = cand.boundingBox().width();
                        const double h = cand.boundingBox().height();

                        if ((rightX + w) <= stepW + 1e-4 && (margin + h) <= stepH + 1e-4 && fitsContainer(cand, rightX, margin)) {
                            Point2D pos(rightX, margin);
                            TransformEngine::translate(cand, pos.x, pos.y);

                            ColumnY newCol;
                            newCol.sheetIndex = shIdx;
                            newCol.x = rightX;
                            newCol.width = w;
                            newCol.currentY = margin + h + clearance;
                            columns.push_back(newCol);

                            PlacedPart pRes;
                            pRes.partId = part.id;
                            pRes.sheetIndex = shIdx;
                            pRes.position = pos;
                            pRes.rotationDeg = rot;
                            pRes.isMirrored = mirrored;
                            pRes.placedOutline = cand;

                            pRes.placedHoles = transformPartHoles(part.holes, part.outline, rot, pos, mirrored);

                            result.placedParts.push_back(pRes);
                            result.totalPartArea += inst.area;
                            placed = true;
                            break;
                        }
                    }
                }
            }

            // 3. Allocate a new sheet (never for a single container)
            if (!placed && !isContainer) {
                currentSheet++;
                int shIdx = currentSheet;

                for (const auto& orient : orientations) {
                    Polyline cand = orient.outline;
                    const double rot = orient.rotationDeg;
                    const bool mirrored = orient.isMirrored;

                    const double w = cand.boundingBox().width();
                    const double h = cand.boundingBox().height();

                    if ((margin + w) <= stepW + 1e-4 && (margin + h) <= stepH + 1e-4 && fitsContainer(cand, margin, margin)) {
                        Point2D pos(margin, margin);
                        TransformEngine::translate(cand, pos.x, pos.y);

                        ColumnY newCol;
                        newCol.sheetIndex = shIdx;
                        newCol.x = margin;
                        newCol.width = w;
                        newCol.currentY = margin + h + clearance;
                        columns.push_back(newCol);

                        PlacedPart pRes;
                        pRes.partId = part.id;
                        pRes.sheetIndex = shIdx;
                        pRes.position = pos;
                        pRes.rotationDeg = rot;
                        pRes.isMirrored = mirrored;
                        pRes.placedOutline = cand;

                        pRes.placedHoles = transformPartHoles(part.holes, part.outline, rot, pos, mirrored);

                        result.placedParts.push_back(pRes);
                        result.totalPartArea += inst.area;
                        placed = true;
                        break;
                    }
                }
            }

            if (!placed) {
                result.unplacedPartIds.push_back(part.id);
            }
        }
    }

    if (isContainer) {
        for (auto& pl : result.placedParts) {
            TransformEngine::translate(pl.placedOutline, cBox.minPoint.x, cBox.minPoint.y);
            for (auto& h : pl.placedHoles) {
                TransformEngine::translate(h, cBox.minPoint.x, cBox.minPoint.y);
            }
            pl.position = Point2D(pl.position.x + cBox.minPoint.x, pl.position.y + cBox.minPoint.y);
        }
    }

    int maxSheet = -1;
    for (const auto& pl : result.placedParts) {
        if (pl.sheetIndex > maxSheet) maxSheet = pl.sheetIndex;
    }
    result.sheetsUsed = maxSheet + 1;
    result.totalSheetArea = isContainer ? std::abs(sheet.containerVector->area())
                                        : static_cast<double>(result.sheetsUsed) * (sheet.width * sheet.height);
    if (result.totalSheetArea > 0.0) {
        result.materialUtilizationPercent = (result.totalPartArea / result.totalSheetArea) * 100.0;
    }

    return result;
}

} // namespace

NestResult NestingEngine::nest(
    const std::vector<NestPart>& parts,
    const NestSheet& sheet,
    const NestConfig& config,
    NestProgressCallback progressCallback
) {
    NestResult result;
    const double margin = (config.sheetMargin > 0.0) ? config.sheetMargin : sheet.margin;
    const double clearance = config.partClearance;

    std::vector<Instance> instances;
    for (const auto& p : parts) {
        double a = p.outline.area();
        BoundingBox2D b = p.outline.boundingBox();
        double maxDim = std::max(b.width(), b.height());
        for (int q = 0; q < p.quantity; ++q) {
            instances.push_back(Instance{p, a, maxDim});
        }
    }

    // Sort descending by area, then max dimension
    std::stable_sort(instances.begin(), instances.end(), [](const Instance& a, const Instance& b) {
        if (a.part.priority != b.part.priority) {
            return a.part.priority < b.part.priority;
        }
        if (std::abs(a.area - b.area) > 1e-3) {
            return a.area > b.area;
        }
        return a.maxDimension > b.maxDimension;
    });

    // Check if Guillotine mode is requested
    if (config.guillotineMode) {
        return nestGuillotine(instances, sheet, config, margin, clearance);
    }

    // Check if Arbitrary Container Vector mode is active
    const bool useContainer = sheet.containerVector.has_value() &&
                              sheet.containerVector->isClosed() &&
                              sheet.containerVector->pointCount() >= 3;

    std::vector<Polyline> insetContainers;
    BoundingBox2D containerBbox;
    if (useContainer) {
        insetContainers = ClipperEngine::offset({*sheet.containerVector}, -margin);
        if (insetContainers.empty()) {
            // Container too small for margin; cannot fit parts
            for (const auto& inst : instances) {
                result.unplacedPartIds.push_back(inst.part.id);
            }
            result.sheetsUsed = 1;
            result.totalSheetArea = std::abs(sheet.containerVector->area());
            return result;
        }
        containerBbox = sheet.containerVector->boundingBox();
    }

    int currentSheet = 0;
    const double stepSize = std::max(5.0, clearance);

    const auto baseRotations = computeBaseRotations(config);

    for (size_t instIdx = 0; instIdx < instances.size(); ++instIdx) {
        if (progressCallback) {
            if (!progressCallback(static_cast<int>(instIdx), static_cast<int>(instances.size()),
                                  "Nesting part " + std::to_string(instIdx + 1) + " of " + std::to_string(instances.size()))) {
                for (size_t k = instIdx; k < instances.size(); ++k) {
                    result.unplacedPartIds.push_back(instances[k].part.id);
                }
                break;
            }
        }

        const auto& inst = instances[instIdx];
        const auto& part = inst.part;
        const auto& rotations = part.allowedRotations.empty() ? baseRotations : part.allowedRotations;
        const bool canMirror = part.allowMirror.value_or(config.allowMirroring);
        const auto orientations = generateOrientations(part.outline, rotations, canMirror);

        bool placed = false;

        // 1. Try nest-in-holes if enabled
        if (config.nestInHoles) {
            for (auto& pl : result.placedParts) {
                if (pl.placedHoles.empty()) continue;

                for (const auto& hole : pl.placedHoles) {
                    auto insetHoles = ClipperEngine::offset({hole}, -clearance);
                    if (insetHoles.empty()) continue;

                    for (const auto& orient : orientations) {
                        Polyline cand = orient.outline;
                        const double rot = orient.rotationDeg;
                        const bool mirrored = orient.isMirrored;
                        BoundingBox2D candBBox = cand.boundingBox();
                        BoundingBox2D holeBBox = hole.boundingBox();

                        std::vector<Point2D> holeCandidates;
                        // Center candidate
                        holeCandidates.push_back(Point2D(
                            holeBBox.center().x - candBBox.center().x,
                            holeBBox.center().y - candBBox.center().y
                        ));

                        for (const auto& inHole : insetHoles) {
                            BoundingBox2D inBbox = inHole.boundingBox();
                            double minX = inBbox.minPoint.x - candBBox.minPoint.x;
                            double maxX = inBbox.maxPoint.x - candBBox.maxPoint.x;
                            double minY = inBbox.minPoint.y - candBBox.minPoint.y;
                            double maxY = inBbox.maxPoint.y - candBBox.maxPoint.y;
                            if (minX <= maxX && minY <= maxY) {
                                for (double y = minY; y <= maxY; y += stepSize) {
                                    for (double x = minX; x <= maxX; x += stepSize) {
                                        holeCandidates.push_back(Point2D(x, y));
                                    }
                                }
                            }
                        }

                        for (const auto& targetPos : holeCandidates) {
                            Polyline testCand = cand;
                            TransformEngine::translate(testCand, targetPos.x, targetPos.y);

                            if (isPolygonInsideBoundary(testCand, insetHoles)) {
                                std::vector<Polyline> holeObstacles;
                                for (const auto& other : result.placedParts) {
                                    if (other.sheetIndex == pl.sheetIndex && other.nestedInHole && other.parentPartId == pl.partId) {
                                        holeObstacles.push_back(other.placedOutline);
                                    }
                                }
                                bool holeCol = !holeObstacles.empty() && ClipperEngine::checkCollision(testCand, holeObstacles, clearance);
                                if (!holeCol) {
                                    PlacedPart pRes;
                                    pRes.partId = part.id;
                                    pRes.sheetIndex = pl.sheetIndex;
                                    pRes.position = targetPos;
                                    pRes.rotationDeg = rot;
                                    pRes.isMirrored = mirrored;
                                    pRes.placedOutline = testCand;
                                    pRes.nestedInHole = true;
                                    pRes.parentPartId = pl.partId;

                                    pRes.placedHoles = transformPartHoles(part.holes, part.outline, rot, targetPos, mirrored);

                                    result.placedParts.push_back(pRes);
                                    result.totalPartArea += inst.area;
                                    placed = true;
                                    break;
                                }
                            }
                        }
                        if (placed) break;
                    }
                    if (placed) break;
                }
                if (placed) break;
            }
        }

        if (placed) continue;

        // 2. Try placing on sheet(s) using bottom-left fill
        if (useContainer) {
            // Placing inside arbitrary container vector
            double bestX = 1e9, bestY = 1e9, bestRot = 0.0;
            bool bestMirrored = false;
            Polyline bestCand;

            for (const auto& orient : orientations) {
                const Polyline& rotatedPart = orient.outline;
                const double rot = orient.rotationDeg;
                const bool mirrored = orient.isMirrored;
                BoundingBox2D rBBox = rotatedPart.boundingBox();

                const double pW = rBBox.width();
                const double pH = rBBox.height();

                const double minSearchX = containerBbox.minPoint.x + margin;
                const double maxSearchX = containerBbox.maxPoint.x - margin - pW;
                const double minSearchY = containerBbox.minPoint.y + margin;
                const double maxSearchY = containerBbox.maxPoint.y - margin - pH;

                if (maxSearchX < minSearchX || maxSearchY < minSearchY) continue;

                std::vector<Point2D> candidates;
                candidates.push_back(Point2D(minSearchX, minSearchY));

                for (const auto& pl : result.placedParts) {
                    BoundingBox2D b = pl.placedOutline.boundingBox();
                    candidates.push_back(Point2D(b.maxPoint.x + clearance, minSearchY));
                    candidates.push_back(Point2D(minSearchX, b.maxPoint.y + clearance));
                    candidates.push_back(Point2D(b.maxPoint.x + clearance, b.minPoint.y));
                    candidates.push_back(Point2D(b.minPoint.x, b.maxPoint.y + clearance));

                    // True-shape tangential contact candidates around placed vertices
                    for (const auto& node : pl.placedOutline.nodes()) {
                        candidates.push_back(Point2D(node.point.x + clearance, node.point.y));
                        candidates.push_back(Point2D(node.point.x, node.point.y + clearance));
                        candidates.push_back(Point2D(node.point.x - pW - clearance, node.point.y));
                        candidates.push_back(Point2D(node.point.x, node.point.y - pH - clearance));
                    }
                }

                for (double y = minSearchY; y <= maxSearchY; y += stepSize) {
                    for (double x = minSearchX; x <= maxSearchX; x += stepSize) {
                        candidates.push_back(Point2D(x, y));
                    }
                }

                std::sort(candidates.begin(), candidates.end(), [](const Point2D& a, const Point2D& b) {
                    if (std::abs(a.y - b.y) > 1e-3) return a.y < b.y;
                    return a.x < b.x;
                });

                for (const auto& pt : candidates) {
                    if (pt.y > bestY) break;
                    if (std::abs(pt.y - bestY) <= 1e-3 && pt.x >= bestX) continue;
                    if (pt.x < minSearchX || pt.y < minSearchY || pt.x > maxSearchX || pt.y > maxSearchY) continue;

                    Polyline cand = rotatedPart;
                    TransformEngine::translate(cand, pt.x, pt.y);

                    if (isPolygonInsideBoundary(cand, insetContainers) &&
                        !checkCollision(cand, result.placedParts, 0, clearance)) {
                        if (pt.y < bestY - 1e-3 || (std::abs(pt.y - bestY) <= 1e-3 && pt.x < bestX)) {
                            bestY = pt.y;
                            bestX = pt.x;
                            bestRot = rot;
                            bestMirrored = mirrored;
                            bestCand = cand;
                        }
                    }
                }
            }

            if (bestX < 1e8) {
                PlacedPart pRes;
                pRes.partId = part.id;
                pRes.sheetIndex = 0;
                pRes.position = Point2D(bestX, bestY);
                pRes.rotationDeg = bestRot;
                pRes.isMirrored = bestMirrored;
                pRes.placedOutline = bestCand;

                pRes.placedHoles = transformPartHoles(part.holes, part.outline, bestRot, Point2D(bestX, bestY), bestMirrored);

                result.placedParts.push_back(pRes);
                result.totalPartArea += inst.area;
                placed = true;
            } else {
                result.unplacedPartIds.push_back(part.id);
            }
        } else {
            // Standard Rectangular Sheet
            for (int sheetIdx = 0; sheetIdx <= currentSheet && !placed; ++sheetIdx) {
                double bestX = 1e9, bestY = 1e9, bestRot = 0.0;
                bool bestMirrored = false;
                Polyline bestCand;

                for (const auto& orient : orientations) {
                    const Polyline& rotatedPart = orient.outline;
                    const double rot = orient.rotationDeg;
                    const bool mirrored = orient.isMirrored;
                    BoundingBox2D rBBox = rotatedPart.boundingBox();

                    const double pW = rBBox.width();
                    const double pH = rBBox.height();

                    const double maxX = sheet.width - margin - pW;
                    const double maxY = sheet.height - margin - pH;

                    if (maxX < margin || maxY < margin) continue;

                    std::vector<Point2D> candidates;
                    candidates.push_back(Point2D(margin, margin));

                    for (const auto& pl : result.placedParts) {
                        if (pl.sheetIndex != sheetIdx) continue;
                        const BoundingBox2D b = pl.placedOutline.boundingBox();
                        candidates.push_back(Point2D(b.maxPoint.x + clearance, margin));
                        candidates.push_back(Point2D(margin, b.maxPoint.y + clearance));
                        candidates.push_back(Point2D(b.maxPoint.x + clearance, b.minPoint.y));
                        candidates.push_back(Point2D(b.minPoint.x, b.maxPoint.y + clearance));
                        candidates.push_back(Point2D(b.maxPoint.x + clearance, b.maxPoint.y + clearance));

                        // True-shape tangential contact candidates around placed vertices
                        for (const auto& node : pl.placedOutline.nodes()) {
                            candidates.push_back(Point2D(node.point.x + clearance, node.point.y));
                            candidates.push_back(Point2D(node.point.x, node.point.y + clearance));
                            candidates.push_back(Point2D(node.point.x - pW - clearance, node.point.y));
                            candidates.push_back(Point2D(node.point.x, node.point.y - pH - clearance));
                        }
                    }

                    // Coarse fallback steps along edges
                    const double coarseStep = std::max(50.0, clearance * 5.0);
                    for (double y = margin; y <= maxY; y += coarseStep) {
                        candidates.push_back(Point2D(margin, y));
                    }
                    for (double x = margin; x <= maxX; x += coarseStep) {
                        candidates.push_back(Point2D(x, margin));
                    }

                    std::sort(candidates.begin(), candidates.end(), [](const Point2D& a, const Point2D& b) {
                        if (std::abs(a.y - b.y) > 1e-3) return a.y < b.y;
                        return a.x < b.x;
                    });

                    for (const auto& pt : candidates) {
                        if (pt.y > bestY) break;
                        if (std::abs(pt.y - bestY) <= 1e-3 && pt.x >= bestX) continue;
                        if (pt.x < margin || pt.y < margin || pt.x > maxX || pt.y > maxY) continue;

                        Polyline cand = rotatedPart;
                        TransformEngine::translate(cand, pt.x, pt.y);

                        if (!checkCollision(cand, result.placedParts, sheetIdx, clearance)) {
                            if (pt.y < bestY - 1e-3 || (std::abs(pt.y - bestY) <= 1e-3 && pt.x < bestX)) {
                                bestY = pt.y;
                                bestX = pt.x;
                                bestRot = rot;
                                bestMirrored = mirrored;
                                bestCand = cand;
                            }
                        }
                    }
                }

                if (bestX < 1e8) {
                    PlacedPart pRes;
                    pRes.partId = part.id;
                    pRes.sheetIndex = sheetIdx;
                    pRes.position = Point2D(bestX, bestY);
                    pRes.rotationDeg = bestRot;
                    pRes.isMirrored = bestMirrored;
                    pRes.placedOutline = bestCand;

                    pRes.placedHoles = transformPartHoles(part.holes, part.outline, bestRot, Point2D(bestX, bestY), bestMirrored);

                    result.placedParts.push_back(pRes);
                    result.totalPartArea += inst.area;
                    placed = true;
                    break;
                }
            }

            // 3. If still not placed, allocate new sheet
            if (!placed) {
                currentSheet++;
                int sheetIdx = currentSheet;

                for (const auto& orient : orientations) {
                    Polyline rotatedPart = orient.outline;
                    TransformEngine::translate(rotatedPart, margin, margin);

                    if (rotatedPart.boundingBox().maxPoint.x <= sheet.width - margin &&
                        rotatedPart.boundingBox().maxPoint.y <= sheet.height - margin) {
                        PlacedPart pRes;
                        pRes.partId = part.id;
                        pRes.sheetIndex = sheetIdx;
                        pRes.position = Point2D(margin, margin);
                        pRes.rotationDeg = orient.rotationDeg;
                        pRes.isMirrored = orient.isMirrored;
                        pRes.placedOutline = rotatedPart;

                        pRes.placedHoles = transformPartHoles(part.holes, part.outline, orient.rotationDeg, Point2D(margin, margin), orient.isMirrored);

                        result.placedParts.push_back(pRes);
                        result.totalPartArea += inst.area;
                        placed = true;
                        break;
                    }
                }

                if (!placed) {
                    result.unplacedPartIds.push_back(part.id);
                }
            }
        }
    }

    // Compute metrics
    if (useContainer) {
        result.sheetsUsed = 1;
        result.totalSheetArea = std::abs(sheet.containerVector->area());
    } else {
        int maxSheet = -1;
        for (const auto& pl : result.placedParts) {
            if (pl.sheetIndex > maxSheet) maxSheet = pl.sheetIndex;
        }
        result.sheetsUsed = maxSheet + 1;
        result.totalSheetArea = static_cast<double>(result.sheetsUsed) * (sheet.width * sheet.height);
    }

    if (result.totalSheetArea > 0.0) {
        result.materialUtilizationPercent = (result.totalPartArea / result.totalSheetArea) * 100.0;
    }

    return result;
}

} // namespace degmill::geometry
