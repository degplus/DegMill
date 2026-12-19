// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "AppSettings.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QtGlobal>
#include <algorithm>
#include <cmath>

namespace degmill::core {

namespace {

int clampAllowedAutosave(int minutes) {
    if (minutes <= 0) return 0;
    if (minutes <= 2) return 2;
    if (minutes <= 5) return 5;
    return 10;
}

int clampAllowedSculptDisplay(int mode) {
    if (mode == 512 || mode == 1024 || mode == 0) return mode;
    return 0;
}

QString normalizeShortcutString(const QString& seqStr) {
    const QString trimmed = seqStr.trimmed();
    if (trimmed.isEmpty()) {
        return QString();
    }
    const QKeySequence ks = QKeySequence::fromString(trimmed, QKeySequence::PortableText);
    return ks.isEmpty() ? QString() : ks.toString(QKeySequence::PortableText);
}

QString standardKeyOrFallback(QKeySequence::StandardKey key, const QString& fallback) {
    const QKeySequence ks(key);
    return ks.isEmpty() ? fallback : ks.toString(QKeySequence::PortableText);
}

} // namespace

const std::vector<ShortcutDefinition>& AppSettings::shortcutDefinitions() {
    auto cat = [](const char* s) { return QString::fromUtf8(s); };
    static const std::vector<ShortcutDefinition> defs = {
        // File
        {QStringLiteral("file.new"),        cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "New Model...")),            standardKeyOrFallback(QKeySequence::New,       QStringLiteral("Ctrl+N"))},
        {QStringLiteral("file.open"),       cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Open...")),                 standardKeyOrFallback(QKeySequence::Open,      QStringLiteral("Ctrl+O"))},
        {QStringLiteral("file.close"),      cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Close Model")),             QString()},
        {QStringLiteral("file.save"),       cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Save")),                    standardKeyOrFallback(QKeySequence::Save,      QStringLiteral("Ctrl+S"))},
        {QStringLiteral("file.saveAs"),     cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Save As...")),              standardKeyOrFallback(QKeySequence::SaveAs,    QStringLiteral("Ctrl+Shift+S"))},
        {QStringLiteral("file.print"),      cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Print...")),                standardKeyOrFallback(QKeySequence::Print,     QStringLiteral("Ctrl+P"))},
        {QStringLiteral("file.exportPdf"),  cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Export PDF...")),           QString()},
        {QStringLiteral("file.quit"),       cat(QT_TRANSLATE_NOOP("AppSettings", "File")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Quit")),                    standardKeyOrFallback(QKeySequence::Quit,      QStringLiteral("Ctrl+Q"))},

        // Edit
        {QStringLiteral("edit.undo"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Undo")),                    standardKeyOrFallback(QKeySequence::Undo,      QStringLiteral("Ctrl+Z"))},
        {QStringLiteral("edit.redo"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Redo")),                    QStringLiteral("Ctrl+Y")},
        {QStringLiteral("edit.cut"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Cut")),                     standardKeyOrFallback(QKeySequence::Cut,       QStringLiteral("Ctrl+X"))},
        {QStringLiteral("edit.copy"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Copy")),                    standardKeyOrFallback(QKeySequence::Copy,      QStringLiteral("Ctrl+C"))},
        {QStringLiteral("edit.paste"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Paste")),                   standardKeyOrFallback(QKeySequence::Paste,     QStringLiteral("Ctrl+V"))},
        {QStringLiteral("edit.delete"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Delete")),                  standardKeyOrFallback(QKeySequence::Delete,    QStringLiteral("Del"))},
        {QStringLiteral("edit.selectAll"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Select All")),              standardKeyOrFallback(QKeySequence::SelectAll, QStringLiteral("Ctrl+A"))},
        {QStringLiteral("edit.group"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Group")),                   QStringLiteral("Ctrl+G")},
        {QStringLiteral("edit.ungroup"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Ungroup")),                 QStringLiteral("Ctrl+U")},
        {QStringLiteral("edit.preferences"),cat(QT_TRANSLATE_NOOP("AppSettings", "Edit")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Preferences...")),          QStringLiteral("Ctrl+Shift+P")},

        // View
        {QStringLiteral("view.2d"),              cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "2D View")),                        QStringLiteral("F2")},
        {QStringLiteral("view.3d"),              cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "3D View")),                        QStringLiteral("F3")},
        {QStringLiteral("view.sideBySide"),      cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Tile Views Side-by-Side")),        QStringLiteral("F4")},
        {QStringLiteral("view.snap"),            cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Toggle Snap")),                    QStringLiteral("F5")},
        {QStringLiteral("view.origin2d"),        cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Origin / Cartesian Axes (2D)")), QStringLiteral("F6")},
        {QStringLiteral("view.origin3d"),        cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show 3D Origin")),                 QStringLiteral("F7")},
        {QStringLiteral("view.fit"),             cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Fit View to Stock")),              QStringLiteral("F")},
        {QStringLiteral("view.fitVectors"),      cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Fit View to All Vectors")),        QString()},
        {QStringLiteral("view.zoomIn"),          cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Zoom In")),                        QString()},
        {QStringLiteral("view.zoomOut"),         cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Zoom Out")),                       QString()},
        {QStringLiteral("view.zoom1to1"),        cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Zoom 1:1 (Real Size)")),           QString()},
        {QStringLiteral("view.zoomSelection"),   cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Zoom to Selection")),              QString()},
        {QStringLiteral("view.bridges"),         cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Holding Tabs / Bridges")),    QStringLiteral("Ctrl+B")},
        {QStringLiteral("view.grid"),            cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Grid")),                      QString()},
        {QStringLiteral("view.guidelines"),      cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Guidelines")),                QString()},
        {QStringLiteral("view.clearGuidelines"), cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Clear All Guidelines")),           QString()},
        {QStringLiteral("view.vectorDirection"), cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Vector Direction")),          QString()},
        {QStringLiteral("view.rulers"),          cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Rulers")),                    QString()},
        {QStringLiteral("view.reliefDepth2d"),   cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Relief Depth Preview (2D)")), QString()},
        {QStringLiteral("view.save3dImage"),     cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Save 3D View Image...")),          QString()},
        {QStringLiteral("view.zeroPlane3d"),     cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Zero Plane (3D)")),           QString()},
        {QStringLiteral("view.stockBlock3d"),    cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Stock Block (3D)")),          QString()},
        {QStringLiteral("view.vectors3d"),       cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Vectors 3D")),                QString()},
        {QStringLiteral("view.toolpaths3d"),     cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Toolpaths (3D)")),            QString()},
        {QStringLiteral("view.top"),             cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Top (Z+)")),                       QStringLiteral("Ctrl+8")},
        {QStringLiteral("view.bottom"),          cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Bottom (Z-)")),                    QStringLiteral("Ctrl+2")},
        {QStringLiteral("view.front"),           cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Front (Y-)")),                     QStringLiteral("Ctrl+5")},
        {QStringLiteral("view.back"),            cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Back (Y+)")),                      QStringLiteral("Ctrl+0")},
        {QStringLiteral("view.left"),            cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Left (X-)")),                      QStringLiteral("Ctrl+4")},
        {QStringLiteral("view.right"),           cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Right (X+)")),                     QStringLiteral("Ctrl+6")},
        {QStringLiteral("view.isoFL"),           cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Isometric Front-Left (SW)")),      QStringLiteral("Ctrl+1")},
        {QStringLiteral("view.isoFR"),           cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Isometric Front-Right (SE)")),     QStringLiteral("Ctrl+3")},
        {QStringLiteral("view.isoBL"),           cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Isometric Back-Left (NW)")),       QStringLiteral("Ctrl+7")},
        {QStringLiteral("view.isoBR"),           cat(QT_TRANSLATE_NOOP("AppSettings", "View")), cat(QT_TRANSLATE_NOOP("AppSettings", "Isometric Back-Right (NE)")),      QStringLiteral("Ctrl+9")},

        // Model
        {QStringLiteral("model.setSize"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Set Size...")),                  QString()},
        {QStringLiteral("model.fitToVectors"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Fit Model to Vectors...")),      QString()},
        {QStringLiteral("model.setPosition"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Set Position / Origin...")),     QString()},
        {QStringLiteral("model.adjustResolution"), cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Adjust Resolution...")),         QString()},
        {QStringLiteral("model.mirrorH"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Mirror Horizontal (Flip X)")),   QString()},
        {QStringLiteral("model.mirrorV"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Mirror Vertical (Flip Y)")),     QString()},
        {QStringLiteral("model.rotateCW"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Rotate 90° Clockwise")),         QString()},
        {QStringLiteral("model.rotateCCW"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Rotate 90° Counter-Clockwise")), QString()},
        {QStringLiteral("model.addBorder"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Add Border...")),                QString()},
        {QStringLiteral("model.crop"),             cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Crop Model")),                   QString()},
        {QStringLiteral("model.invertZ"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Model")), cat(QT_TRANSLATE_NOOP("AppSettings", "Invert Model Z")),               QString()},

        // Vectors
        {QStringLiteral("vec.import"),            cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Import Vectors...")),               QString()},
        {QStringLiteral("vec.export"),            cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Export Vectors...")),               QString()},
        {QStringLiteral("vec.library"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Vector Library...")),               QString()},
        {QStringLiteral("vec.saveToLibrary"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Save Selection to Vector Library...")), QString()},
        {QStringLiteral("vec.createSingleLine"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Single Line...")),           QStringLiteral("Shift+Q")},
        {QStringLiteral("vec.createPolyline"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Polyline")),                 QStringLiteral("Q")},
        {QStringLiteral("vec.createBezier"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Bézier Curve (Pen Tool)")),  QStringLiteral("Shift+B")},
        {QStringLiteral("vec.createArc"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Arc...")),                   QStringLiteral("Shift+A")},
        {QStringLiteral("vec.createRect"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Rectangle")),                QStringLiteral("Shift+R")},
        {QStringLiteral("vec.createCircle"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Circle")),                   QStringLiteral("Shift+C")},
        {QStringLiteral("vec.createEllipse"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Ellipse")),                  QStringLiteral("Shift+E")},
        {QStringLiteral("vec.createPolygon"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Polygon...")),               QString()},
        {QStringLiteral("vec.createStar"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Star...")),                  QString()},
        {QStringLiteral("vec.createText"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Text Vector...")),           QString()},
        {QStringLiteral("vec.transform"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Transform Vector")),                QStringLiteral("T")},
        {QStringLiteral("vec.nodeEdit"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")),                    QStringLiteral("N")},
        {QStringLiteral("vec.fillet"),            cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Fillet / Chamfer...")),             QString()},
        {QStringLiteral("vec.offset"),            cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Offset Vectors...")),               QStringLiteral("Shift+O")},
        {QStringLiteral("vec.spline"),            cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Spline Vectors (Smooth)...")),      QString()},
        {QStringLiteral("vec.fitArcs"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Fit Arcs to Vectors...")),          QString()},
        {QStringLiteral("vec.bridges"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create / Edit Bridges...")),        QString()},
        {QStringLiteral("vec.reverse"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Reverse Vector Direction")),        QString()},
        {QStringLiteral("vec.joinSmooth"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Join with Smooth Curve")),          QString()},
        {QStringLiteral("vec.joinLine"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Join with Line")),                  QString()},
        {QStringLiteral("vec.joinMoveEnds"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Join by Moving End Points")),       QString()},
        {QStringLiteral("vec.joinCoincident"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Join with Coincident Nodes")),      QString()},
        {QStringLiteral("vec.closeSmooth"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Close with Smooth Curve")),         QString()},
        {QStringLiteral("vec.closeLine"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Close with Line")),                 QString()},
        {QStringLiteral("vec.closeMoveEnd"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Close by Moving End Point")),       QString()},
        {QStringLiteral("vec.weld"),              cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Weld (Union)")),                    QString()},
        {QStringLiteral("vec.subtract"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Subtract (Difference)")),           QString()},
        {QStringLiteral("vec.intersect"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Intersect")),                       QString()},
        {QStringLiteral("vec.explode"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Explode")),                         QString()},
        {QStringLiteral("vec.trim"),              cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Trim Vectors (Scissors)...")),      QStringLiteral("Shift+X")},
        {QStringLiteral("vec.slice"),             cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Slice Vector")),                    QStringLiteral("Shift+S")},
        {QStringLiteral("vec.clipBoundary"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Clip Vectors to Boundary...")),     QString()},
        {QStringLiteral("vec.boundaryFromRelief"),cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Boundary from Relief...")),  QString()},
        {QStringLiteral("vec.alignLeft"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Left")),                      QString()},
        {QStringLiteral("vec.alignCenterH"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Horizontal Center")),         QString()},
        {QStringLiteral("vec.alignRight"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Right")),                     QString()},
        {QStringLiteral("vec.alignTop"),          cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Top")),                       QString()},
        {QStringLiteral("vec.alignCenterV"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Vertical Center")),           QString()},
        {QStringLiteral("vec.alignBottom"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Bottom")),                    QString()},
        {QStringLiteral("vec.alignCenterBoth"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align Center (Mutual / Combined)")),QString()},
        {QStringLiteral("vec.alignToAnchor"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Align to Anchor (Last Selected)")), QStringLiteral("Shift+F9")},
        {QStringLiteral("vec.centerInModel"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Center in Model")),                 QStringLiteral("F9")},
        {QStringLiteral("vec.mirrorPanel"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Mirror Settings (Tool Panel)...")), QString()},
        {QStringLiteral("vec.mirrorModelH"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Mirror Across Model (H)")),         QString()},
        {QStringLiteral("vec.mirrorModelV"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Mirror Across Model (V)")),         QString()},
        {QStringLiteral("vec.blockCopy"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Block and Rotate Copy...")),        QString()},
        {QStringLiteral("vec.pasteAlongCurve"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Paste Along Curve...")),            QString()},
        {QStringLiteral("vec.envelopeDistort"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Envelope Distortion")),             QString()},
        {QStringLiteral("vec.nesting"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Nest Vectors...")),                 QString()},
        {QStringLiteral("vec.doctor"),            cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Vector Doctor (Diagnostics)...")),  QString()},
        {QStringLiteral("vec.measure"),           cat(QT_TRANSLATE_NOOP("AppSettings", "Vectors")), cat(QT_TRANSLATE_NOOP("AppSettings", "Measure Tool")),                    QString()},

        // Node Editing (Contextual)
        {QStringLiteral("node.smooth"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Smooth Node")),                    QStringLiteral("S"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.cusp"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Corner / Cusp Node")),             QStringLiteral("K"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.symmetric"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Symmetric Node")),                 QStringLiteral("Y"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.line"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Convert Span to Line")),           QStringLiteral("L"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.arc"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Convert Span to Arc")),            QStringLiteral("A"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.bezier"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Convert Span to Bézier")),         QStringLiteral("B"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.insert"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Insert Node / Bridge at Cursor")), QStringLiteral("I"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.startPoint"), cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Set Start Point at Cursor")),      QStringLiteral("P"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.cut"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Cut Vector at Cursor")),           QStringLiteral("C"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.removeSpan"), cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Remove Span at Cursor")),          QStringLiteral("R"), ShortcutContext::NodeEdit2D},
        {QStringLiteral("node.delete"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Node Editing")), cat(QT_TRANSLATE_NOOP("AppSettings", "Delete Selected Node / Bridge")),  QStringLiteral("D"), ShortcutContext::NodeEdit2D},

        // Bitmap
        {QStringLiteral("bmp.import"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Import Image...")),              QString()},
        {QStringLiteral("bmp.paste"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Paste Image from Clipboard")),   QString()},
        {QStringLiteral("bmp.realign"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Realign / Transform Bitmap")),   QString()},
        {QStringLiteral("bmp.fitModel"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Fit to Model")),                 QString()},
        {QStringLiteral("bmp.centerModel"), cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Center in Model")),              QString()},
        {QStringLiteral("bmp.rotateCW"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Rotate 90° Clockwise")),         QString()},
        {QStringLiteral("bmp.rotateCCW"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Rotate 90° Counter-Clockwise")), QString()},
        {QStringLiteral("bmp.invertColors"),cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Invert Colors")),                  QString()},
        {QStringLiteral("bmp.vectorize"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Vectorize Bitmap Image...")),    QString()},
        {QStringLiteral("bmp.toRelief"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap to Relief...")),          QString()},
        {QStringLiteral("bmp.halftone"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap")), cat(QT_TRANSLATE_NOOP("AppSettings", "CNC Halftone...")),              QString()},

        // Relief
        {QStringLiteral("relief.import3d"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Import 3D Model...")),            QString()},
        {QStringLiteral("relief.exportStl"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Export 3D Mesh...")),              QString()},
        {QStringLiteral("relief.exportImg"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Export Heightfield Image...")),   QString()},
        {QStringLiteral("relief.library3d"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "3D Library...")),                  QString()},
        {QStringLiteral("relief.saveToLibrary"), cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Save Active Relief to 3D Library...")), QString()},
        {QStringLiteral("relief.transform"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Transform Relief / 3D Model...")), QString()},
        {QStringLiteral("relief.shapeEditor"), cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Shape Editor...")),               QStringLiteral("F12")},
        {QStringLiteral("relief.twoRail"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Two-Rail Sweep...")),             QString()},
        {QStringLiteral("relief.spinTurn"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Spin / Turn...")),                QString()},
        {QStringLiteral("relief.weave"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Weave Relief...")),               QString()},
        {QStringLiteral("relief.extrude"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Extrude Relief...")),             QString()},
        {QStringLiteral("relief.texture"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Texture Relief...")),             QString()},
        {QStringLiteral("relief.emboss"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Emboss Relief...")),              QString()},
        {QStringLiteral("relief.scale"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Scale Relief...")),               QString()},
        {QStringLiteral("relief.invert"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Invert Relief")),                 QString()},
        {QStringLiteral("relief.smooth"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Smooth Relief...")),              QString()},
        {QStringLiteral("relief.offset"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Offset Relief...")),              QString()},
        {QStringLiteral("relief.zeroInside"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Zero Inside Vector(s)...")),      QString()},
        {QStringLiteral("relief.zeroOutside"), cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Zero Outside Vector(s)...")),     QString()},
        {QStringLiteral("relief.reset"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Relief")), cat(QT_TRANSLATE_NOOP("AppSettings", "Reset Relief")),                  QStringLiteral("Shift+Del")},

        // Sculpting
        {QStringLiteral("sculpt.smooth"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Smooth Brush")),          QString()},
        {QStringLiteral("sculpt.deposit"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Deposit Brush")),         QString()},
        {QStringLiteral("sculpt.carve"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Carve Brush")),           QString()},
        {QStringLiteral("sculpt.smudge"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Smudge Brush")),          QString()},
        {QStringLiteral("sculpt.eraser"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Eraser Brush")),          QString()},
        {QStringLiteral("sculpt.radiusDown"), cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Decrease Brush Radius")), QStringLiteral("["), ShortcutContext::Sculpt3D},
        {QStringLiteral("sculpt.radiusUp"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Sculpting")), cat(QT_TRANSLATE_NOOP("AppSettings", "Increase Brush Radius")), QStringLiteral("]"), ShortcutContext::Sculpt3D},

        // Toolpaths
        {QStringLiteral("cam.materialSetup"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Material Setup...")),              QStringLiteral("Z")},
        {QStringLiteral("cam.toolDatabase"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Tool Database...")),               QStringLiteral("Ctrl+D")},
        {QStringLiteral("cam.createFormTool"), cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Custom Form Tool...")),     QString()},
        {QStringLiteral("cam.profile2d"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "2D Profile Toolpath...")),         QString()},
        {QStringLiteral("cam.pocket2d"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "2D Pocket (Clearing)...")),        QString()},
        {QStringLiteral("cam.vcarve"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "V-Bit Carving...")),               QString()},
        {QStringLiteral("cam.drilling2d"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "2D Drilling Toolpath...")),        QString()},
        {QStringLiteral("cam.roundover2d"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "2D Edge Roundover / Moulding...")),QString()},
        {QStringLiteral("cam.relief3d"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "3D Machine Relief...")),           QString()},
        {QStringLiteral("cam.roughing3d"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "3D Roughing (Z-Level)...")),       QString()},
        {QStringLiteral("cam.feature3d"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "3D Feature Machining...")),        QString()},
        {QStringLiteral("cam.saveGcode"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Save Toolpaths (G-Code)...")),     QStringLiteral("Ctrl+T")},
        {QStringLiteral("cam.recalculate"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Recalculate Toolpath")),           QStringLiteral("Ctrl+Shift+R")},
        {QStringLiteral("cam.batchCalculate"), cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Batch Calculate Toolpaths...")),   QString()},
        {QStringLiteral("cam.summary"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpath Summary / Report...")),   QString()},
        {QStringLiteral("cam.simAnimated"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Simulate Toolpath (Animated)...")),QStringLiteral("Alt+1")},
        {QStringLiteral("cam.simFast"),        cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Simulate Toolpath (Fast)")),       QStringLiteral("Alt+2")},
        {QStringLiteral("cam.simAll"),         cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Simulate All Toolpaths")),         QStringLiteral("Alt+3")},
        {QStringLiteral("cam.simReset"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Reset Simulation")),               QStringLiteral("Alt+4")},
        {QStringLiteral("cam.simDelete"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Delete Simulation")),              QStringLiteral("Alt+5")},
        {QStringLiteral("cam.deleteWaste"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Delete Waste Material")),          QStringLiteral("Alt+6")},
        {QStringLiteral("cam.reliefFromSim"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Create Relief from Simulation")),  QString()},
        {QStringLiteral("cam.showRapid"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Rapid Moves (G0)")),          QString()},
        {QStringLiteral("cam.showFeed"),       cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Feed Moves (G1)")),           QString()},
        {QStringLiteral("cam.showArrows"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths")), cat(QT_TRANSLATE_NOOP("AppSettings", "Show Toolpath Direction Arrows")), QString()},

        // Window
        {QStringLiteral("win.assistant"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Assistant Dock")),          QString()},
        {QStringLiteral("win.toolSettings"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Tool Settings Dock")),      QString()},
        {QStringLiteral("win.toolpaths"),     cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Toolpaths Dock")),          QString()},
        {QStringLiteral("win.vectorLayers"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Vector Layers Dock")),      QString()},
        {QStringLiteral("win.reliefLayers"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Relief Layers Dock")),      QString()},
        {QStringLiteral("win.bitmapLayers"),  cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Bitmap Layers Dock")),      QString()},
        {QStringLiteral("win.saveLayout"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Save Workspace Layout...")),  QString()},
        {QStringLiteral("win.loadLayout"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Load Workspace Layout...")),  QString()},
        {QStringLiteral("win.resetLayout"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Window")), cat(QT_TRANSLATE_NOOP("AppSettings", "Reset Workspace Layout")),    QString()},

        // Help
        {QStringLiteral("help.userManual"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Help")),   cat(QT_TRANSLATE_NOOP("AppSettings", "User Manual")),               QStringLiteral("F1")},
        {QStringLiteral("help.quickGuide"),   cat(QT_TRANSLATE_NOOP("AppSettings", "Help")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Quick Guide & Docs...")),     QString()},
        {QStringLiteral("help.website"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Help")),   cat(QT_TRANSLATE_NOOP("AppSettings", "DegMill Website...")),        QString()},
        {QStringLiteral("help.reportBug"),    cat(QT_TRANSLATE_NOOP("AppSettings", "Help")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Report a Bug...")),           QString()},
        {QStringLiteral("help.support"),      cat(QT_TRANSLATE_NOOP("AppSettings", "Help")),   cat(QT_TRANSLATE_NOOP("AppSettings", "Support / Donate...")),       QString()},
    };
    return defs;
}

const ShortcutDefinition* AppSettings::findShortcutDefinition(const QString& id) {
    for (const auto& def : shortcutDefinitions()) {
        if (def.id == id) return &def;
    }
    return nullptr;
}

QString AppSettings::contextLabel(ShortcutContext ctx) {
    switch (ctx) {
        case ShortcutContext::NodeEdit2D: return tr("2D Node Edit");
        case ShortcutContext::Sculpt3D:   return tr("3D Sculpt");
        case ShortcutContext::Global:
        default:                          return tr("Global");
    }
}

QKeySequence AppSettings::resolvedShortcut(const AppSettingsData& data, const QString& id) {
    auto it = data.customShortcuts.constFind(id);
    if (it != data.customShortcuts.constEnd()) {
        return it.value().isEmpty()
            ? QKeySequence()
            : QKeySequence::fromString(it.value(), QKeySequence::PortableText);
    }
    if (const auto* def = findShortcutDefinition(id)) {
        return def->defaultSequence.isEmpty()
            ? QKeySequence()
            : QKeySequence::fromString(def->defaultSequence, QKeySequence::PortableText);
    }
    return QKeySequence();
}

QKeySequence AppSettings::resolvedShortcut(const QString& id) const {
    return resolvedShortcut(m_data, id);
}

bool AppSettings::matchesKeyEvent(const QKeySequence& seq, int key, Qt::KeyboardModifiers mods) {
    if (seq.isEmpty() || key == 0) return false;
    if (key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt ||
        key == Qt::Key_Meta || key == Qt::Key_AltGr) {
        return false;
    }
    const Qt::KeyboardModifiers cleanMods =
        mods & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    const QKeyCombination target = seq[0];
    if (target.key() == key && target.keyboardModifiers() == cleanMods) {
        return true;
    }
    // Some keyboard layouts require Shift to emit bracket keys '[' or ']'
    if ((key == Qt::Key_BracketLeft || key == Qt::Key_BracketRight) &&
        target.key() == key && target.keyboardModifiers() == Qt::NoModifier &&
        (cleanMods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) == Qt::NoModifier) {
        return true;
    }
    return false;
}

bool AppSettings::matchesShortcutId(const QString& id, int key, Qt::KeyboardModifiers mods) const {
    return matchesKeyEvent(resolvedShortcut(id), key, mods);
}

bool AppSettingsData::operator==(const AppSettingsData& other) const {
    return displayUnit == other.displayUnit &&
           decimalPrecision == other.decimalPrecision &&
           defaultImportUnit == other.defaultImportUnit &&
           maxRecentFiles == other.maxRecentFiles &&
           enableLegacyArtAssistant == other.enableLegacyArtAssistant &&
           doubleClickOpensShapeEditor == other.doubleClickOpensShapeEditor &&
           languageCode == other.languageCode &&
           snapTolerancePx == other.snapTolerancePx &&
           snapEndpoints == other.snapEndpoints &&
           snapMidpoints == other.snapMidpoints &&
           snapCenters == other.snapCenters &&
           snapGuidelines == other.snapGuidelines &&
           nudgeMode == other.nudgeMode &&
           std::abs(nudgeStepMm - other.nudgeStepMm) < 1e-9 &&
           std::abs(nudgeFineStepMm - other.nudgeFineStepMm) < 1e-9 &&
           std::abs(nudgeCoarseStepMm - other.nudgeCoarseStepMm) < 1e-9 &&
           gridSpacingMode == other.gridSpacingMode &&
           autoSaveIntervalMinutes == other.autoSaveIntervalMinutes &&
           maxVectorUndoSteps == other.maxVectorUndoSteps &&
           maxReliefUndoSteps == other.maxReliefUndoSteps &&
           default3DMaterial == other.default3DMaterial &&
           defaultSimQuality == other.defaultSimQuality &&
           defaultSculptDisplay == other.defaultSculptDisplay &&
           cpuThreads == other.cpuThreads &&
           std::abs(defaultSafeZMm - other.defaultSafeZMm) < 1e-9 &&
           std::abs(defaultHomeZMm - other.defaultHomeZMm) < 1e-9 &&
           defaultPostProcessor == other.defaultPostProcessor &&
           gcodeFolderMode == other.gcodeFolderMode &&
           defaultGCodeDir == other.defaultGCodeDir &&
           std::abs(defaultRapidRateMmMin - other.defaultRapidRateMmMin) < 1e-6 &&
           gcodeSafetyMode == other.gcodeSafetyMode &&
           useMachineAccelerationLimits == other.useMachineAccelerationLimits &&
           std::abs(accelXMmS2 - other.accelXMmS2) < 1e-6 &&
           std::abs(accelYMmS2 - other.accelYMmS2) < 1e-6 &&
           std::abs(accelZMmS2 - other.accelZMmS2) < 1e-6 &&
           gcodeSeparateFiles == other.gcodeSeparateFiles &&
           gcodeAppendDetails == other.gcodeAppendDetails &&
           gcodeAddHomeMove == other.gcodeAddHomeMove &&
           gcodeMistCoolant == other.gcodeMistCoolant &&
           gcodeFloodCoolant == other.gcodeFloodCoolant &&
           gcodeSpindleDwell == other.gcodeSpindleDwell &&
           std::abs(gcodeSpindleDwellSeconds - other.gcodeSpindleDwellSeconds) < 1e-6 &&
           gcodeToolChangePause == other.gcodeToolChangePause &&
           gcodeConstantVelocity == other.gcodeConstantVelocity &&
           customShortcuts == other.customShortcuts;
}

AppSettings& AppSettings::instance() {
    static AppSettings inst;
    return inst;
}

AppSettings::AppSettings(QObject* parent)
    : QObject(parent) {
    load();
}

AppSettingsData AppSettings::sanitized(const AppSettingsData& raw) {
    AppSettingsData d = raw;
    d.decimalPrecision = decimalsForUnit(d.displayUnit);
    d.maxRecentFiles = std::clamp(d.maxRecentFiles, 5, 15);
    if (d.languageCode.trimmed().isEmpty()) {
        d.languageCode = QStringLiteral("en_US");
    }
    d.snapTolerancePx = std::clamp(d.snapTolerancePx, 6, 16);
    d.nudgeStepMm = std::clamp(d.nudgeStepMm, 0.001, 1000.0);
    d.nudgeFineStepMm = std::clamp(d.nudgeFineStepMm, 0.001, 1000.0);
    d.nudgeCoarseStepMm = std::clamp(d.nudgeCoarseStepMm, 0.01, 5000.0);
    d.autoSaveIntervalMinutes = clampAllowedAutosave(d.autoSaveIntervalMinutes);
    d.maxVectorUndoSteps = std::clamp(d.maxVectorUndoSteps, 20, 100);
    d.maxReliefUndoSteps = std::clamp(d.maxReliefUndoSteps, 10, 100);
    d.default3DMaterial = std::clamp(d.default3DMaterial, 0, 4);
    d.defaultSimQuality = std::clamp(d.defaultSimQuality, 0, 2);
    d.defaultSculptDisplay = clampAllowedSculptDisplay(d.defaultSculptDisplay);
    d.cpuThreads = std::clamp(d.cpuThreads, 0, 128);
    d.defaultSafeZMm = std::clamp(d.defaultSafeZMm, 0.5, 500.0);
    d.defaultHomeZMm = std::clamp(d.defaultHomeZMm, 0.5, 500.0);
    d.defaultRapidRateMmMin = std::clamp(d.defaultRapidRateMmMin, 100.0, 100000.0);
    d.accelXMmS2 = std::clamp(d.accelXMmS2, 10.0, 50000.0);
    d.accelYMmS2 = std::clamp(d.accelYMmS2, 10.0, 50000.0);
    d.accelZMmS2 = std::clamp(d.accelZMmS2, 10.0, 50000.0);
    d.gcodeSpindleDwellSeconds = std::clamp(d.gcodeSpindleDwellSeconds, 0.1, 60.0);

    QMap<QString, QString> cleanShortcuts;
    for (auto it = raw.customShortcuts.constBegin(); it != raw.customShortcuts.constEnd(); ++it) {
        const ShortcutDefinition* def = findShortcutDefinition(it.key());
        if (!def) continue;
        const QString normalized = normalizeShortcutString(it.value());
        const QString defNorm = normalizeShortcutString(def->defaultSequence);
        if (normalized != defNorm) {
            cleanShortcuts.insert(it.key(), normalized);
        }
    }
    d.customShortcuts = std::move(cleanShortcuts);
    return d;
}

void AppSettings::setData(const AppSettingsData& data, bool persist) {
    m_data = sanitized(data);
    if (persist) {
        save();
    }
    emit settingsChanged();
}

void AppSettings::resetToDefaults(bool persist) {
    m_data = AppSettingsData{};
    if (persist) {
        save();
    }
    emit settingsChanged();
}

QSettings AppSettings::createSettings() {
    return QSettings(QStringLiteral("DegMill"), QStringLiteral("DegMill"));
}

void AppSettings::load() {
    QSettings settings = createSettings();
    loadFrom(settings);
}

void AppSettings::save() const {
    QSettings settings = createSettings();
    saveTo(settings);
}

void AppSettings::loadFrom(QSettings& settings) {
    AppSettingsData d;
    const QString unitStr = settings.value(QStringLiteral("prefs/displayUnit"), QStringLiteral("mm")).toString();
    d.displayUnit = (unitStr == QStringLiteral("in")) ? Unit::Inches : Unit::Millimeters;
    d.decimalPrecision = settings.value(QStringLiteral("prefs/decimalPrecision"), 3).toInt();

    const QString impStr = settings.value(QStringLiteral("prefs/defaultImportUnit"), QStringLiteral("mm")).toString();
    d.defaultImportUnit = (impStr == QStringLiteral("in")) ? Unit::Inches : Unit::Millimeters;
    d.maxRecentFiles = settings.value(QStringLiteral("prefs/maxRecentFiles"), 10).toInt();
    d.enableLegacyArtAssistant = settings.value(QStringLiteral("legacyArt/showImportAssistant"), true).toBool();
    d.doubleClickOpensShapeEditor = settings.value(QStringLiteral("ui/doubleClickOpensShapeEditor"), true).toBool();
    d.languageCode = settings.value(QStringLiteral("prefs/languageCode"), QStringLiteral("en_US")).toString();

    d.snapTolerancePx = settings.value(QStringLiteral("prefs/snapTolerancePx"), 10).toInt();
    d.snapEndpoints = settings.value(QStringLiteral("prefs/snapEndpoints"), true).toBool();
    d.snapMidpoints = settings.value(QStringLiteral("prefs/snapMidpoints"), true).toBool();
    d.snapCenters = settings.value(QStringLiteral("prefs/snapCenters"), true).toBool();
    d.snapGuidelines = settings.value(QStringLiteral("prefs/snapGuidelines"), true).toBool();

    const int nudgeModeInt = settings.value(QStringLiteral("prefs/nudgeMode"), 0).toInt();
    d.nudgeMode = (nudgeModeInt == 1) ? NudgeMode::ZoomRelative : NudgeMode::FixedMm;
    d.nudgeStepMm = settings.value(QStringLiteral("prefs/nudgeStepMm"), 1.0).toDouble();
    d.nudgeFineStepMm = settings.value(QStringLiteral("prefs/nudgeFineStepMm"), 0.1).toDouble();
    d.nudgeCoarseStepMm = settings.value(QStringLiteral("prefs/nudgeCoarseStepMm"), 10.0).toDouble();

    const int gridInt = settings.value(QStringLiteral("prefs/gridSpacingMode"), 0).toInt();
    d.gridSpacingMode = static_cast<GridSpacingMode>(std::clamp(gridInt, 0, 3));

    d.autoSaveIntervalMinutes = settings.value(QStringLiteral("prefs/autoSaveIntervalMinutes"), 5).toInt();
    d.maxVectorUndoSteps = settings.value(QStringLiteral("prefs/maxVectorUndoSteps"), 50).toInt();
    d.maxReliefUndoSteps = settings.value(QStringLiteral("prefs/maxReliefUndoSteps"), 20).toInt();

    d.default3DMaterial = settings.value(QStringLiteral("prefs/default3DMaterial"), 3).toInt();
    d.defaultSimQuality = settings.value(QStringLiteral("prefs/defaultSimQuality"), 1).toInt();
    d.defaultSculptDisplay = settings.value(QStringLiteral("prefs/defaultSculptDisplay"), 0).toInt();
    d.cpuThreads = settings.value(QStringLiteral("prefs/cpuThreads"), 0).toInt();

    d.defaultSafeZMm = settings.value(QStringLiteral("prefs/defaultSafeZMm"), 5.0).toDouble();
    d.defaultHomeZMm = settings.value(QStringLiteral("prefs/defaultHomeZMm"), 10.0).toDouble();
    d.defaultPostProcessor = settings.value(QStringLiteral("prefs/defaultPostProcessor"), QString()).toString();
    const int fmInt = settings.value(QStringLiteral("prefs/gcodeFolderMode"), 0).toInt();
    d.gcodeFolderMode = (fmInt == 1) ? GCodeFolderMode::AlwaysUseDefault : GCodeFolderMode::RememberLastUsed;
    d.defaultGCodeDir = settings.value(QStringLiteral("prefs/defaultGCodeDir"), QString()).toString();
    d.defaultRapidRateMmMin = settings.value(
        QStringLiteral("prefs/defaultRapidRateMmMin"),
        settings.value(QStringLiteral("ToolpathSummary/RapidRate"), 10000.0)).toDouble();
    const int safetyInt = settings.value(QStringLiteral("prefs/gcodeSafetyMode"), 1).toInt();
    d.gcodeSafetyMode = static_cast<GCodeSafetyMode>(std::clamp(safetyInt, 0, 2));
    d.useMachineAccelerationLimits = settings.value(QStringLiteral("prefs/useMachineAccelerationLimits"), false).toBool();
    d.accelXMmS2 = settings.value(QStringLiteral("prefs/accelXMmS2"), 500.0).toDouble();
    d.accelYMmS2 = settings.value(QStringLiteral("prefs/accelYMmS2"), 500.0).toDouble();
    d.accelZMmS2 = settings.value(QStringLiteral("prefs/accelZMmS2"), 250.0).toDouble();

    d.gcodeSeparateFiles = settings.value(
        QStringLiteral("prefs/gcodeSeparateFiles"),
        settings.value(QStringLiteral("ToolpathSave/SeparateFiles"), false)).toBool();
    d.gcodeAppendDetails = settings.value(
        QStringLiteral("prefs/gcodeAppendDetails"),
        settings.value(QStringLiteral("ToolpathSave/AppendDetails"), false)).toBool();
    d.gcodeAddHomeMove = settings.value(
        QStringLiteral("prefs/gcodeAddHomeMove"),
        settings.value(QStringLiteral("ToolpathSave/AddHomeMove"), true)).toBool();
    d.gcodeMistCoolant = settings.value(
        QStringLiteral("prefs/gcodeMistCoolant"),
        settings.value(QStringLiteral("ToolpathSave/MistCoolant"), false)).toBool();
    d.gcodeFloodCoolant = settings.value(
        QStringLiteral("prefs/gcodeFloodCoolant"),
        settings.value(QStringLiteral("ToolpathSave/FloodCoolant"), false)).toBool();
    d.gcodeSpindleDwell = settings.value(
        QStringLiteral("prefs/gcodeSpindleDwell"),
        settings.value(QStringLiteral("ToolpathSave/SpindleDwell"), false)).toBool();
    d.gcodeSpindleDwellSeconds = settings.value(
        QStringLiteral("prefs/gcodeSpindleDwellSeconds"),
        settings.value(QStringLiteral("ToolpathSave/DwellSeconds"), 5.0)).toDouble();
    d.gcodeToolChangePause = settings.value(
        QStringLiteral("prefs/gcodeToolChangePause"),
        settings.value(QStringLiteral("ToolpathSave/ToolChangePause"), false)).toBool();
    d.gcodeConstantVelocity = settings.value(
        QStringLiteral("prefs/gcodeConstantVelocity"),
        settings.value(QStringLiteral("ToolpathSave/ConstantVelocity"), false)).toBool();

    settings.beginGroup(QStringLiteral("prefs/shortcuts"));
    const QStringList keys = settings.childKeys();
    for (const QString& key : keys) {
        d.customShortcuts.insert(key, settings.value(key).toString());
    }
    settings.endGroup();

    m_data = sanitized(d);
}

void AppSettings::saveTo(QSettings& settings) const {
    const AppSettingsData d = sanitized(m_data);
    settings.setValue(QStringLiteral("prefs/displayUnit"),
                      (d.displayUnit == Unit::Inches) ? QStringLiteral("in") : QStringLiteral("mm"));
    settings.setValue(QStringLiteral("prefs/decimalPrecision"), d.decimalPrecision);
    settings.setValue(QStringLiteral("prefs/defaultImportUnit"),
                      (d.defaultImportUnit == Unit::Inches) ? QStringLiteral("in") : QStringLiteral("mm"));
    settings.setValue(QStringLiteral("prefs/maxRecentFiles"), d.maxRecentFiles);
    settings.setValue(QStringLiteral("legacyArt/showImportAssistant"), d.enableLegacyArtAssistant);
    settings.setValue(QStringLiteral("ui/doubleClickOpensShapeEditor"), d.doubleClickOpensShapeEditor);
    settings.setValue(QStringLiteral("prefs/languageCode"), d.languageCode);

    settings.setValue(QStringLiteral("prefs/snapTolerancePx"), d.snapTolerancePx);
    settings.setValue(QStringLiteral("prefs/snapEndpoints"), d.snapEndpoints);
    settings.setValue(QStringLiteral("prefs/snapMidpoints"), d.snapMidpoints);
    settings.setValue(QStringLiteral("prefs/snapCenters"), d.snapCenters);
    settings.setValue(QStringLiteral("prefs/snapGuidelines"), d.snapGuidelines);
    settings.setValue(QStringLiteral("prefs/nudgeMode"), static_cast<int>(d.nudgeMode));
    settings.setValue(QStringLiteral("prefs/nudgeStepMm"), d.nudgeStepMm);
    settings.setValue(QStringLiteral("prefs/nudgeFineStepMm"), d.nudgeFineStepMm);
    settings.setValue(QStringLiteral("prefs/nudgeCoarseStepMm"), d.nudgeCoarseStepMm);
    settings.setValue(QStringLiteral("prefs/gridSpacingMode"), static_cast<int>(d.gridSpacingMode));

    settings.setValue(QStringLiteral("prefs/autoSaveIntervalMinutes"), d.autoSaveIntervalMinutes);
    settings.setValue(QStringLiteral("prefs/maxVectorUndoSteps"), d.maxVectorUndoSteps);
    settings.setValue(QStringLiteral("prefs/maxReliefUndoSteps"), d.maxReliefUndoSteps);

    settings.setValue(QStringLiteral("prefs/default3DMaterial"), d.default3DMaterial);
    settings.setValue(QStringLiteral("prefs/defaultSimQuality"), d.defaultSimQuality);
    settings.setValue(QStringLiteral("prefs/defaultSculptDisplay"), d.defaultSculptDisplay);
    settings.setValue(QStringLiteral("prefs/cpuThreads"), d.cpuThreads);

    settings.setValue(QStringLiteral("prefs/defaultSafeZMm"), d.defaultSafeZMm);
    settings.setValue(QStringLiteral("prefs/defaultHomeZMm"), d.defaultHomeZMm);
    settings.setValue(QStringLiteral("prefs/defaultPostProcessor"), d.defaultPostProcessor);
    settings.setValue(QStringLiteral("prefs/gcodeFolderMode"), static_cast<int>(d.gcodeFolderMode));
    settings.setValue(QStringLiteral("prefs/defaultGCodeDir"), d.defaultGCodeDir);
    settings.setValue(QStringLiteral("prefs/defaultRapidRateMmMin"), d.defaultRapidRateMmMin);
    settings.setValue(QStringLiteral("ToolpathSummary/RapidRate"), d.defaultRapidRateMmMin);
    settings.setValue(QStringLiteral("prefs/gcodeSafetyMode"), static_cast<int>(d.gcodeSafetyMode));
    settings.setValue(QStringLiteral("prefs/useMachineAccelerationLimits"), d.useMachineAccelerationLimits);
    settings.setValue(QStringLiteral("prefs/accelXMmS2"), d.accelXMmS2);
    settings.setValue(QStringLiteral("prefs/accelYMmS2"), d.accelYMmS2);
    settings.setValue(QStringLiteral("prefs/accelZMmS2"), d.accelZMmS2);

    settings.setValue(QStringLiteral("prefs/gcodeSeparateFiles"), d.gcodeSeparateFiles);
    settings.setValue(QStringLiteral("prefs/gcodeAppendDetails"), d.gcodeAppendDetails);
    settings.setValue(QStringLiteral("prefs/gcodeAddHomeMove"), d.gcodeAddHomeMove);
    settings.setValue(QStringLiteral("prefs/gcodeMistCoolant"), d.gcodeMistCoolant);
    settings.setValue(QStringLiteral("prefs/gcodeFloodCoolant"), d.gcodeFloodCoolant);
    settings.setValue(QStringLiteral("prefs/gcodeSpindleDwell"), d.gcodeSpindleDwell);
    settings.setValue(QStringLiteral("prefs/gcodeSpindleDwellSeconds"), d.gcodeSpindleDwellSeconds);
    settings.setValue(QStringLiteral("prefs/gcodeToolChangePause"), d.gcodeToolChangePause);
    settings.setValue(QStringLiteral("prefs/gcodeConstantVelocity"), d.gcodeConstantVelocity);

    settings.beginGroup(QStringLiteral("prefs/shortcuts"));
    settings.remove(QString());
    for (auto it = d.customShortcuts.constBegin(); it != d.customShortcuts.constEnd(); ++it) {
        settings.setValue(it.key(), it.value());
    }
    settings.endGroup();

    settings.sync();
}

QJsonObject AppSettings::toJson() const {
    return dataToJson(m_data);
}

QJsonObject AppSettings::dataToJson(const AppSettingsData& data) {
    const AppSettingsData d = sanitized(data);
    QJsonObject root;
    root[QStringLiteral("schema")] = QStringLiteral("degmill.preferences.v1");

    QJsonObject gen;
    gen[QStringLiteral("displayUnit")] = (d.displayUnit == Unit::Inches) ? QStringLiteral("in") : QStringLiteral("mm");
    gen[QStringLiteral("decimalPrecision")] = d.decimalPrecision;
    gen[QStringLiteral("defaultImportUnit")] = (d.defaultImportUnit == Unit::Inches) ? QStringLiteral("in") : QStringLiteral("mm");
    gen[QStringLiteral("maxRecentFiles")] = d.maxRecentFiles;
    gen[QStringLiteral("enableLegacyArtAssistant")] = d.enableLegacyArtAssistant;
    gen[QStringLiteral("doubleClickOpensShapeEditor")] = d.doubleClickOpensShapeEditor;
    gen[QStringLiteral("languageCode")] = d.languageCode;
    root[QStringLiteral("general")] = gen;

    QJsonObject c2d;
    c2d[QStringLiteral("snapTolerancePx")] = d.snapTolerancePx;
    c2d[QStringLiteral("snapEndpoints")] = d.snapEndpoints;
    c2d[QStringLiteral("snapMidpoints")] = d.snapMidpoints;
    c2d[QStringLiteral("snapCenters")] = d.snapCenters;
    c2d[QStringLiteral("snapGuidelines")] = d.snapGuidelines;
    c2d[QStringLiteral("nudgeMode")] = static_cast<int>(d.nudgeMode);
    c2d[QStringLiteral("nudgeStepMm")] = d.nudgeStepMm;
    c2d[QStringLiteral("nudgeFineStepMm")] = d.nudgeFineStepMm;
    c2d[QStringLiteral("nudgeCoarseStepMm")] = d.nudgeCoarseStepMm;
    c2d[QStringLiteral("gridSpacingMode")] = static_cast<int>(d.gridSpacingMode);
    root[QStringLiteral("canvas2d")] = c2d;

    QJsonObject bkp;
    bkp[QStringLiteral("autoSaveIntervalMinutes")] = d.autoSaveIntervalMinutes;
    bkp[QStringLiteral("maxVectorUndoSteps")] = d.maxVectorUndoSteps;
    bkp[QStringLiteral("maxReliefUndoSteps")] = d.maxReliefUndoSteps;
    root[QStringLiteral("backup")] = bkp;

    QJsonObject v3d;
    v3d[QStringLiteral("default3DMaterial")] = d.default3DMaterial;
    v3d[QStringLiteral("defaultSimQuality")] = d.defaultSimQuality;
    v3d[QStringLiteral("defaultSculptDisplay")] = d.defaultSculptDisplay;
    v3d[QStringLiteral("cpuThreads")] = d.cpuThreads;
    root[QStringLiteral("view3d")] = v3d;

    QJsonObject cam;
    cam[QStringLiteral("defaultSafeZMm")] = d.defaultSafeZMm;
    cam[QStringLiteral("defaultHomeZMm")] = d.defaultHomeZMm;
    cam[QStringLiteral("defaultPostProcessor")] = d.defaultPostProcessor;
    cam[QStringLiteral("gcodeFolderMode")] = static_cast<int>(d.gcodeFolderMode);
    cam[QStringLiteral("defaultGCodeDir")] = d.defaultGCodeDir;
    cam[QStringLiteral("defaultRapidRateMmMin")] = d.defaultRapidRateMmMin;
    cam[QStringLiteral("gcodeSafetyMode")] = static_cast<int>(d.gcodeSafetyMode);
    cam[QStringLiteral("useMachineAccelerationLimits")] = d.useMachineAccelerationLimits;
    cam[QStringLiteral("accelXMmS2")] = d.accelXMmS2;
    cam[QStringLiteral("accelYMmS2")] = d.accelYMmS2;
    cam[QStringLiteral("accelZMmS2")] = d.accelZMmS2;
    cam[QStringLiteral("gcodeSeparateFiles")] = d.gcodeSeparateFiles;
    cam[QStringLiteral("gcodeAppendDetails")] = d.gcodeAppendDetails;
    cam[QStringLiteral("gcodeAddHomeMove")] = d.gcodeAddHomeMove;
    cam[QStringLiteral("gcodeMistCoolant")] = d.gcodeMistCoolant;
    cam[QStringLiteral("gcodeFloodCoolant")] = d.gcodeFloodCoolant;
    cam[QStringLiteral("gcodeSpindleDwell")] = d.gcodeSpindleDwell;
    cam[QStringLiteral("gcodeSpindleDwellSeconds")] = d.gcodeSpindleDwellSeconds;
    cam[QStringLiteral("gcodeToolChangePause")] = d.gcodeToolChangePause;
    cam[QStringLiteral("gcodeConstantVelocity")] = d.gcodeConstantVelocity;
    root[QStringLiteral("cam")] = cam;

    QJsonObject scObj;
    for (auto it = d.customShortcuts.constBegin(); it != d.customShortcuts.constEnd(); ++it) {
        scObj[it.key()] = it.value();
    }
    root[QStringLiteral("shortcuts")] = scObj;

    return root;
}

bool AppSettings::fromJson(const QJsonObject& obj, AppSettingsData* outData) const {
    AppSettingsData parsed;
    if (!jsonToData(obj, m_data, parsed)) {
        return false;
    }
    if (outData) {
        *outData = parsed;
    }
    return true;
}

bool AppSettings::jsonToData(const QJsonObject& obj, const AppSettingsData& base, AppSettingsData& outData) {
    const QString schema = obj.value(QStringLiteral("schema")).toString();
    if (schema != QStringLiteral("degmill.preferences.v1")) {
        return false;
    }

    AppSettingsData d = base;
    if (obj.contains(QStringLiteral("general")) && obj[QStringLiteral("general")].isObject()) {
        const QJsonObject gen = obj[QStringLiteral("general")].toObject();
        if (gen.contains(QStringLiteral("displayUnit"))) {
            d.displayUnit = (gen.value(QStringLiteral("displayUnit")).toString() == QStringLiteral("in"))
                ? Unit::Inches : Unit::Millimeters;
        }
        d.decimalPrecision = gen.value(QStringLiteral("decimalPrecision")).toInt(d.decimalPrecision);
        if (gen.contains(QStringLiteral("defaultImportUnit"))) {
            d.defaultImportUnit = (gen.value(QStringLiteral("defaultImportUnit")).toString() == QStringLiteral("in"))
                ? Unit::Inches : Unit::Millimeters;
        }
        d.maxRecentFiles = gen.value(QStringLiteral("maxRecentFiles")).toInt(d.maxRecentFiles);
        d.enableLegacyArtAssistant = gen.value(QStringLiteral("enableLegacyArtAssistant")).toBool(d.enableLegacyArtAssistant);
        d.doubleClickOpensShapeEditor = gen.value(QStringLiteral("doubleClickOpensShapeEditor")).toBool(d.doubleClickOpensShapeEditor);
        d.languageCode = gen.value(QStringLiteral("languageCode")).toString(d.languageCode);
    }

    if (obj.contains(QStringLiteral("canvas2d")) && obj[QStringLiteral("canvas2d")].isObject()) {
        const QJsonObject c2d = obj[QStringLiteral("canvas2d")].toObject();
        d.snapTolerancePx = c2d.value(QStringLiteral("snapTolerancePx")).toInt(d.snapTolerancePx);
        d.snapEndpoints = c2d.value(QStringLiteral("snapEndpoints")).toBool(d.snapEndpoints);
        d.snapMidpoints = c2d.value(QStringLiteral("snapMidpoints")).toBool(d.snapMidpoints);
        d.snapCenters = c2d.value(QStringLiteral("snapCenters")).toBool(d.snapCenters);
        d.snapGuidelines = c2d.value(QStringLiteral("snapGuidelines")).toBool(d.snapGuidelines);
        const int nm = c2d.value(QStringLiteral("nudgeMode")).toInt(static_cast<int>(d.nudgeMode));
        d.nudgeMode = (nm == 1) ? NudgeMode::ZoomRelative : NudgeMode::FixedMm;
        d.nudgeStepMm = c2d.value(QStringLiteral("nudgeStepMm")).toDouble(d.nudgeStepMm);
        d.nudgeFineStepMm = c2d.value(QStringLiteral("nudgeFineStepMm")).toDouble(d.nudgeFineStepMm);
        d.nudgeCoarseStepMm = c2d.value(QStringLiteral("nudgeCoarseStepMm")).toDouble(d.nudgeCoarseStepMm);
        const int gm = c2d.value(QStringLiteral("gridSpacingMode")).toInt(static_cast<int>(d.gridSpacingMode));
        d.gridSpacingMode = static_cast<GridSpacingMode>(std::clamp(gm, 0, 3));
    }

    if (obj.contains(QStringLiteral("backup")) && obj[QStringLiteral("backup")].isObject()) {
        const QJsonObject bkp = obj[QStringLiteral("backup")].toObject();
        d.autoSaveIntervalMinutes = bkp.value(QStringLiteral("autoSaveIntervalMinutes")).toInt(d.autoSaveIntervalMinutes);
        d.maxVectorUndoSteps = bkp.value(QStringLiteral("maxVectorUndoSteps")).toInt(d.maxVectorUndoSteps);
        d.maxReliefUndoSteps = bkp.value(QStringLiteral("maxReliefUndoSteps")).toInt(d.maxReliefUndoSteps);
    }

    if (obj.contains(QStringLiteral("view3d")) && obj[QStringLiteral("view3d")].isObject()) {
        const QJsonObject v3d = obj[QStringLiteral("view3d")].toObject();
        d.default3DMaterial = v3d.value(QStringLiteral("default3DMaterial")).toInt(d.default3DMaterial);
        d.defaultSimQuality = v3d.value(QStringLiteral("defaultSimQuality")).toInt(d.defaultSimQuality);
        d.defaultSculptDisplay = v3d.value(QStringLiteral("defaultSculptDisplay")).toInt(d.defaultSculptDisplay);
        d.cpuThreads = v3d.value(QStringLiteral("cpuThreads")).toInt(d.cpuThreads);
    }

    if (obj.contains(QStringLiteral("cam")) && obj[QStringLiteral("cam")].isObject()) {
        const QJsonObject cam = obj[QStringLiteral("cam")].toObject();
        d.defaultSafeZMm = cam.value(QStringLiteral("defaultSafeZMm")).toDouble(d.defaultSafeZMm);
        d.defaultHomeZMm = cam.value(QStringLiteral("defaultHomeZMm")).toDouble(d.defaultHomeZMm);
        d.defaultPostProcessor = cam.value(QStringLiteral("defaultPostProcessor")).toString(d.defaultPostProcessor);
        const int fm = cam.value(QStringLiteral("gcodeFolderMode")).toInt(static_cast<int>(d.gcodeFolderMode));
        d.gcodeFolderMode = (fm == 1) ? GCodeFolderMode::AlwaysUseDefault : GCodeFolderMode::RememberLastUsed;
        d.defaultGCodeDir = cam.value(QStringLiteral("defaultGCodeDir")).toString(d.defaultGCodeDir);
        d.defaultRapidRateMmMin = cam.value(QStringLiteral("defaultRapidRateMmMin")).toDouble(d.defaultRapidRateMmMin);
        const int sm = cam.value(QStringLiteral("gcodeSafetyMode")).toInt(static_cast<int>(d.gcodeSafetyMode));
        d.gcodeSafetyMode = static_cast<GCodeSafetyMode>(std::clamp(sm, 0, 2));
        d.useMachineAccelerationLimits = cam.value(QStringLiteral("useMachineAccelerationLimits")).toBool(d.useMachineAccelerationLimits);
        d.accelXMmS2 = cam.value(QStringLiteral("accelXMmS2")).toDouble(d.accelXMmS2);
        d.accelYMmS2 = cam.value(QStringLiteral("accelYMmS2")).toDouble(d.accelYMmS2);
        d.accelZMmS2 = cam.value(QStringLiteral("accelZMmS2")).toDouble(d.accelZMmS2);
        d.gcodeSeparateFiles = cam.value(QStringLiteral("gcodeSeparateFiles")).toBool(d.gcodeSeparateFiles);
        d.gcodeAppendDetails = cam.value(QStringLiteral("gcodeAppendDetails")).toBool(d.gcodeAppendDetails);
        d.gcodeAddHomeMove = cam.value(QStringLiteral("gcodeAddHomeMove")).toBool(d.gcodeAddHomeMove);
        d.gcodeMistCoolant = cam.value(QStringLiteral("gcodeMistCoolant")).toBool(d.gcodeMistCoolant);
        d.gcodeFloodCoolant = cam.value(QStringLiteral("gcodeFloodCoolant")).toBool(d.gcodeFloodCoolant);
        d.gcodeSpindleDwell = cam.value(QStringLiteral("gcodeSpindleDwell")).toBool(d.gcodeSpindleDwell);
        d.gcodeSpindleDwellSeconds = cam.value(QStringLiteral("gcodeSpindleDwellSeconds")).toDouble(d.gcodeSpindleDwellSeconds);
        d.gcodeToolChangePause = cam.value(QStringLiteral("gcodeToolChangePause")).toBool(d.gcodeToolChangePause);
        d.gcodeConstantVelocity = cam.value(QStringLiteral("gcodeConstantVelocity")).toBool(d.gcodeConstantVelocity);
    }

    if (obj.contains(QStringLiteral("shortcuts")) && obj[QStringLiteral("shortcuts")].isObject()) {
        const QJsonObject scObj = obj[QStringLiteral("shortcuts")].toObject();
        d.customShortcuts.clear();
        for (auto it = scObj.constBegin(); it != scObj.constEnd(); ++it) {
            if (it.value().isString()) {
                d.customShortcuts.insert(it.key(), it.value().toString());
            }
        }
    }

    outData = sanitized(d);
    return true;
}

bool AppSettings::applyJson(const QJsonObject& obj, bool persist) {
    AppSettingsData parsed;
    if (!fromJson(obj, &parsed)) {
        return false;
    }
    setData(parsed, persist);
    return true;
}

bool AppSettings::exportToJsonFile(const QString& filePath) const {
    return exportDataToJsonFile(m_data, filePath);
}

bool AppSettings::importFromJsonFile(const QString& filePath, bool persist) {
    AppSettingsData parsed;
    if (!importDataFromJsonFile(filePath, m_data, parsed)) {
        return false;
    }
    setData(parsed, persist);
    return true;
}

bool AppSettings::exportDataToJsonFile(const AppSettingsData& data, const QString& filePath) {
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    const QJsonDocument doc(dataToJson(data));
    if (file.write(doc.toJson(QJsonDocument::Indented)) < 0) {
        return false;
    }
    return file.commit();
}

bool AppSettings::importDataFromJsonFile(const QString& filePath, const AppSettingsData& base, AppSettingsData& outData) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }
    return jsonToData(doc.object(), base, outData);
}

double AppSettings::mmToUnit(double mm, Unit unit) noexcept {
    return (unit == Unit::Inches) ? (mm / kMmPerInch) : mm;
}

double AppSettings::unitToMm(double val, Unit unit) noexcept {
    return (unit == Unit::Inches) ? (val * kMmPerInch) : val;
}

QString AppSettings::suffixForUnit(Unit unit) {
    return (unit == Unit::Inches) ? QStringLiteral(" in") : QStringLiteral(" mm");
}

QString AppSettings::rateSuffixForUnit(Unit unit) {
    return (unit == Unit::Inches) ? QStringLiteral(" in/min") : QStringLiteral(" mm/min");
}

QString AppSettings::accelSuffixForUnit(Unit unit) {
    return (unit == Unit::Inches) ? QStringLiteral(" in/s²") : QStringLiteral(" mm/s²");
}

double AppSettings::toDisplay(double mm) const noexcept {
    return mmToUnit(mm, m_data.displayUnit);
}

double AppSettings::fromDisplay(double displayVal) const noexcept {
    return unitToMm(displayVal, m_data.displayUnit);
}

QString AppSettings::unitSuffix() const {
    return suffixForUnit(m_data.displayUnit);
}

QString AppSettings::formatDistance(double mm, int extraDecimals) const {
    const int dec = std::clamp(decimals() + extraDecimals, 0, 6);
    return QString::number(toDisplay(mm), 'f', dec) + unitSuffix();
}

} // namespace degmill::core
