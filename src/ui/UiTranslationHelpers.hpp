// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QCoreApplication>
#include <QLatin1StringView>
#include <QRegularExpression>
#include <QString>
#include <string>

#include "cam/Toolpath.hpp"

namespace degmill::ui {

inline QString translatedStrategyName(cam::ToolpathStrategy s) {
    static constexpr const char* kKeys[] = {
        QT_TRANSLATE_NOOP("ToolpathStrategy", "2D Profile"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "2D Pocket"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "V-Carve (3D)"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "Drilling"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "3D Relief Machining"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "3D Feature Machining"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "Z-Level Roughing"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "2D Edge Roundover / Moulding"),
        QT_TRANSLATE_NOOP("ToolpathStrategy", "CNC Halftone")
    };
    const int idx = static_cast<int>(s);
    if (idx >= 0 && idx < static_cast<int>(sizeof(kKeys) / sizeof(kKeys[0]))) {
        return QCoreApplication::translate("ToolpathStrategy", kKeys[idx]);
    }
    return QCoreApplication::translate("ToolpathStrategy", cam::strategyDisplayName(s));
}

inline QString translatedLibraryCategory(const QString& category) {
    static constexpr const char* kCategories[] = {
        QT_TRANSLATE_NOOP("LibraryCategories", "User Library"),
        QT_TRANSLATE_NOOP("LibraryCategories", "User 3D Library"),
        QT_TRANSLATE_NOOP("LibraryCategories", "Frames & Borders"),
        QT_TRANSLATE_NOOP("LibraryCategories", "Corners"),
        QT_TRANSLATE_NOOP("LibraryCategories", "Flourishes & Rosettes"),
        QT_TRANSLATE_NOOP("LibraryCategories", "Badges & Shields"),
        QT_TRANSLATE_NOOP("LibraryCategories", "Coats of Arms & Shields"),
        QT_TRANSLATE_NOOP("LibraryCategories", "Frames & Mouldings")
    };
    for (const char* key : kCategories) {
        if (category == QLatin1StringView(key)) {
            return QCoreApplication::translate("LibraryCategories", key);
        }
    }
    return category;
}

inline QString translatedCoreMessage(const std::string& rawMsg) {
    if (rawMsg.empty()) return QString();

    static constexpr const char* kKnownMessages[] = {
        // Polyline::filletCorner
        QT_TRANSLATE_NOOP("CoreMessages", "Polyline must have at least 3 points to fillet a corner."),
        QT_TRANSLATE_NOOP("CoreMessages", "Fillet radius must be greater than zero."),
        QT_TRANSLATE_NOOP("CoreMessages", "Corner index out of range."),
        QT_TRANSLATE_NOOP("CoreMessages", "Cannot fillet an endpoint of an open polyline."),
        QT_TRANSLATE_NOOP("CoreMessages", "Adjacent segment is too short or degenerate."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segments are collinear; no corner to fillet."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segments are anti-parallel; cannot fillet."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segment is too short for the specified fillet radius."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segments are collinear; cannot create Dog-Bone."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segment is too short for the specified Dog-Bone radius."),
        QT_TRANSLATE_NOOP("CoreMessages", "Outgoing segment is too short for the specified T-Bone diameter."),
        QT_TRANSLATE_NOOP("CoreMessages", "Incoming segment is too short for the specified T-Bone diameter."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segment is too short for the specified external arc radius."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segments are collinear or anti-parallel; cannot chamfer."),
        QT_TRANSLATE_NOOP("CoreMessages", "Segment is too short for the specified chamfer distance."),
        // CamEngine::recalculateToolpath
        QT_TRANSLATE_NOOP("CoreMessages", "2D Profile toolpath has no valid associated vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "2D Pocket toolpath has no valid associated vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "V-Carve toolpath has no valid associated vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "Drilling toolpath has no valid associated vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "3D Relief toolpath requires a non-empty 3D relief model."),
        QT_TRANSLATE_NOOP("CoreMessages", "3D Relief (Selected Vectors) toolpath has no valid boundary vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "3D Z-Level Roughing toolpath requires a non-empty 3D relief model."),
        QT_TRANSLATE_NOOP("CoreMessages", "3D Z-Level Roughing (Selected Vectors) toolpath has no valid boundary vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "3D Feature Machining toolpath has no valid associated vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "2D Edge Roundover / Moulding toolpath has no valid associated vectors."),
        QT_TRANSLATE_NOOP("CoreMessages", "CNC Halftone toolpath requires at least one non-empty bitmap layer."),
        QT_TRANSLATE_NOOP("CoreMessages", "CNC Halftone source bitmap layer is missing or empty."),
        QT_TRANSLATE_NOOP("CoreMessages", "Recalculation produced an empty toolpath. Verify vector closure, boundaries, and tool parameters."),
        // CamEngine::extractRightHalfProfile
        QT_TRANSLATE_NOOP("CoreMessages", "Selected vector must be an open right half-profile contour (closed vectors are not supported)."),
        QT_TRANSLATE_NOOP("CoreMessages", "Selected half-profile must contain at least 2 nodes."),
        QT_TRANSLATE_NOOP("CoreMessages", "Selected half-profile produced fewer than 2 valid geometry points."),
        QT_TRANSLATE_NOOP("CoreMessages", "Unable to sample valid geometry from selected half-profile."),
        QT_TRANSLATE_NOOP("CoreMessages", "Invalid profile height (Y decreases along the curve). Draw ONLY the open right half-profile increasing upward (Y- tip to Y+ shank); full symmetric shapes (like a whole 'V') or downward loops are rejected."),
        QT_TRANSLATE_NOOP("CoreMessages", "Left half-profile detected (X decreases). Draw strictly the RIGHT half-profile moving outward in +X from bottom tip to top."),
        QT_TRANSLATE_NOOP("CoreMessages", "Undercut or overhang detected (X decreases moving upward). Custom Form Tools require X to increase monotonically outward from the axis."),
        QT_TRANSLATE_NOOP("CoreMessages", "Half-profile must have a non-zero radial width (X+ span > 0 mm)."),
        QT_TRANSLATE_NOOP("CoreMessages", "Half-profile must have a non-zero cutting height (Y+ span > 0 mm)."),
        // AssetLibrary / ToolDatabase
        QT_TRANSLATE_NOOP("CoreMessages", "Cannot open built-in 3D asset resource."),
        QT_TRANSLATE_NOOP("CoreMessages", "Schema initialization failed")
    };

    const QString msg = QString::fromStdString(rawMsg);
    for (const char* key : kKnownMessages) {
        if (msg == QLatin1StringView(key)) {
            return QCoreApplication::translate("CoreMessages", key);
        }
    }

    static const QRegularExpression rxSmallContour(
        QStringLiteral("^Internal contour #(\\d+) is smaller than tool outer diameter \\(([^)]+) mm\\); verify clearance to avoid gouging opposite walls\\.$"));
    const QRegularExpressionMatch mSmall = rxSmallContour.match(msg);
    if (mSmall.hasMatch()) {
        return QCoreApplication::translate(
            "CoreMessages",
            "Internal contour #%1 is smaller than tool outer diameter (%2 mm); verify clearance to avoid gouging opposite walls.")
            .arg(mSmall.captured(1), mSmall.captured(2));
    }

    static const QRegularExpression rxCollapsed(
        QStringLiteral("^Contour #(\\d+) collapsed under tip radius offset and was skipped\\.$"));
    const QRegularExpressionMatch mCollapsed = rxCollapsed.match(msg);
    if (mCollapsed.hasMatch()) {
        return QCoreApplication::translate(
            "CoreMessages",
            "Contour #%1 collapsed under tip radius offset and was skipped.")
            .arg(mCollapsed.captured(1));
    }

    return msg;
}

} // namespace degmill::ui
