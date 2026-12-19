// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "AssistantDock.hpp"
#include "ResponsiveToolGrid.hpp"
#include "Viewport2D.hpp"
#include <QIcon>
#include <QEvent>

namespace {
class ButtonHoverFilter : public QObject {
public:
    ButtonHoverFilter(std::function<void(bool)> onHover, QObject* parent = nullptr)
        : QObject(parent), m_onHover(std::move(onHover)) {}
protected:
    bool eventFilter(QObject* obj, QEvent* event) override {
        if (event->type() == QEvent::Enter) {
            m_onHover(true);
        } else if (event->type() == QEvent::Leave) {
            m_onHover(false);
        }
        return QObject::eventFilter(obj, event);
    }
private:
    std::function<void(bool)> m_onHover;
};
} // namespace

namespace degmill::ui {

AssistantDock::AssistantDock(QWidget* parent) : QDockWidget(tr("Assistant"), parent) {
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setMinimumWidth(120);
    setupUi();
}

void AssistantDock::setupUi() {
    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);

    auto* container = new QWidget(scrollArea);
    container->setObjectName(QStringLiteral("AssistantDockContainer"));
    m_container = container;
    container->setStyleSheet(QStringLiteral(
        "QGroupBox {"
        "  font-weight: bold;"
        "  font-size: 11px;"
        "  border: 1px solid #38383c;"
        "  border-radius: 6px;"
        "  margin-top: 6px;"
        "  padding-top: 26px;"
        "  padding-left: 6px;"
        "  padding-right: 6px;"
        "  padding-bottom: 8px;"
        "  background-color: #18181b;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: padding;"
        "  subcontrol-position: top left;"
        "  left: 8px;"
        "  top: 8px;"
        "  background-color: transparent;"
        "  border: none;"
        "  border-left: 3px solid #D97724;"
        "  color: #e4e4e7;"
        "  padding-left: 6px;"
        "}"
    ));

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(6);

    mainLayout->addWidget(createFileSection());
    mainLayout->addWidget(createVectorCreationSection());
    mainLayout->addWidget(createVectorEditingSection());
    mainLayout->addWidget(createVectorAlignSection());
    mainLayout->addWidget(createVectorMirrorSection());
    mainLayout->addWidget(createVectorCombineSection());
    mainLayout->addWidget(createVectorCloseJoinSection());
    mainLayout->addWidget(createReliefSection());
    mainLayout->addStretch();

    scrollArea->setWidget(container);
    setWidget(scrollArea);
}

QWidget* AssistantDock::createFileSection() {
    auto* grp = new QGroupBox(tr("File Operations"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/file/doc-new.svg"),  tr("New Model"),    [this]{ emit actionTriggered(AssistantAction::NewModel); });
    grid->addButton(QStringLiteral(":/icons/icons/file/doc-open.svg"), tr("Open Model"),   [this]{ emit actionTriggered(AssistantAction::OpenModel); });
    grid->addButton(QStringLiteral(":/icons/icons/file/doc-save.svg"), tr("Save Model"),   [this]{ emit actionTriggered(AssistantAction::SaveModel); });

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createVectorCreationSection() {
    auto* grp = new QGroupBox(tr("Vector Creation"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    // Lines / Arcs
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-line.svg"),     tr("Create Single Line"),           [this]{ emit actionTriggered(AssistantAction::CreateSingleLine); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-polyline.svg"), tr("Create Polyline"),              [this]{ emit actionTriggered(AssistantAction::CreatePolyline); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-bezier.svg"),   tr("Draw Bézier Curve (Pen Tool)"), [this]{ emit actionTriggered(AssistantAction::CreateBezier); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-arc.svg"),      tr("Create Arc"),                   [this]{ emit actionTriggered(AssistantAction::CreateArc); });

    grid->addSeparator();

    // Geometric Shapes
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-rect.svg"),     tr("Create Rectangle"),             [this]{ emit actionTriggered(AssistantAction::CreateRectangle); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-circle.svg"),   tr("Create Circle"),                [this]{ emit actionTriggered(AssistantAction::CreateCircle); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-ellipse.svg"),  tr("Create Ellipse"),               [this]{ emit actionTriggered(AssistantAction::CreateEllipse); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-polygon.svg"),  tr("Create Polygon"),               [this]{ emit actionTriggered(AssistantAction::CreatePolygon); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-star.svg"),     tr("Create Star"),                  [this]{ emit actionTriggered(AssistantAction::CreateStar); });

    grid->addSeparator();

    // Text & Vectorization
    grid->addButton(QStringLiteral(":/icons/icons/vectors/create-text.svg"),        tr("Create Text Vector"),           [this]{ emit actionTriggered(AssistantAction::CreateText); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-clip.svg"),         tr("Create Boundary from Relief"),  [this]{ emit actionTriggered(AssistantAction::CreateBoundaryFromRelief); });

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createVectorEditingSection() {
    auto* grp = new QGroupBox(tr("Vector Editing"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    // Selection & Node Tools
    grid->addButton(QStringLiteral(":/icons/icons/view/tool-select.svg"),       tr("Select Vector (Esc)"),       [this]{ emit actionTriggered(AssistantAction::SelectTool); });
    grid->addButton(QStringLiteral(":/icons/icons/view/tool-node-edit.svg"),    tr("Node Editing (N)"),          [this]{ emit actionTriggered(AssistantAction::NodeEditingTool); });

    grid->addSeparator();

    // Modifiers
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-offset.svg"),      tr("Offset Vectors"),            [this]{ emit actionTriggered(AssistantAction::OffsetVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-fillet.svg"),      tr("Fillet Vectors"),            [this]{ emit actionTriggered(AssistantAction::FilletVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-smooth.svg"),      tr("Spline Vectors (Smooth)"),  [this]{ emit actionTriggered(AssistantAction::SplineVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-fit-arcs.svg"),    tr("Fit Arcs to Vectors"),      [this]{ emit actionTriggered(AssistantAction::FitArcsVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/copy-block-array.svg"),   tr("Block & Rotate Copy"),       [this]{ emit actionTriggered(AssistantAction::BlockCopy); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/copy-along-curve.svg"),   tr("Paste Along Curve"),     [this]{ emit actionTriggered(AssistantAction::PasteAlongCurve); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/distortion-envelope.svg"), tr("Envelope Distortion"),        [this]{ emit actionTriggered(AssistantAction::EnvelopeDistortion); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/createbridgesbutton.svg"), tr("Create / Edit Bridges (Holding Tabs)"), [this]{ emit actionTriggered(AssistantAction::CreateBridges); });

    grid->addSeparator();

    // Analysis & Heal
    grid->addButton(QStringLiteral(":/icons/icons/vectors/tool-measure.svg"),  tr("Measure Tool"),             [this]{ emit actionTriggered(AssistantAction::MeasureTool); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-doctor.svg"), tr("Vector Doctor"),             [this]{ emit actionTriggered(AssistantAction::VectorDoctor); });

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createVectorAlignSection() {
    auto* grp = new QGroupBox(tr("Vector Alignment"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-left.svg"),              tr("Align Left"),                   [this]{ emit actionTriggered(AssistantAction::AlignLeft); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-center-h.svg"),         tr("Align Horizontal Center"),      [this]{ emit actionTriggered(AssistantAction::AlignCenterH); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-right.svg"),             tr("Align Right"),                  [this]{ emit actionTriggered(AssistantAction::AlignRight); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-top.svg"),               tr("Align Top"),                    [this]{ emit actionTriggered(AssistantAction::AlignTop); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-center-v.svg"),         tr("Align Vertical Center"),        [this]{ emit actionTriggered(AssistantAction::AlignCenterV); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-bottom.svg"),           tr("Align Bottom"),                 [this]{ emit actionTriggered(AssistantAction::AlignBottom); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-center-both.svg"),      tr("Align Center (Mutual / Combined)"),            [this]{ emit actionTriggered(AssistantAction::AlignCenter); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-to-anchor.svg"),        tr("Align to Center of Last Selected Vector (Anchor)"), [this]{ emit actionTriggered(AssistantAction::AlignCenterToLast); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/align-center-stock.svg"),     tr("Center in Model (F9)"),                         [this]{ emit actionTriggered(AssistantAction::AlignCenterModel); });

    grid->addSeparator();
    grid->addButton(QStringLiteral(":/icons/icons/vectors/nesting-vectors.svg"),        tr("Nest Vectors (Nesting)"),                      [this]{ emit actionTriggered(AssistantAction::Nesting); });

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createVectorMirrorSection() {
    auto* grp = new QGroupBox(tr("Vector Mirror"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    // Mirror Tool Settings panel opener
    grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-settings.svg"),        tr("Mirror Tool Settings..."),    [this]{ emit actionTriggered(AssistantAction::MirrorVectors); });

    grid->addSeparator();

    // Vertical reflection
    auto* btnTop = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-top.svg"),             tr("Mirror Over Top"),            [this]{ emit actionTriggered(AssistantAction::MirrorTop); });
    btnTop->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::Top, true); }, btnTop));

    auto* btnCenterV = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-center-v.svg"),        tr("Mirror Over Center (V)"),     [this]{ emit actionTriggered(AssistantAction::MirrorCenterV); });
    btnCenterV->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::CenterV, true); }, btnCenterV));

    auto* btnBottom = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-bottom.svg"),          tr("Mirror Over Bottom"),         [this]{ emit actionTriggered(AssistantAction::MirrorBottom); });
    btnBottom->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::Bottom, true); }, btnBottom));

    grid->addSeparator();

    // Horizontal reflection
    auto* btnLeft = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-left.svg"),            tr("Mirror Over Left"),           [this]{ emit actionTriggered(AssistantAction::MirrorLeft); });
    btnLeft->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::Left, true); }, btnLeft));

    auto* btnCenterH = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-center-h.svg"),        tr("Mirror Over Center (H)"),     [this]{ emit actionTriggered(AssistantAction::MirrorCenterH); });
    btnCenterH->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::CenterH, true); }, btnCenterH));

    auto* btnRight = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-right.svg"),           tr("Mirror Over Right"),          [this]{ emit actionTriggered(AssistantAction::MirrorRight); });
    btnRight->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::Right, true); }, btnRight));

    grid->addSeparator();

    // Across Model
    auto* btnModelH = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-model-h.svg"),        tr("Mirror Across Model (H)"),    [this]{ emit actionTriggered(AssistantAction::MirrorModelH); });
    btnModelH->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::ModelCenterH, true); }, btnModelH));

    auto* btnModelV = grid->addButton(QStringLiteral(":/icons/icons/vectors/mirror-model-v.svg"),        tr("Mirror Across Model (V)"),    [this]{ emit actionTriggered(AssistantAction::MirrorModelV); });
    btnModelV->installEventFilter(new ButtonHoverFilter([this](bool h){ emit mirrorPreviewRequested(h, MirrorMode::ModelCenterV, true); }, btnModelV));

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createVectorCombineSection() {
    auto* grp = new QGroupBox(tr("Vector Combine"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    auto* btnWeld = grid->addButton(QStringLiteral(":/icons/icons/vectors/boolean-weld.svg"),       tr("Weld (Union)"),                 [this]{ emit actionTriggered(AssistantAction::WeldVectors); });
    btnWeld->installEventFilter(new ButtonHoverFilter([this](bool h){ emit booleanPreviewRequested(h, geometry::BooleanOp::Union); }, btnWeld));

    auto* btnSubtract = grid->addButton(QStringLiteral(":/icons/icons/vectors/boolean-subtract.svg"),   tr("Subtract (Difference)"),        [this]{ emit actionTriggered(AssistantAction::SubtractVectors); });
    btnSubtract->installEventFilter(new ButtonHoverFilter([this](bool h){ emit booleanPreviewRequested(h, geometry::BooleanOp::Difference); }, btnSubtract));

    auto* btnIntersect = grid->addButton(QStringLiteral(":/icons/icons/vectors/boolean-intersect.svg"),  tr("Intersect"),                    [this]{ emit actionTriggered(AssistantAction::IntersectVectors); });
    btnIntersect->installEventFilter(new ButtonHoverFilter([this](bool h){ emit booleanPreviewRequested(h, geometry::BooleanOp::Intersection); }, btnIntersect));

    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-explode.svg"),     tr("Explode Vector Spans"),        [this]{ emit actionTriggered(AssistantAction::ExplodeVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-trim.svg"),        tr("Trim Vectors (Scissors)"),      [this]{ emit actionTriggered(AssistantAction::TrimVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-slice.svg"),       tr("Slice Vectors (Cut by Line)"),  [this]{ emit actionTriggered(AssistantAction::SliceVectors); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/vector-clip.svg"),        tr("Clip to Boundary"),             [this]{ emit actionTriggered(AssistantAction::ClipBoundary); });

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createVectorCloseJoinSection() {
    auto* grp = new QGroupBox(tr("Close & Join Vectors"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    // Close Vectors
    auto* btnCloseSmooth = grid->addButton(QStringLiteral(":/icons/icons/vectors/close-smooth.svg"),       tr("Close with Smooth Curve"),      [this]{ emit actionTriggered(AssistantAction::CloseWithSmooth); });
    btnCloseSmooth->installEventFilter(new ButtonHoverFilter([this](bool h){ emit closePreviewRequested(h, 0); }, btnCloseSmooth));

    auto* btnCloseLine = grid->addButton(QStringLiteral(":/icons/icons/vectors/close-line.svg"),         tr("Close with Line"),              [this]{ emit actionTriggered(AssistantAction::CloseWithLine); });
    btnCloseLine->installEventFilter(new ButtonHoverFilter([this](bool h){ emit closePreviewRequested(h, 1); }, btnCloseLine));

    auto* btnCloseMove = grid->addButton(QStringLiteral(":/icons/icons/vectors/close-move-end.svg"),     tr("Close by Moving End Point"),    [this]{ emit actionTriggered(AssistantAction::CloseMoveEndpoint); });
    btnCloseMove->installEventFilter(new ButtonHoverFilter([this](bool h){ emit closePreviewRequested(h, 2); }, btnCloseMove));

    grid->addSeparator();

    // Join Vectors
    auto* btnJoinSmooth = grid->addButton(QStringLiteral(":/icons/icons/vectors/join-smooth.svg"),        tr("Join with Smooth Curve"),       [this]{ emit actionTriggered(AssistantAction::JoinWithSmooth); });
    btnJoinSmooth->installEventFilter(new ButtonHoverFilter([this](bool h){ emit joinPreviewRequested(h, 0); }, btnJoinSmooth));

    auto* btnJoinLine = grid->addButton(QStringLiteral(":/icons/icons/vectors/join-line.svg"),          tr("Join with Line"),               [this]{ emit actionTriggered(AssistantAction::JoinWithLine); });
    btnJoinLine->installEventFilter(new ButtonHoverFilter([this](bool h){ emit joinPreviewRequested(h, 1); }, btnJoinLine));

    auto* btnJoinMove = grid->addButton(QStringLiteral(":/icons/icons/vectors/join-move-ends.svg"),     tr("Join by Moving End Points"),    [this]{ emit actionTriggered(AssistantAction::JoinMoveEndpoints); });
    btnJoinMove->installEventFilter(new ButtonHoverFilter([this](bool h){ emit joinPreviewRequested(h, 2); }, btnJoinMove));

    auto* btnJoinCoinc = grid->addButton(QStringLiteral(":/icons/icons/vectors/join-coincident.svg"),    tr("Join with Coincident Nodes"),   [this]{ emit actionTriggered(AssistantAction::JoinCoincident); });
    btnJoinCoinc->installEventFilter(new ButtonHoverFilter([this](bool h){ emit joinPreviewRequested(h, 3); }, btnJoinCoinc));

    layout->addWidget(grid);
    return grp;
}

QWidget* AssistantDock::createReliefSection() {
    auto* grp = new QGroupBox(tr("Relief 3D Tools"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefSmooth.svg"),       tr("Smooth Relief"),     [this]{ emit actionTriggered(AssistantAction::SmoothRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefBlock.svg"),        tr("Shape Editor"),      [this]{ emit actionTriggered(AssistantAction::ShapeEditor); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefExtrude.svg"),      tr("Extrude Relief"),    [this]{ emit actionTriggered(AssistantAction::ExtrudeRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefTwoRailSweep.svg"), tr("Two-Rail Sweep"),    [this]{ emit actionTriggered(AssistantAction::TwoRailSweep); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefSpinTurn.svg"),   tr("Spin / Turn"),       [this]{ emit actionTriggered(AssistantAction::SpinTurn); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefWeave.svg"),      tr("Weave Relief"),      [this]{ emit actionTriggered(AssistantAction::WeaveRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefTexture.svg"),    tr("Texture Relief"),    [this]{ emit actionTriggered(AssistantAction::TextureRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefOffset.svg"),     tr("Offset Relief"),     [this]{ emit actionTriggered(AssistantAction::OffsetRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefEmboss.svg"),     tr("Emboss Relief"),     [this]{ emit actionTriggered(AssistantAction::EmbossRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefScaleZ.svg"),     tr("Scale Relief"),      [this]{ emit actionTriggered(AssistantAction::ScaleRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefZeroInside.svg"), tr("Zero by Vector(s)"), [this]{ emit actionTriggered(AssistantAction::ZeroRelief); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/sculpt_deposit.svg"),   tr("Sculpting"),         [this]{ emit actionTriggered(AssistantAction::SculptingBrush); });

    layout->addWidget(grid);
    return grp;
}

void AssistantDock::updateModelInfo(const core::StockMaterial& /*stock*/) {
    // Model Information group removed in Phase 10 per UX ergonomics
}

void AssistantDock::updateTheme(bool isLight) {
    if (!m_container) return;
    if (isLight) {
        m_container->setStyleSheet(QStringLiteral(
            "#AssistantDockContainer { background-color: #FFFFFF; }"
            "QGroupBox {"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 6px;"
            "  margin-top: 6px;"
            "  padding-top: 26px;"
            "  padding-left: 6px;"
            "  padding-right: 6px;"
            "  padding-bottom: 8px;"
            "  background-color: #FAFAFA;"
            "}"
            "QGroupBox::title {"
            "  subcontrol-origin: padding;"
            "  subcontrol-position: top left;"
            "  left: 8px;"
            "  top: 8px;"
            "  background-color: transparent;"
            "  border: none;"
            "  border-left: 3px solid #D97724;"
            "  color: #18181B;"
            "  padding-left: 6px;"
            "}"
        ));
    } else {
        m_container->setStyleSheet(QStringLiteral(
            "#AssistantDockContainer { background-color: #18181B; }"
            "QGroupBox {"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "  border: 1px solid #38383c;"
            "  border-radius: 6px;"
            "  margin-top: 6px;"
            "  padding-top: 26px;"
            "  padding-left: 6px;"
            "  padding-right: 6px;"
            "  padding-bottom: 8px;"
            "  background-color: #18181b;"
            "}"
            "QGroupBox::title {"
            "  subcontrol-origin: padding;"
            "  subcontrol-position: top left;"
            "  left: 8px;"
            "  top: 8px;"
            "  background-color: transparent;"
            "  border: none;"
            "  border-left: 3px solid #D97724;"
            "  color: #e4e4e7;"
            "  padding-left: 6px;"
            "}"
        ));
    }

    const auto grids = findChildren<ResponsiveToolGrid*>();
    for (auto* g : grids) {
        g->updateTheme(isLight);
    }
}

} // namespace degmill::ui
