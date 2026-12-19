// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolSettingsDock.hpp"
#include "cam/CamEngine.hpp"
#include "core/AppSettings.hpp"
#include "ResponsiveToolGrid.hpp"
#include "Viewport2D.hpp"
#include "ThemeIcon.hpp"
#include <QApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QButtonGroup>
#include <QScrollArea>
#include <QFrame>
#include <QStyle>
#include <QToolButton>
#include <QTabWidget>
#include <QPainter>
#include <QKeyEvent>
#include <QLocale>
#include <QSignalBlocker>
#include <cmath>
#include <limits>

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

template <typename PreviewFn, typename CommitFn>
void addIntSliderSpinRow(
    QWidget* parentGrp,
    QVBoxLayout* parentLay,
    const QString& labelText,
    int labelWidth,
    QSlider*& slider,
    QSpinBox*& spin,
    int minV,
    int maxV,
    int step,
    int initV,
    const QString& suffix,
    int spinWidth,
    const bool* isUpdatingFlag,
    PreviewFn&& onPreviewChange,
    CommitFn&& onCommitChange
) {
    auto* row = new QHBoxLayout();
    row->setSpacing(6);
    auto* lbl = new QLabel(labelText, parentGrp);
    lbl->setFixedWidth(labelWidth);

    slider = new QSlider(Qt::Horizontal, parentGrp);
    slider->setRange(minV, maxV);
    slider->setSingleStep(step);
    slider->setValue(initV);

    spin = new QSpinBox(parentGrp);
    spin->setRange(minV, maxV);
    spin->setSingleStep(step);
    spin->setValue(initV);
    if (!suffix.isEmpty()) spin->setSuffix(suffix);
    spin->setKeyboardTracking(false);
    spin->setFixedWidth(spinWidth);

    row->addWidget(lbl);
    row->addWidget(slider, 1);
    row->addWidget(spin);
    parentLay->addLayout(row);

    QObject::connect(slider, &QSlider::valueChanged, parentGrp,
        [slider, spin, isUpdatingFlag, onPreviewChange](int v) {
            {
                QSignalBlocker b(spin);
                spin->setValue(v);
            }
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onPreviewChange();
        });
    QObject::connect(slider, &QSlider::sliderReleased, parentGrp,
        [isUpdatingFlag, onCommitChange]() {
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onCommitChange();
        });
    QObject::connect(spin, qOverload<int>(&QSpinBox::valueChanged), parentGrp,
        [slider, isUpdatingFlag, onPreviewChange](int v) {
            {
                QSignalBlocker b(slider);
                slider->setValue(v);
            }
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onPreviewChange();
        });
    QObject::connect(spin, &QAbstractSpinBox::editingFinished, parentGrp,
        [isUpdatingFlag, onCommitChange]() {
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onCommitChange();
        });
}

template <typename PreviewFn, typename CommitFn>
void addDoubleSliderSpinRow(
    QWidget* parentGrp,
    QVBoxLayout* parentLay,
    const QString& labelText,
    int labelWidth,
    QSlider*& slider,
    QDoubleSpinBox*& spin,
    double minVal,
    double maxVal,
    double step,
    int decimals,
    double scale,
    double initVal,
    const QString& suffix,
    int spinWidth,
    const bool* isUpdatingFlag,
    PreviewFn&& onPreviewChange,
    CommitFn&& onCommitChange,
    QLabel** outLabel = nullptr,
    double sliderMinVal = std::numeric_limits<double>::quiet_NaN(),
    double sliderMaxVal = std::numeric_limits<double>::quiet_NaN()
) {
    auto* row = new QHBoxLayout();
    row->setSpacing(6);
    auto* lbl = new QLabel(labelText, parentGrp);
    lbl->setFixedWidth(labelWidth);
    if (outLabel) *outLabel = lbl;

    const double sMin = std::isfinite(sliderMinVal) ? sliderMinVal : minVal;
    const double sMax = std::isfinite(sliderMaxVal) ? sliderMaxVal : maxVal;
    const int minTicks = static_cast<int>(std::lround(sMin * scale));
    const int maxTicks = static_cast<int>(std::lround(sMax * scale));
    const int initTicks = std::clamp(static_cast<int>(std::lround(initVal * scale)), minTicks, maxTicks);

    slider = new QSlider(Qt::Horizontal, parentGrp);
    slider->setRange(minTicks, maxTicks);
    slider->setSingleStep(std::max(1, static_cast<int>(std::lround(step * scale))));
    slider->setValue(initTicks);

    spin = new QDoubleSpinBox(parentGrp);
    spin->setRange(minVal, maxVal);
    spin->setDecimals(decimals);
    spin->setSingleStep(step);
    spin->setValue(initVal);
    if (!suffix.isEmpty()) spin->setSuffix(suffix);
    spin->setKeyboardTracking(false);
    spin->setFixedWidth(spinWidth);

    row->addWidget(lbl);
    row->addWidget(slider, 1);
    row->addWidget(spin);
    parentLay->addLayout(row);

    QObject::connect(slider, &QSlider::valueChanged, parentGrp,
        [slider, spin, scale, isUpdatingFlag, onPreviewChange](int ticks) {
            {
                QSignalBlocker b(spin);
                spin->setValue(static_cast<double>(ticks) / scale);
            }
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onPreviewChange();
        });
    QObject::connect(slider, &QSlider::sliderReleased, parentGrp,
        [isUpdatingFlag, onCommitChange]() {
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onCommitChange();
        });
    QObject::connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), parentGrp,
        [slider, scale, isUpdatingFlag, onPreviewChange](double val) {
            {
                QSignalBlocker b(slider);
                const int ticks = static_cast<int>(std::lround(val * scale));
                slider->setValue(std::clamp(ticks, slider->minimum(), slider->maximum()));
            }
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onPreviewChange();
        });
    QObject::connect(spin, &QAbstractSpinBox::editingFinished, parentGrp,
        [isUpdatingFlag, onCommitChange]() {
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onCommitChange();
        });
}
} // namespace

namespace degmill::ui {

static void makeWidgetResponsive(QWidget* root) {
    if (!root) return;
    for (auto* form : root->findChildren<QFormLayout*>()) {
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setLabelAlignment(Qt::AlignLeft);
    }
    for (auto* spin : root->findChildren<QAbstractSpinBox*>()) {
        spin->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        spin->setMinimumWidth(40);
    }
    for (auto* combo : root->findChildren<QComboBox*>()) {
        combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        combo->setMinimumWidth(40);
    }
    for (auto* edit : root->findChildren<QLineEdit*>()) {
        edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        edit->setMinimumWidth(40);
    }
    for (auto* btn : root->findChildren<QPushButton*>()) {
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
}

ToolSettingsDock::ToolSettingsDock(QWidget* parent) : QDockWidget(tr("Tool Settings"), parent) {
    m_isLight = (qApp && qApp->palette().color(QPalette::Window).value() > 128);
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setMinimumWidth(120);
    setupUi();
    updateDisplayUnits();
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &ToolSettingsDock::updateDisplayUnits);
    showPanel(ActivePanel::Empty);
}

void ToolSettingsDock::registerDistanceSpin(
    QDoubleSpinBox* spin,
    double minMm,
    double maxMm,
    double stepMm,
    double initialMm,
    SpinUnitKind kind,
    QSlider* slider,
    double sliderScale
) {
    if (!spin) return;
    UnitSpinHelper::configure(spin, kind, minMm, maxMm, stepMm, m_displayUnit);
    UnitSpinHelper::writeMm(spin, initialMm, m_displayUnit, true);
    m_distanceSpins.push_back({spin, kind, minMm, maxMm, stepMm, slider, sliderScale});
}

double ToolSettingsDock::readDistanceMm(const QDoubleSpinBox* spin) const noexcept {
    return UnitSpinHelper::readMm(spin, m_displayUnit);
}

void ToolSettingsDock::writeDistanceMm(QDoubleSpinBox* spin, double valMm) const {
    UnitSpinHelper::writeMm(spin, valMm, m_displayUnit, false);
}

void ToolSettingsDock::writeDistanceSliderMm(QSlider* slider, double scale, QDoubleSpinBox* spin, double valMm) const {
    if (spin) {
        const QSignalBlocker b(spin);
        UnitSpinHelper::writeMm(spin, valMm, m_displayUnit, false);
    }
    if (slider) {
        const QSignalBlocker b(slider);
        const int ticks = static_cast<int>(std::lround(valMm * scale));
        slider->setValue(std::clamp(ticks, slider->minimum(), slider->maximum()));
    }
}

template <typename PreviewFn, typename CommitFn>
void ToolSettingsDock::addDistanceSliderSpinRow(
    QWidget* parentGrp,
    QVBoxLayout* parentLay,
    const QString& labelText,
    int labelWidth,
    QSlider*& slider,
    QDoubleSpinBox*& spin,
    SpinUnitKind kind,
    double minMm,
    double maxMm,
    double stepMm,
    double scale,
    double initMm,
    int spinWidth,
    const bool* isUpdatingFlag,
    PreviewFn&& onPreviewChange,
    CommitFn&& onCommitChange,
    QLabel** outLabel,
    double sliderMinMm,
    double sliderMaxMm
) {
    auto* row = new QHBoxLayout();
    row->setSpacing(6);
    auto* lbl = new QLabel(labelText, parentGrp);
    lbl->setFixedWidth(labelWidth);
    if (outLabel) *outLabel = lbl;

    const double sMin = std::isfinite(sliderMinMm) ? sliderMinMm : minMm;
    const double sMax = std::isfinite(sliderMaxMm) ? sliderMaxMm : maxMm;
    const int minTicks = static_cast<int>(std::lround(sMin * scale));
    const int maxTicks = static_cast<int>(std::lround(sMax * scale));
    const int initTicks = std::clamp(static_cast<int>(std::lround(initMm * scale)), minTicks, maxTicks);

    slider = new QSlider(Qt::Horizontal, parentGrp);
    slider->setRange(minTicks, maxTicks);
    slider->setSingleStep(std::max(1, static_cast<int>(std::lround(stepMm * scale))));
    slider->setValue(initTicks);

    spin = new QDoubleSpinBox(parentGrp);
    spin->setKeyboardTracking(false);
    spin->setFixedWidth(spinWidth);
    registerDistanceSpin(spin, minMm, maxMm, stepMm, initMm, kind, slider, scale);

    row->addWidget(lbl);
    row->addWidget(slider, 1);
    row->addWidget(spin);
    parentLay->addLayout(row);

    QObject::connect(slider, &QSlider::valueChanged, parentGrp,
        [this, spin, scale, isUpdatingFlag, onPreviewChange](int ticks) {
            {
                const QSignalBlocker b(spin);
                writeDistanceMm(spin, static_cast<double>(ticks) / scale);
            }
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onPreviewChange();
        });
    QObject::connect(slider, &QSlider::sliderReleased, parentGrp,
        [isUpdatingFlag, onCommitChange]() {
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onCommitChange();
        });
    QObject::connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), parentGrp,
        [this, spin, slider, scale, isUpdatingFlag, onPreviewChange](double) {
            {
                const QSignalBlocker b(slider);
                const double valMm = readDistanceMm(spin);
                const int ticks = static_cast<int>(std::lround(valMm * scale));
                slider->setValue(std::clamp(ticks, slider->minimum(), slider->maximum()));
            }
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onPreviewChange();
        });
    QObject::connect(spin, &QAbstractSpinBox::editingFinished, parentGrp,
        [isUpdatingFlag, onCommitChange]() {
            if (isUpdatingFlag && *isUpdatingFlag) return;
            onCommitChange();
        });
}

void ToolSettingsDock::updateDisplayUnits() {
    const auto& d = core::AppSettings::instance().data();
    const core::Unit nextUnit = d.displayUnit;
    const int nextDec = core::AppSettings::decimalsForUnit(nextUnit);

    const bool unitChanged = (nextUnit != m_displayUnit);
    const bool decChanged = (nextDec != m_displayDecimals);
    if (!unitChanged && !decChanged) {
        return;
    }

    const core::Unit prevUnit = m_displayUnit;
    const bool prevTransformFlag = m_isUpdatingTransformUI;
    const bool prevHalftoneFlag = m_isUpdatingHalftoneUi;
    const bool prevShapeFlag = m_isUpdatingShapeUi;
    const bool prevRelImgFlag = m_isUpdatingRelImgUi;
    const bool prevSmoothFlag = m_isUpdatingSmoothUi;
    const bool prevExtrudeFlag = m_isUpdatingExtrudeUi;
    const bool prevSpinFlag = m_isUpdatingSpinUi;
    const bool prevWeaveFlag = m_isUpdatingWeaveUi;
    const bool prevTexFlag = m_isUpdatingTextureUi;
    const bool prevOffsetRelFlag = m_isUpdatingOffsetReliefUi;
    const bool prevEmbossFlag = m_isUpdatingEmbossUi;
    const bool prevScaleFlag = m_isUpdatingScaleReliefUi;
    const bool prevZeroFlag = m_isUpdatingZeroUi;
    const bool prevSculptFlag = m_isUpdatingSculptUi;

    m_isUpdatingTransformUI = true;
    m_isUpdatingHalftoneUi = true;
    m_isUpdatingShapeUi = true;
    m_isUpdatingRelImgUi = true;
    m_isUpdatingSmoothUi = true;
    m_isUpdatingExtrudeUi = true;
    m_isUpdatingSpinUi = true;
    m_isUpdatingWeaveUi = true;
    m_isUpdatingTextureUi = true;
    m_isUpdatingOffsetReliefUi = true;
    m_isUpdatingEmbossUi = true;
    m_isUpdatingScaleReliefUi = true;
    m_isUpdatingZeroUi = true;
    m_isUpdatingSculptUi = true;

    for (const auto& entry : m_distanceSpins) {
        if (!entry.spin) continue;
        UnitSpinHelper::convertUnits(entry.spin, entry.kind, entry.minMm, entry.maxMm, entry.stepMm, prevUnit, nextUnit);
    }

    m_displayUnit = nextUnit;
    m_displayDecimals = nextDec;

    if (m_radReliefScaleMm) {
        m_radReliefScaleMm->setText(core::AppSettings::suffixForUnit(nextUnit).trimmed());
    }
    if (m_pickedContainerVector.has_value()) {
        setPickedContainerVector(*m_pickedContainerVector);
    }
    if (m_comboHalftoneTool && !m_halftoneTools.empty()) {
        const QSignalBlocker b(m_comboHalftoneTool);
        const int curIdx = m_comboHalftoneTool->currentIndex();
        for (int i = 0; i < m_comboHalftoneTool->count() && i < static_cast<int>(m_halftoneTools.size()); ++i) {
            const auto& t = m_halftoneTools[static_cast<size_t>(i)];
            const QString label = tr("%1 (%2° | Tip %3%4)")
                .arg(QString::fromStdString(t.name))
                .arg(t.vAngle, 0, 'f', 0)
                .arg(core::AppSettings::mmToUnit(t.effectiveTipDiameter(), nextUnit), 0, 'f', nextDec)
                .arg(core::AppSettings::suffixForUnit(nextUnit));
            m_comboHalftoneTool->setItemText(i, label);
        }
        if (curIdx >= 0) m_comboHalftoneTool->setCurrentIndex(curIdx);
    }
    if (m_lastHalftoneEstimate.valid) {
        setHalftoneEstimate(m_lastHalftoneEstimate);
    }

    m_isUpdatingTransformUI = prevTransformFlag;
    m_isUpdatingHalftoneUi = prevHalftoneFlag;
    m_isUpdatingShapeUi = prevShapeFlag;
    m_isUpdatingRelImgUi = prevRelImgFlag;
    m_isUpdatingSmoothUi = prevSmoothFlag;
    m_isUpdatingExtrudeUi = prevExtrudeFlag;
    m_isUpdatingSpinUi = prevSpinFlag;
    m_isUpdatingWeaveUi = prevWeaveFlag;
    m_isUpdatingTextureUi = prevTexFlag;
    m_isUpdatingOffsetReliefUi = prevOffsetRelFlag;
    m_isUpdatingEmbossUi = prevEmbossFlag;
    m_isUpdatingScaleReliefUi = prevScaleFlag;
    m_isUpdatingZeroUi = prevZeroFlag;
    m_isUpdatingSculptUi = prevSculptFlag;

    updateScaleReliefRangeLabel();

    if (m_currentSelBbox.isValid && m_lastSelNodeCount > 0) {
        updateSelectionInfo(m_currentSelBbox, m_lastSelNodeCount, m_lastSelTotalLengthMm, m_lastSelClosed);
    }
}

void ToolSettingsDock::setupUi() {
    auto* scrollArea = new QScrollArea(this);
    m_scrollArea = scrollArea;
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setFrameShape(QFrame::NoFrame);

    m_stackedWidget = new QStackedWidget(scrollArea);
    m_stackedWidget->addWidget(createSelectPanel());        // 0: SelectInfo / Transform
    m_stackedWidget->addWidget(createNodeEditPanel());      // 1: NodeEdit
    m_stackedWidget->addWidget(createSingleLinePanel());    // 2: CreateSingleLine
    m_stackedWidget->addWidget(createRectanglePanel());     // 3: CreateRectangle
    m_stackedWidget->addWidget(createCirclePanel());        // 4: CreateCircle
    m_stackedWidget->addWidget(createEllipsePanel());       // 5: CreateEllipse
    m_stackedWidget->addWidget(createArcPanel());           // 6: CreateArc
    m_stackedWidget->addWidget(createPolygonPanel());       // 7: CreatePolygon
    m_stackedWidget->addWidget(createStarPanel());          // 8: CreateStar
    m_stackedWidget->addWidget(createPolylinePanel());      // 9: CreatePolyline
    m_stackedWidget->addWidget(createTextPanel());          // 10: CreateText
    m_stackedWidget->addWidget(createOffsetPanel());        // 11: OffsetVectors
    m_stackedWidget->addWidget(createFilletPanel());        // 12: FilletVectors
    m_stackedWidget->addWidget(createVectorDoctorPanel());  // 13: VectorDoctor
    m_stackedWidget->addWidget(createMeasurePanel());       // 14: Measure
    m_stackedWidget->addWidget(createSplineVectorsPanel()); // 15: SplineVectors
    m_stackedWidget->addWidget(createMirrorVectorsPanel()); // 16: MirrorVectors
    m_stackedWidget->addWidget(createClipBoundaryPanel());  // 17: ClipBoundary
    m_stackedWidget->addWidget(createFitArcsVectorsPanel()); // 18: FitArcs
    m_stackedWidget->addWidget(createNestingPanel());       // 19: Nesting
    m_stackedWidget->addWidget(createBlockRotateCopyPanel()); // 20: BlockRotateCopy
    m_stackedWidget->addWidget(createPasteAlongCurvePanel()); // 21: PasteAlongCurve
    m_stackedWidget->addWidget(createEnvelopeDistortionPanel()); // 22: EnvelopeDistortion
    m_stackedWidget->addWidget(createTransformReliefPanel()); // 23: TransformRelief
    m_stackedWidget->addWidget(createBridgesPanel());         // 24: CreateBridges
    m_stackedWidget->addWidget(createVectorizeBitmapPanel()); // 25: VectorizeBitmap
    m_stackedWidget->addWidget(createReliefFromImagePanel()); // 26: ReliefFromImage
    m_stackedWidget->addWidget(createSmoothReliefPanel());    // 27: SmoothRelief
    m_stackedWidget->addWidget(createHalftonePanel());        // 28: Halftone
    m_stackedWidget->addWidget(createShapeEditorPanel());     // 29: ShapeEditor
    m_stackedWidget->addWidget(createExtrudeReliefPanel());   // 30: ExtrudeRelief
    m_stackedWidget->addWidget(createTwoRailSweepPanel());    // 31: TwoRailSweep
    m_stackedWidget->addWidget(createSpinTurnPanel());        // 32: SpinTurn
    m_stackedWidget->addWidget(createWeaveReliefPanel());     // 33: WeaveRelief
    m_stackedWidget->addWidget(createTextureReliefPanel());   // 34: TextureRelief
    m_stackedWidget->addWidget(createOffsetReliefPanel());    // 35: OffsetRelief
    m_stackedWidget->addWidget(createEmbossReliefPanel());    // 36: EmbossRelief
    m_stackedWidget->addWidget(createZeroReliefPanel());      // 37: ZeroRelief
    m_stackedWidget->addWidget(createSculptingPanel());       // 38: Sculpting
    m_stackedWidget->addWidget(createScaleReliefPanel());     // 39: ScaleRelief
    m_emptyPanelIndex = m_stackedWidget->addWidget(createEmptyPanel()); // 40: Empty

    for (int i = 0; i < m_stackedWidget->count(); ++i) {
        makeWidgetResponsive(m_stackedWidget->widget(i));
    }

    scrollArea->setWidget(m_stackedWidget);
    setWidget(scrollArea);
    updateTheme(m_isLight);
}

void ToolSettingsDock::showPanel(ActivePanel panel) {
    const ActivePanel previousPanel = m_currentPanel;
    m_currentPanel = panel;

    switch (panel) {
        case ActivePanel::Empty:
            if (m_emptyPanelIndex >= 0) m_stackedWidget->setCurrentIndex(m_emptyPanelIndex);
            break;
        case ActivePanel::SelectInfo:         m_stackedWidget->setCurrentIndex(0); break;
        case ActivePanel::NodeEdit:           m_stackedWidget->setCurrentIndex(1); break;
        case ActivePanel::CreateSingleLine:   m_stackedWidget->setCurrentIndex(2); break;
        case ActivePanel::CreateRectangle:    m_stackedWidget->setCurrentIndex(3); break;
        case ActivePanel::CreateCircle:       m_stackedWidget->setCurrentIndex(4); break;
        case ActivePanel::CreateEllipse:      m_stackedWidget->setCurrentIndex(5); break;
        case ActivePanel::CreateArc:          m_stackedWidget->setCurrentIndex(6); break;
        case ActivePanel::CreatePolygon:      m_stackedWidget->setCurrentIndex(7); break;
        case ActivePanel::CreateStar:         m_stackedWidget->setCurrentIndex(8); break;
        case ActivePanel::CreatePolyline:     m_stackedWidget->setCurrentIndex(9); break;
        case ActivePanel::CreateText:
            m_stackedWidget->setCurrentIndex(10);
            emitTextPreview();
            break;
        case ActivePanel::OffsetVectors:
            m_stackedWidget->setCurrentIndex(11);
            emitOffsetPreview();
            break;
        case ActivePanel::FilletVectors:      m_stackedWidget->setCurrentIndex(12); break;
        case ActivePanel::VectorDoctor:       m_stackedWidget->setCurrentIndex(13); break;
        case ActivePanel::Measure:            m_stackedWidget->setCurrentIndex(14); break;
        case ActivePanel::SplineVectors:      m_stackedWidget->setCurrentIndex(15); break;
        case ActivePanel::MirrorVectors:      m_stackedWidget->setCurrentIndex(16); break;
        case ActivePanel::ClipBoundary:       m_stackedWidget->setCurrentIndex(17); break;
        case ActivePanel::FitArcs:            m_stackedWidget->setCurrentIndex(18); break;
        case ActivePanel::Nesting:            m_stackedWidget->setCurrentIndex(19); break;
        case ActivePanel::BlockRotateCopy:    m_stackedWidget->setCurrentIndex(20); break;
        case ActivePanel::PasteAlongCurve:    m_stackedWidget->setCurrentIndex(21); break;
        case ActivePanel::EnvelopeDistortion: m_stackedWidget->setCurrentIndex(22); break;
        case ActivePanel::TransformRelief:    m_stackedWidget->setCurrentIndex(23); break;
        case ActivePanel::CreateBridges:      m_stackedWidget->setCurrentIndex(24); break;
        case ActivePanel::VectorizeBitmap:    m_stackedWidget->setCurrentIndex(25); break;
        case ActivePanel::ReliefFromImage:    m_stackedWidget->setCurrentIndex(26); break;
        case ActivePanel::SmoothRelief:       m_stackedWidget->setCurrentIndex(27); break;
        case ActivePanel::Halftone:           m_stackedWidget->setCurrentIndex(28); break;
        case ActivePanel::ShapeEditor:        m_stackedWidget->setCurrentIndex(29); break;
        case ActivePanel::ExtrudeRelief:      m_stackedWidget->setCurrentIndex(30); break;
        case ActivePanel::TwoRailSweep:       m_stackedWidget->setCurrentIndex(31); break;
        case ActivePanel::SpinTurn:           m_stackedWidget->setCurrentIndex(32); break;
        case ActivePanel::WeaveRelief:        m_stackedWidget->setCurrentIndex(33); break;
        case ActivePanel::TextureRelief:      m_stackedWidget->setCurrentIndex(34); break;
        case ActivePanel::OffsetRelief:       m_stackedWidget->setCurrentIndex(35); break;
        case ActivePanel::EmbossRelief:       m_stackedWidget->setCurrentIndex(36); break;
        case ActivePanel::ZeroRelief:         m_stackedWidget->setCurrentIndex(37); break;
        case ActivePanel::Sculpting:          m_stackedWidget->setCurrentIndex(38); break;
        case ActivePanel::ScaleRelief:        m_stackedWidget->setCurrentIndex(39); break;
    }
    if (panel != ActivePanel::CreateText) {
        emit textPreviewChanged(QString(), QString(), 0.0, false, false, 0.0, 0.0, 0, 0.0, false);
    }
    if (panel != ActivePanel::OffsetVectors) {
        emit clearOffsetPreviewRequested();
    }
    if (panel != ActivePanel::VectorizeBitmap) {
        setVectorizePreviewActive(false);
        emit vectorizePreviewRequested(vectorizeConfig(), false);
    }
    if (previousPanel == ActivePanel::ReliefFromImage && panel != ActivePanel::ReliefFromImage) {
        if (m_relImgPreviewTimer) m_relImgPreviewTimer->stop();
        emit reliefFromImageCancelRequested();
    }
    if (previousPanel == ActivePanel::SmoothRelief && panel != ActivePanel::SmoothRelief) {
        if (m_smoothPreviewTimer) m_smoothPreviewTimer->stop();
        emit smoothReliefCancelRequested();
    }
    if (previousPanel == ActivePanel::Halftone && panel != ActivePanel::Halftone) {
        setHalftonePreviewActive(false);
        emit halftoneCancelRequested();
    }
    if (previousPanel == ActivePanel::ShapeEditor && panel != ActivePanel::ShapeEditor) {
        if (m_shapePreviewTimer) m_shapePreviewTimer->stop();
        emit shapeEditorCancelRequested();
    }
    if (previousPanel == ActivePanel::ExtrudeRelief && panel != ActivePanel::ExtrudeRelief) {
        if (m_extrudePreviewTimer) m_extrudePreviewTimer->stop();
        emit extrudeCancelRequested();
    }
    if (previousPanel == ActivePanel::TwoRailSweep && panel != ActivePanel::TwoRailSweep) {
        if (m_twoRailPreviewTimer) m_twoRailPreviewTimer->stop();
        emit twoRailCancelRequested();
    }
    if (previousPanel == ActivePanel::SpinTurn && panel != ActivePanel::SpinTurn) {
        if (m_spinPreviewTimer) m_spinPreviewTimer->stop();
        emit spinTurnCancelRequested();
    }
    if (previousPanel == ActivePanel::WeaveRelief && panel != ActivePanel::WeaveRelief) {
        if (m_weavePreviewTimer) m_weavePreviewTimer->stop();
        emit weaveCancelRequested();
    }
    if (previousPanel == ActivePanel::TextureRelief && panel != ActivePanel::TextureRelief) {
        if (m_texturePreviewTimer) m_texturePreviewTimer->stop();
        emit textureCancelRequested();
    }
    if (previousPanel == ActivePanel::OffsetRelief && panel != ActivePanel::OffsetRelief) {
        if (m_offsetReliefPreviewTimer) m_offsetReliefPreviewTimer->stop();
        emit offsetReliefCancelRequested();
    }
    if (previousPanel == ActivePanel::EmbossRelief && panel != ActivePanel::EmbossRelief) {
        if (m_embossPreviewTimer) m_embossPreviewTimer->stop();
        emit embossReliefCancelRequested();
    }
    if (previousPanel == ActivePanel::ScaleRelief && panel != ActivePanel::ScaleRelief) {
        if (m_scalePreviewTimer) m_scalePreviewTimer->stop();
        emit scaleReliefCancelRequested();
    }
    if (previousPanel == ActivePanel::ZeroRelief && panel != ActivePanel::ZeroRelief) {
        if (m_zeroPreviewTimer) m_zeroPreviewTimer->stop();
        emit zeroReliefCancelRequested();
    }
    if (previousPanel == ActivePanel::Sculpting && panel != ActivePanel::Sculpting) {
        emit sculptCloseRequested();
    }
    if (panel != ActivePanel::Empty) {
        emit panelActivated();
    }
}

void ToolSettingsDock::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        if (m_currentPanel == ActivePanel::ReliefFromImage) {
            if (m_relImgPreviewTimer) m_relImgPreviewTimer->stop();
            emit reliefFromImageCancelRequested();
        } else if (m_currentPanel == ActivePanel::SmoothRelief) {
            if (m_smoothPreviewTimer) m_smoothPreviewTimer->stop();
            emit smoothReliefCancelRequested();
        } else if (m_currentPanel == ActivePanel::Halftone) {
            setHalftonePreviewActive(false);
            emit halftoneCancelRequested();
        } else if (m_currentPanel == ActivePanel::ShapeEditor) {
            if (m_shapePreviewTimer) m_shapePreviewTimer->stop();
            emit shapeEditorCancelRequested();
        } else if (m_currentPanel == ActivePanel::ExtrudeRelief) {
            if (m_extrudePreviewTimer) m_extrudePreviewTimer->stop();
            emit extrudeCancelRequested();
        } else if (m_currentPanel == ActivePanel::TwoRailSweep) {
            if (m_twoRailPreviewTimer) m_twoRailPreviewTimer->stop();
            emit twoRailCancelRequested();
        } else if (m_currentPanel == ActivePanel::SpinTurn) {
            if (m_spinPreviewTimer) m_spinPreviewTimer->stop();
            emit spinTurnCancelRequested();
        } else if (m_currentPanel == ActivePanel::WeaveRelief) {
            if (m_weavePreviewTimer) m_weavePreviewTimer->stop();
            emit weaveCancelRequested();
        } else if (m_currentPanel == ActivePanel::TextureRelief) {
            if (m_texturePreviewTimer) m_texturePreviewTimer->stop();
            emit textureCancelRequested();
        } else if (m_currentPanel == ActivePanel::OffsetRelief) {
            if (m_offsetReliefPreviewTimer) m_offsetReliefPreviewTimer->stop();
            emit offsetReliefCancelRequested();
        } else if (m_currentPanel == ActivePanel::EmbossRelief) {
            if (m_embossPreviewTimer) m_embossPreviewTimer->stop();
            emit embossReliefCancelRequested();
        } else if (m_currentPanel == ActivePanel::ScaleRelief) {
            if (m_scalePreviewTimer) m_scalePreviewTimer->stop();
            emit scaleReliefCancelRequested();
        } else if (m_currentPanel == ActivePanel::ZeroRelief) {
            if (m_zeroPreviewTimer) m_zeroPreviewTimer->stop();
            emit zeroReliefCancelRequested();
        } else if (m_currentPanel == ActivePanel::Sculpting) {
            emit sculptCloseRequested();
        } else if (m_currentPanel == ActivePanel::VectorizeBitmap) {
            setVectorizePreviewActive(false);
            emit vectorizePreviewRequested(vectorizeConfig(), false);
        }
        if (m_currentPanel != ActivePanel::Empty) {
            emit panelEscapeDismissRequested();
            event->accept();
            return;
        }
    }
    QDockWidget::keyPressEvent(event);
}

QWidget* ToolSettingsDock::createEmptyPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(16, 32, 16, 16);
    layout->setSpacing(12);

    auto* titleLabel = new QLabel(tr("No Active Tool"), widget);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 13px; color: #888888;"));
    layout->addWidget(titleLabel);

    auto* descLabel = new QLabel(tr("Select a vector on the canvas to inspect its properties, or choose a creation / editing tool from the Assistant panel."), widget);
    descLabel->setAlignment(Qt::AlignCenter);
    descLabel->setWordWrap(true);
    descLabel->setStyleSheet(QStringLiteral("font-size: 11px; color: #666666; line-height: 1.4;"));
    layout->addWidget(descLabel);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 0: Select / Transform Info (Transform Vectors Spec)
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createSelectPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    // 1. Origin Anchor Matrix (9-point 3x3 anchor grid)
    auto* grpAnchor = new QGroupBox(tr("Origin Anchor"), widget);
    auto* gridAnchor = new QGridLayout(grpAnchor);
    gridAnchor->setContentsMargins(6, 6, 6, 6);
    gridAnchor->setSpacing(4);

    auto* btnGrp = new QButtonGroup(grpAnchor);
    const QStringList anchorNames = {
        tr("Top-Left"),    tr("Top-Center"),    tr("Top-Right"),
        tr("Mid-Left"),    tr("Center"),        tr("Mid-Right"),
        tr("Bot-Left"),    tr("Bot-Center"),    tr("Bot-Right")
    };

    for (int i = 0; i < 9; ++i) {
        m_radAnchors[i] = new QRadioButton(grpAnchor);
        m_radAnchors[i]->setToolTip(anchorNames[i]);
        btnGrp->addButton(m_radAnchors[i], i);
        gridAnchor->addWidget(m_radAnchors[i], i / 3, i % 3, Qt::AlignCenter);
    }
    m_radAnchors[4]->setChecked(true); // Center default

    connect(btnGrp, &QButtonGroup::idToggled, this, [this](int id, bool checked) {
        if (!checked || !m_currentSelBbox.isValid || m_isUpdatingTransformUI) return;
        const double minX = m_currentSelBbox.minPoint.x;
        const double maxX = m_currentSelBbox.maxPoint.x;
        const double minY = m_currentSelBbox.minPoint.y;
        const double maxY = m_currentSelBbox.maxPoint.y;
        double ax = (minX + maxX) * 0.5, ay = (minY + maxY) * 0.5;
        switch (id) {
            case 0: ax = minX; ay = maxY; break;
            case 1: ax = (minX + maxX) * 0.5; ay = maxY; break;
            case 2: ax = maxX; ay = maxY; break;
            case 3: ax = minX; ay = (minY + maxY) * 0.5; break;
            case 4: ax = (minX + maxX) * 0.5; ay = (minY + maxY) * 0.5; break;
            case 5: ax = maxX; ay = (minY + maxY) * 0.5; break;
            case 6: ax = minX; ay = minY; break;
            case 7: ax = (minX + maxX) * 0.5; ay = minY; break;
            case 8: ax = maxX; ay = minY; break;
            default: ax = (minX + maxX) * 0.5; ay = (minY + maxY) * 0.5; break;
        }
        m_isUpdatingTransformUI = true;
        writeDistanceMm(m_spinTransPosX, ax);
        writeDistanceMm(m_spinTransPosY, ay);
        writeDistanceMm(m_spinTransPivotX, ax);
        writeDistanceMm(m_spinTransPivotY, ay);
        m_isUpdatingTransformUI = false;
        emit pivotChanged(core::Point2D(ax, ay));
        emitTransformPreview();
    });
    layout->addWidget(grpAnchor);

    // 2. Position
    auto* grpPos = new QGroupBox(tr("Position"), widget);
    auto* formPos = new QFormLayout(grpPos);
    m_spinTransPosX = new QDoubleSpinBox(grpPos);
    registerDistanceSpin(m_spinTransPosX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinTransPosY = new QDoubleSpinBox(grpPos);
    registerDistanceSpin(m_spinTransPosY, -99999.0, 99999.0, 1.0, 0.0);

    connect(m_spinTransPosX, &QDoubleSpinBox::valueChanged, this, [this](double) {
        emitTransformPreview();
    });
    connect(m_spinTransPosY, &QDoubleSpinBox::valueChanged, this, [this](double) {
        emitTransformPreview();
    });

    formPos->addRow(tr("X:"), m_spinTransPosX);
    formPos->addRow(tr("Y:"), m_spinTransPosY);
    layout->addWidget(grpPos);

    // 3. Size & Scale
    auto* grpSize = new QGroupBox(tr("Size & Scale"), widget);
    auto* formSize = new QFormLayout(grpSize);

    m_spinTransWidth = new QDoubleSpinBox(grpSize);
    registerDistanceSpin(m_spinTransWidth, 0.001, 99999.0, 1.0, 100.0);

    m_spinTransScaleX = new QDoubleSpinBox(grpSize);
    m_spinTransScaleX->setRange(0.01, 10000.0);
    m_spinTransScaleX->setDecimals(1);
    m_spinTransScaleX->setSuffix(QStringLiteral(" %"));
    m_spinTransScaleX->setValue(100.0);

    m_spinTransHeight = new QDoubleSpinBox(grpSize);
    registerDistanceSpin(m_spinTransHeight, 0.001, 99999.0, 1.0, 100.0);

    m_spinTransScaleY = new QDoubleSpinBox(grpSize);
    m_spinTransScaleY->setRange(0.01, 10000.0);
    m_spinTransScaleY->setDecimals(1);
    m_spinTransScaleY->setSuffix(QStringLiteral(" %"));
    m_spinTransScaleY->setValue(100.0);

    m_chkTransMaintainAspect = new QCheckBox(tr("Maintain Aspect Ratio"), grpSize);
    m_chkTransMaintainAspect->setChecked(true);

    auto* rowW = new QHBoxLayout();
    rowW->addWidget(m_spinTransWidth, 2);
    rowW->addWidget(m_spinTransScaleX, 1);
    formSize->addRow(tr("Width:"), rowW);

    auto* rowH = new QHBoxLayout();
    rowH->addWidget(m_spinTransHeight, 2);
    rowH->addWidget(m_spinTransScaleY, 1);
    formSize->addRow(tr("Height:"), rowH);
    formSize->addRow(QStringLiteral(""), m_chkTransMaintainAspect);

    // Dynamic scale/size synchronization
    connect(m_spinTransWidth, &QDoubleSpinBox::valueChanged, this, [this](double) {
        if (m_isUpdatingTransformUI || !m_currentSelBbox.isValid) return;
        m_isUpdatingTransformUI = true;
        const double baseW = m_currentSelBbox.width();
        const double valMm = readDistanceMm(m_spinTransWidth);
        if (baseW > 1e-4) {
            const double sx = (valMm / baseW) * 100.0;
            m_spinTransScaleX->setValue(sx);
            if (m_chkTransMaintainAspect->isChecked()) {
                m_spinTransScaleY->setValue(sx);
                writeDistanceMm(m_spinTransHeight, m_currentSelBbox.height() * (sx / 100.0));
            }
        }
        m_isUpdatingTransformUI = false;
        emitTransformPreview();
    });

    connect(m_spinTransHeight, &QDoubleSpinBox::valueChanged, this, [this](double) {
        if (m_isUpdatingTransformUI || !m_currentSelBbox.isValid) return;
        m_isUpdatingTransformUI = true;
        const double baseH = m_currentSelBbox.height();
        const double valMm = readDistanceMm(m_spinTransHeight);
        if (baseH > 1e-4) {
            const double sy = (valMm / baseH) * 100.0;
            m_spinTransScaleY->setValue(sy);
            if (m_chkTransMaintainAspect->isChecked()) {
                m_spinTransScaleX->setValue(sy);
                writeDistanceMm(m_spinTransWidth, m_currentSelBbox.width() * (sy / 100.0));
            }
        }
        m_isUpdatingTransformUI = false;
        emitTransformPreview();
    });

    connect(m_spinTransScaleX, &QDoubleSpinBox::valueChanged, this, [this](double val) {
        if (m_isUpdatingTransformUI || !m_currentSelBbox.isValid) return;
        m_isUpdatingTransformUI = true;
        writeDistanceMm(m_spinTransWidth, m_currentSelBbox.width() * (val / 100.0));
        if (m_chkTransMaintainAspect->isChecked()) {
            m_spinTransScaleY->setValue(val);
            writeDistanceMm(m_spinTransHeight, m_currentSelBbox.height() * (val / 100.0));
        }
        m_isUpdatingTransformUI = false;
        emitTransformPreview();
    });

    connect(m_spinTransScaleY, &QDoubleSpinBox::valueChanged, this, [this](double val) {
        if (m_isUpdatingTransformUI || !m_currentSelBbox.isValid) return;
        m_isUpdatingTransformUI = true;
        writeDistanceMm(m_spinTransHeight, m_currentSelBbox.height() * (val / 100.0));
        if (m_chkTransMaintainAspect->isChecked()) {
            m_spinTransScaleX->setValue(val);
            writeDistanceMm(m_spinTransWidth, m_currentSelBbox.width() * (val / 100.0));
        }
        m_isUpdatingTransformUI = false;
        emitTransformPreview();
    });

    layout->addWidget(grpSize);

    // 4. Rotate
    auto* grpRot = new QGroupBox(tr("Rotate"), widget);
    auto* formRot = new QFormLayout(grpRot);

    m_spinTransAngle = new QDoubleSpinBox(grpRot);
    m_spinTransAngle->setRange(-360.0, 360.0);
    m_spinTransAngle->setDecimals(2);
    m_spinTransAngle->setSuffix(QStringLiteral("°"));

    connect(m_spinTransAngle, &QDoubleSpinBox::valueChanged, this, [this](double) {
        emitTransformPreview();
    });

    m_spinTransPivotX = new QDoubleSpinBox(grpRot);
    registerDistanceSpin(m_spinTransPivotX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinTransPivotY = new QDoubleSpinBox(grpRot);
    registerDistanceSpin(m_spinTransPivotY, -99999.0, 99999.0, 1.0, 0.0);

    formRot->addRow(tr("Angle:"), m_spinTransAngle);
    formRot->addRow(tr("Pivot X:"), m_spinTransPivotX);
    formRot->addRow(tr("Pivot Y:"), m_spinTransPivotY);

    connect(m_spinTransPivotX, &QDoubleSpinBox::valueChanged, this, [this](double) {
        if (m_isUpdatingTransformUI) return;
        emit pivotChanged(core::Point2D(readDistanceMm(m_spinTransPivotX), readDistanceMm(m_spinTransPivotY)));
    });
    connect(m_spinTransPivotY, &QDoubleSpinBox::valueChanged, this, [this](double) {
        if (m_isUpdatingTransformUI) return;
        emit pivotChanged(core::Point2D(readDistanceMm(m_spinTransPivotX), readDistanceMm(m_spinTransPivotY)));
    });

    auto* rowRotBtns = new QHBoxLayout();
    auto* btnRot90CW = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/rotate-cw.svg"), m_isLight), tr("90° CW"), grpRot);
    btnRot90CW->setProperty("iconPath", QStringLiteral(":/icons/icons/ui/rotate-cw.svg"));
    auto* btnRot90CCW = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/rotate-ccw.svg"), m_isLight), tr("90° CCW"), grpRot);
    btnRot90CCW->setProperty("iconPath", QStringLiteral(":/icons/icons/ui/rotate-ccw.svg"));
    rowRotBtns->addWidget(btnRot90CW);
    rowRotBtns->addWidget(btnRot90CCW);
    formRot->addRow(QStringLiteral(""), rowRotBtns);

    connect(btnRot90CW, &QPushButton::clicked, this, [this] {
        m_spinTransAngle->setValue(m_spinTransAngle->value() - 90.0);
    });
    connect(btnRot90CCW, &QPushButton::clicked, this, [this] {
        m_spinTransAngle->setValue(m_spinTransAngle->value() + 90.0);
    });

    layout->addWidget(grpRot);

    // 5. Apply / Reset
    auto* rowActionBtns = new QHBoxLayout();
    auto* btnApply = new QPushButton(tr("Apply Transform"), widget);
    btnApply->setStyleSheet(QStringLiteral("background-color: #2e7d32; color: #ffffff; font-weight: bold; padding: 6px;"));
    auto* btnReset = new QPushButton(tr("Reset"), widget);

    rowActionBtns->addWidget(btnApply);
    rowActionBtns->addWidget(btnReset);
    layout->addLayout(rowActionBtns);

    connect(btnApply, &QPushButton::clicked, this, [this] {
        if (!m_currentSelBbox.isValid) return;
        int anchorIdx = 4;
        for (int i = 0; i < 9; ++i) {
            if (m_radAnchors[i] && m_radAnchors[i]->isChecked()) {
                anchorIdx = i;
                break;
            }
        }
        emit applyTransformRequested(
            anchorIdx,
            readDistanceMm(m_spinTransPosX),
            readDistanceMm(m_spinTransPosY),
            readDistanceMm(m_spinTransWidth),
            readDistanceMm(m_spinTransHeight),
            m_spinTransAngle->value(),
            true, true, true
        );
        m_spinTransAngle->setValue(0.0);
        emit clearTransformPreviewRequested();
    });

    connect(btnReset, &QPushButton::clicked, this, [this] {
        if (m_currentSelBbox.isValid) {
            updateSelectionInfo(m_currentSelBbox, 1, 0.0, true);
        }
        emit clearTransformPreviewRequested();
    });

    // 6. Vector Info (Dimensions summary)
    auto* grpBox = new QGroupBox(tr("Vector Dimensions"), widget);
    auto* form = new QFormLayout(grpBox);
    m_lblSelWidth  = new QLabel(QStringLiteral("—"), grpBox);
    m_lblSelHeight = new QLabel(QStringLiteral("—"), grpBox);
    m_lblSelCenter = new QLabel(QStringLiteral("—"), grpBox);
    m_lblSelNodes  = new QLabel(QStringLiteral("—"), grpBox);
    m_lblSelLength = new QLabel(QStringLiteral("—"), grpBox);
    m_lblSelClosed = new QLabel(QStringLiteral("—"), grpBox);

    form->addRow(tr("Width:"), m_lblSelWidth);
    form->addRow(tr("Height:"), m_lblSelHeight);
    form->addRow(tr("Center (X,Y):"), m_lblSelCenter);
    form->addRow(tr("Nodes:"), m_lblSelNodes);
    form->addRow(tr("Length:"), m_lblSelLength);
    form->addRow(tr("Status:"), m_lblSelClosed);
    layout->addWidget(grpBox);

    layout->addStretch();
    return widget;
}

void ToolSettingsDock::emitTransformPreview() {
    if (m_isUpdatingTransformUI || !m_currentSelBbox.isValid) return;
    int anchorIdx = 4;
    for (int i = 0; i < 9; ++i) {
        if (m_radAnchors[i] && m_radAnchors[i]->isChecked()) {
            anchorIdx = i;
            break;
        }
    }
    emit transformPreviewRequested(
        anchorIdx,
        readDistanceMm(m_spinTransPosX),
        readDistanceMm(m_spinTransPosY),
        readDistanceMm(m_spinTransWidth),
        readDistanceMm(m_spinTransHeight),
        m_spinTransAngle->value()
    );
}

void ToolSettingsDock::emitMirrorPreview() {
}

// ---------------------------------------------------------------------------
// Panel 1: Node Editing
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createNodeEditPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Selected Node"), widget);
    auto* form = new QFormLayout(grpBox);

    m_lblNodeIndex = new QLabel(tr("None"), grpBox);
    m_spinNodeX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinNodeX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinNodeY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinNodeY, -99999.0, 99999.0, 1.0, 0.0);

    m_comboNodeType = new QComboBox(grpBox);
    m_comboNodeType->addItems({tr("Corner / Cusp (K)"), tr("Smooth / Tangent (S)"), tr("Symmetric (Y)")});

    form->addRow(tr("Node # :"), m_lblNodeIndex);
    form->addRow(tr("X :"), m_spinNodeX);
    form->addRow(tr("Y :"), m_spinNodeY);
    form->addRow(tr("Type :"), m_comboNodeType);
    layout->addWidget(grpBox);

    auto* grpActions = new QGroupBox(tr("Node Actions"), widget);
    auto* grid = new QGridLayout(grpActions);
    grid->setSpacing(6);

    auto makeIconButton = [this](const QString& iconPath, const QString& tooltip) {
        auto* btn = new QToolButton();
        btn->setAutoRaise(true);
        btn->setProperty("iconPath", iconPath);
        btn->setIcon(ThemeIcon::get(iconPath, m_isLight));
        btn->setIconSize(QSize(30, 30));
        btn->setToolTip(tooltip);
        btn->setFixedSize(36, 36);
        return btn;
    };

    auto* btnCusp = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-corner.svg"), tr("Corner / Cusp Node (K) - Free independent handles"));
    auto* btnSmooth = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-smooth.svg"), tr("Smooth Node (S) - Tangent colinear handles"));
    auto* btnSymmetric = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-symmetric.svg"), tr("Symmetric Node (Y) - Equal length colinear handles"));
    auto* btnInsert = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-insert.svg"), tr("Insert Node at Cursor (I)"));
    auto* btnDelete = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-delete.svg"), tr("Delete Selected Node (Del / D)"));
    auto* btnClose = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-toggle-close.svg"), tr("Toggle Close / Open Contour"));
    auto* btnCut = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-cut.svg"), tr("Cut Vector at Cursor (C) - Open closed contour or split open contour"));

    connect(btnCusp, &QToolButton::clicked, this, &ToolSettingsDock::nodeCuspRequested);
    connect(btnSmooth, &QToolButton::clicked, this, &ToolSettingsDock::nodeSmoothRequested);
    connect(btnSymmetric, &QToolButton::clicked, this, &ToolSettingsDock::nodeSymmetricRequested);
    connect(btnInsert, &QToolButton::clicked, this, &ToolSettingsDock::nodeInsertRequested);
    connect(btnDelete, &QToolButton::clicked, this, &ToolSettingsDock::nodeDeleteRequested);
    connect(btnClose, &QToolButton::clicked, this, &ToolSettingsDock::nodeToggleCloseRequested);
    connect(btnCut, &QToolButton::clicked, this, &ToolSettingsDock::nodeCutRequested);

    connect(m_comboNodeType, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx == 0) emit nodeCuspRequested();
        else if (idx == 1) emit nodeSmoothRequested();
        else if (idx == 2) emit nodeSymmetricRequested();
    });

    grid->addWidget(btnCusp, 0, 0);
    grid->addWidget(btnSmooth, 0, 1);
    grid->addWidget(btnSymmetric, 0, 2);
    grid->addWidget(btnInsert, 1, 0);
    grid->addWidget(btnDelete, 1, 1);
    grid->addWidget(btnClose, 1, 2);
    grid->addWidget(btnCut, 2, 0);

    m_chkNodeEditDirectionArrows = new QCheckBox(tr("Show Vector Direction Arrows"), grpActions);
    m_chkNodeEditDirectionArrows->setChecked(true);
    m_chkNodeEditDirectionArrows->setToolTip(tr("Show or hide directional flow arrows on selected vectors during Node Editing"));
    connect(m_chkNodeEditDirectionArrows, &QCheckBox::toggled,
            this, &ToolSettingsDock::nodeEditDirectionArrowsToggled);
    grid->addWidget(m_chkNodeEditDirectionArrows, 3, 0, 1, 3);

    layout->addWidget(grpActions);

    auto* grpSpan = new QGroupBox(tr("Span Actions (Segment)"), widget);
    auto* spanGrid = new QGridLayout(grpSpan);
    spanGrid->setSpacing(6);

    auto* btnSpanLine = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-span-line.svg"), tr("Convert Span to Line (L) - Straight segment without handles"));
    auto* btnSpanArc = makeIconButton(QStringLiteral(":/icons/icons/vectors/node-span-arc.svg"), tr("Convert Span to Arc (A) - Circular arc with curvature handle"));
    auto* btnSpanBezier = makeIconButton(QStringLiteral(":/icons/icons/vectors/create-bezier.svg"), tr("Convert Span to Bézier (B) - Cubic curve with handles"));
    auto* btnRemoveSpan = makeIconButton(QStringLiteral(":/icons/icons/file/edit-delete.svg"), tr("Remove Span at Cursor (R) - Delete hovered segment"));

    connect(btnSpanLine, &QToolButton::clicked, this, &ToolSettingsDock::spanLineRequested);
    connect(btnSpanArc, &QToolButton::clicked, this, &ToolSettingsDock::spanArcRequested);
    connect(btnSpanBezier, &QToolButton::clicked, this, &ToolSettingsDock::spanBezierRequested);
    connect(btnRemoveSpan, &QToolButton::clicked, this, &ToolSettingsDock::spanRemoveRequested);

    spanGrid->addWidget(btnSpanLine, 0, 0);
    spanGrid->addWidget(btnSpanArc, 0, 1);
    spanGrid->addWidget(btnSpanBezier, 0, 2);
    spanGrid->addWidget(btnRemoveSpan, 1, 0);
    layout->addWidget(grpSpan);

    layout->addStretch();
    return widget;
}

namespace {
class EnterKeyFilter : public QObject {
public:
    explicit EnterKeyFilter(QPushButton* btn, QObject* parent = nullptr) : QObject(parent), m_btn(btn) {}
protected:
    bool eventFilter(QObject* obj, QEvent* event) override {
        if (event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                if (m_btn) m_btn->click();
                return true;
            }
        }
        return QObject::eventFilter(obj, event);
    }
private:
    QPushButton* m_btn{nullptr};
};
} // namespace

// ---------------------------------------------------------------------------
// Panel: Create Single Line
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createSingleLinePanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Single Line Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinLineStartX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinLineStartX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinLineStartY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinLineStartY, -99999.0, 99999.0, 1.0, 0.0);

    m_spinLineLength = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinLineLength, 0.01, 99999.0, 1.0, 50.0);

    m_spinLineAngle = new QDoubleSpinBox(grpBox);
    m_spinLineAngle->setRange(0.0, 360.0);
    m_spinLineAngle->setValue(0.0);
    m_spinLineAngle->setSuffix(QStringLiteral(" °"));

    m_spinLineEndX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinLineEndX, -99999.0, 99999.0, 1.0, 50.0);

    m_spinLineEndY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinLineEndY, -99999.0, 99999.0, 1.0, 0.0);

    form->addRow(tr("Start X :"), m_spinLineStartX);
    form->addRow(tr("Start Y :"), m_spinLineStartY);
    form->addRow(tr("Length :"),  m_spinLineLength);
    form->addRow(tr("Angle :"),   m_spinLineAngle);
    form->addRow(tr("End X :"),   m_spinLineEndX);
    form->addRow(tr("End Y :"),   m_spinLineEndY);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create single line with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createSingleLineRequested(
            readDistanceMm(m_spinLineStartX), readDistanceMm(m_spinLineStartY),
            readDistanceMm(m_spinLineLength), m_spinLineAngle->value(),
            readDistanceMm(m_spinLineEndX), readDistanceMm(m_spinLineEndY)
        );
    });
    layout->addWidget(btnCreate);

    auto emitLineDraftFromPolar = [this] {
        const double x0 = readDistanceMm(m_spinLineStartX);
        const double y0 = readDistanceMm(m_spinLineStartY);
        const double len = readDistanceMm(m_spinLineLength);
        const double angRad = m_spinLineAngle->value() * (std::numbers::pi / 180.0);
        const double x1 = x0 + len * std::cos(angRad);
        const double y1 = y0 + len * std::sin(angRad);

        QSignalBlocker bX(m_spinLineEndX);
        QSignalBlocker bY(m_spinLineEndY);
        writeDistanceMm(m_spinLineEndX, x1);
        writeDistanceMm(m_spinLineEndY, y1);

        emit singleLineParametersChanged(x0, y0, len, m_spinLineAngle->value(), x1, y1);
    };

    auto emitLineDraftFromEnd = [this] {
        const double x0 = readDistanceMm(m_spinLineStartX);
        const double y0 = readDistanceMm(m_spinLineStartY);
        const double x1 = readDistanceMm(m_spinLineEndX);
        const double y1 = readDistanceMm(m_spinLineEndY);
        const double dx = x1 - x0;
        const double dy = y1 - y0;
        const double len = std::hypot(dx, dy);
        double angDeg = std::atan2(dy, dx) * (180.0 / std::numbers::pi);
        if (angDeg < 0.0) angDeg += 360.0;

        QSignalBlocker bL(m_spinLineLength);
        QSignalBlocker bA(m_spinLineAngle);
        writeDistanceMm(m_spinLineLength, len);
        m_spinLineAngle->setValue(angDeg);

        emit singleLineParametersChanged(x0, y0, len, angDeg, x1, y1);
    };

    connect(m_spinLineStartX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitLineDraftFromPolar);
    connect(m_spinLineStartY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitLineDraftFromPolar);
    connect(m_spinLineLength, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitLineDraftFromPolar);
    connect(m_spinLineAngle,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitLineDraftFromPolar);
    connect(m_spinLineEndX,   QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitLineDraftFromEnd);
    connect(m_spinLineEndY,   QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitLineDraftFromEnd);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinLineStartX->installEventFilter(filter);
    m_spinLineStartY->installEventFilter(filter);
    m_spinLineLength->installEventFilter(filter);
    m_spinLineAngle->installEventFilter(filter);
    m_spinLineEndX->installEventFilter(filter);
    m_spinLineEndY->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel: Create Rectangle
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createRectanglePanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Rectangle Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinRectW = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinRectW, 0.1, 99999.0, 1.0, 100.0);

    m_spinRectH = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinRectH, 0.1, 99999.0, 1.0, 60.0);

    m_spinRectRadius = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinRectRadius, 0.0, 99999.0, 1.0, 0.0);

    m_spinRectX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinRectX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinRectY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinRectY, -99999.0, 99999.0, 1.0, 0.0);

    form->addRow(tr("Width :"), m_spinRectW);
    form->addRow(tr("Height :"), m_spinRectH);
    form->addRow(tr("Corner Radius :"), m_spinRectRadius);
    form->addRow(tr("Center X :"), m_spinRectX);
    form->addRow(tr("Center Y :"), m_spinRectY);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create rectangle with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createRectangleRequested(
            readDistanceMm(m_spinRectW), readDistanceMm(m_spinRectH),
            readDistanceMm(m_spinRectRadius), readDistanceMm(m_spinRectX), readDistanceMm(m_spinRectY)
        );
    });
    layout->addWidget(btnCreate);

    auto emitRectDraft = [this] {
        emit rectangleParametersChanged(
            readDistanceMm(m_spinRectW), readDistanceMm(m_spinRectH),
            readDistanceMm(m_spinRectRadius), readDistanceMm(m_spinRectX), readDistanceMm(m_spinRectY)
        );
    };
    connect(m_spinRectW, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitRectDraft);
    connect(m_spinRectH, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitRectDraft);
    connect(m_spinRectRadius, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitRectDraft);
    connect(m_spinRectX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitRectDraft);
    connect(m_spinRectY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitRectDraft);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinRectW->installEventFilter(filter);
    m_spinRectH->installEventFilter(filter);
    m_spinRectRadius->installEventFilter(filter);
    m_spinRectX->installEventFilter(filter);
    m_spinRectY->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 3: Create Circle
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createCirclePanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Circle Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinCircleR = new QDoubleSpinBox(grpBox);
    m_spinCircleR->setObjectName(QStringLiteral("spinCircleR"));
    registerDistanceSpin(m_spinCircleR, 0.1, 99999.0, 1.0, 25.0);

    m_spinCircleD = new QDoubleSpinBox(grpBox);
    m_spinCircleD->setObjectName(QStringLiteral("spinCircleD"));
    registerDistanceSpin(m_spinCircleD, 0.2, 99999.0 * 2.0, 1.0, 50.0);

    auto emitCircleDraft = [this] {
        emit circleParametersChanged(
            readDistanceMm(m_spinCircleR), readDistanceMm(m_spinCircleX), readDistanceMm(m_spinCircleY)
        );
    };

    connect(m_spinCircleR, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double r) {
        m_spinCircleD->blockSignals(true);
        m_spinCircleD->setValue(r * 2.0);
        m_spinCircleD->blockSignals(false);
    });

    connect(m_spinCircleD, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, emitCircleDraft](double d) {
        m_spinCircleR->blockSignals(true);
        m_spinCircleR->setValue(d * 0.5);
        m_spinCircleR->blockSignals(false);
        emitCircleDraft();
    });

    m_spinCircleX = new QDoubleSpinBox(grpBox);
    m_spinCircleX->setObjectName(QStringLiteral("spinCircleX"));
    registerDistanceSpin(m_spinCircleX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinCircleY = new QDoubleSpinBox(grpBox);
    m_spinCircleY->setObjectName(QStringLiteral("spinCircleY"));
    registerDistanceSpin(m_spinCircleY, -99999.0, 99999.0, 1.0, 0.0);

    form->addRow(tr("Radius :"), m_spinCircleR);
    form->addRow(tr("Diameter :"), m_spinCircleD);
    form->addRow(tr("Center X :"), m_spinCircleX);
    form->addRow(tr("Center Y :"), m_spinCircleY);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create circle with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createCircleRequested(readDistanceMm(m_spinCircleR), readDistanceMm(m_spinCircleX), readDistanceMm(m_spinCircleY));
    });
    layout->addWidget(btnCreate);

    connect(m_spinCircleR, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitCircleDraft);
    connect(m_spinCircleX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitCircleDraft);
    connect(m_spinCircleY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitCircleDraft);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinCircleR->installEventFilter(filter);
    m_spinCircleD->installEventFilter(filter);
    m_spinCircleX->installEventFilter(filter);
    m_spinCircleY->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 4: Create Ellipse
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createEllipsePanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Ellipse Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinEllipseRx = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinEllipseRx, 0.1, 99999.0, 1.0, 40.0);

    m_spinEllipseRy = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinEllipseRy, 0.1, 99999.0, 1.0, 20.0);

    m_spinEllipseX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinEllipseX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinEllipseY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinEllipseY, -99999.0, 99999.0, 1.0, 0.0);

    m_spinEllipseAngle = new QDoubleSpinBox(grpBox);
    m_spinEllipseAngle->setRange(-360.0, 360.0);
    m_spinEllipseAngle->setValue(0.0);
    m_spinEllipseAngle->setSuffix(QStringLiteral(" °"));

    form->addRow(tr("Radius X (Major) :"), m_spinEllipseRx);
    form->addRow(tr("Radius Y (Minor) :"), m_spinEllipseRy);
    form->addRow(tr("Center X :"), m_spinEllipseX);
    form->addRow(tr("Center Y :"), m_spinEllipseY);
    form->addRow(tr("Rotation Angle :"), m_spinEllipseAngle);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create ellipse with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createEllipseRequested(
            readDistanceMm(m_spinEllipseRx), readDistanceMm(m_spinEllipseRy),
            readDistanceMm(m_spinEllipseX), readDistanceMm(m_spinEllipseY),
            m_spinEllipseAngle->value()
        );
    });
    layout->addWidget(btnCreate);

    auto emitEllipseDraft = [this] {
        emit ellipseParametersChanged(
            readDistanceMm(m_spinEllipseRx), readDistanceMm(m_spinEllipseRy),
            readDistanceMm(m_spinEllipseX), readDistanceMm(m_spinEllipseY),
            m_spinEllipseAngle->value()
        );
    };
    connect(m_spinEllipseRx, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitEllipseDraft);
    connect(m_spinEllipseRy, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitEllipseDraft);
    connect(m_spinEllipseX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitEllipseDraft);
    connect(m_spinEllipseY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitEllipseDraft);
    connect(m_spinEllipseAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitEllipseDraft);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinEllipseRx->installEventFilter(filter);
    m_spinEllipseRy->installEventFilter(filter);
    m_spinEllipseX->installEventFilter(filter);
    m_spinEllipseY->installEventFilter(filter);
    m_spinEllipseAngle->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 5: Create Arc
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createArcPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpMode = new QGroupBox(tr("Arc Creation Mode"), widget);
    auto* layMode = new QVBoxLayout(grpMode);
    m_radArc3Points = new QRadioButton(tr("3 Points (Start, End, On-Arc)"), grpMode);
    m_radArcCenterRadius = new QRadioButton(tr("Center, Radius & Angles"), grpMode);
    m_radArc3Points->setChecked(true);
    layMode->addWidget(m_radArc3Points);
    layMode->addWidget(m_radArcCenterRadius);
    layout->addWidget(grpMode);

    connect(m_radArc3Points, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) emit arcModeChanged(0);
    });
    connect(m_radArcCenterRadius, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) emit arcModeChanged(1);
    });

    auto* grpBox = new QGroupBox(tr("Arc Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinArcRadius = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinArcRadius, 0.1, 99999.0, 1.0, 30.0);

    m_spinArcStartAngle = new QDoubleSpinBox(grpBox);
    m_spinArcStartAngle->setRange(0.0, 360.0);
    m_spinArcStartAngle->setValue(0.0);
    m_spinArcStartAngle->setSuffix(QStringLiteral(" °"));

    m_spinArcEndAngle = new QDoubleSpinBox(grpBox);
    m_spinArcEndAngle->setRange(0.0, 360.0);
    m_spinArcEndAngle->setValue(180.0);
    m_spinArcEndAngle->setSuffix(QStringLiteral(" °"));

    m_spinArcCx = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinArcCx, -99999.0, 99999.0, 1.0, 0.0);

    m_spinArcCy = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinArcCy, -99999.0, 99999.0, 1.0, 0.0);

    form->addRow(tr("Radius :"), m_spinArcRadius);
    form->addRow(tr("Start Angle :"), m_spinArcStartAngle);
    form->addRow(tr("End Angle :"), m_spinArcEndAngle);
    form->addRow(tr("Center X :"), m_spinArcCx);
    form->addRow(tr("Center Y :"), m_spinArcCy);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create arc with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createArcRequested(
            readDistanceMm(m_spinArcRadius), m_spinArcStartAngle->value(),
            m_spinArcEndAngle->value(), readDistanceMm(m_spinArcCx), readDistanceMm(m_spinArcCy)
        );
    });
    layout->addWidget(btnCreate);

    auto emitArcDraft = [this] {
        emit arcParametersChanged(
            readDistanceMm(m_spinArcRadius), m_spinArcStartAngle->value(),
            m_spinArcEndAngle->value(), readDistanceMm(m_spinArcCx), readDistanceMm(m_spinArcCy)
        );
    };
    connect(m_spinArcRadius, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitArcDraft);
    connect(m_spinArcStartAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitArcDraft);
    connect(m_spinArcEndAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitArcDraft);
    connect(m_spinArcCx, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitArcDraft);
    connect(m_spinArcCy, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitArcDraft);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinArcRadius->installEventFilter(filter);
    m_spinArcStartAngle->installEventFilter(filter);
    m_spinArcEndAngle->installEventFilter(filter);
    m_spinArcCx->installEventFilter(filter);
    m_spinArcCy->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 6: Create Polygon
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createPolygonPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Polygon Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinPolygonSides = new QSpinBox(grpBox);
    m_spinPolygonSides->setRange(3, 64);
    m_spinPolygonSides->setValue(5);

    m_spinPolygonRadius = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinPolygonRadius, 0.1, 99999.0, 1.0, 30.0);

    m_spinPolygonCx = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinPolygonCx, -99999.0, 99999.0, 1.0, 0.0);

    m_spinPolygonCy = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinPolygonCy, -99999.0, 99999.0, 1.0, 0.0);

    m_spinPolygonAngle = new QDoubleSpinBox(grpBox);
    m_spinPolygonAngle->setRange(-360.0, 360.0);
    m_spinPolygonAngle->setValue(0.0);
    m_spinPolygonAngle->setSuffix(QStringLiteral(" °"));

    form->addRow(tr("Number of Sides :"), m_spinPolygonSides);
    form->addRow(tr("Radius :"), m_spinPolygonRadius);
    form->addRow(tr("Center X :"), m_spinPolygonCx);
    form->addRow(tr("Center Y :"), m_spinPolygonCy);
    form->addRow(tr("Rotation Angle :"), m_spinPolygonAngle);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create polygon with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createPolygonRequested(
            static_cast<size_t>(m_spinPolygonSides->value()),
            readDistanceMm(m_spinPolygonRadius), readDistanceMm(m_spinPolygonCx),
            readDistanceMm(m_spinPolygonCy), m_spinPolygonAngle->value()
        );
    });
    layout->addWidget(btnCreate);

    auto emitPolygonDraft = [this] {
        emit polygonParametersChanged(
            static_cast<size_t>(m_spinPolygonSides->value()),
            readDistanceMm(m_spinPolygonRadius), readDistanceMm(m_spinPolygonCx),
            readDistanceMm(m_spinPolygonCy), m_spinPolygonAngle->value()
        );
        emit polygonSidesChanged(static_cast<size_t>(m_spinPolygonSides->value()));
    };
    connect(m_spinPolygonSides, QOverload<int>::of(&QSpinBox::valueChanged), this, emitPolygonDraft);
    connect(m_spinPolygonRadius, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitPolygonDraft);
    connect(m_spinPolygonCx, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitPolygonDraft);
    connect(m_spinPolygonCy, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitPolygonDraft);
    connect(m_spinPolygonAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitPolygonDraft);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinPolygonSides->installEventFilter(filter);
    m_spinPolygonRadius->installEventFilter(filter);
    m_spinPolygonCx->installEventFilter(filter);
    m_spinPolygonCy->installEventFilter(filter);
    m_spinPolygonAngle->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 7: Create Star
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createStarPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Star Parameters"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinStarPoints = new QSpinBox(grpBox);
    m_spinStarPoints->setRange(3, 64);
    m_spinStarPoints->setValue(5);

    m_spinStarOuterR = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinStarOuterR, 0.1, 99999.0, 1.0, 30.0);

    m_spinStarInnerR = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinStarInnerR, 0.1, 99999.0, 1.0, 15.0);

    m_spinStarCx = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinStarCx, -99999.0, 99999.0, 1.0, 0.0);

    m_spinStarCy = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinStarCy, -99999.0, 99999.0, 1.0, 0.0);

    m_spinStarAngle = new QDoubleSpinBox(grpBox);
    m_spinStarAngle->setRange(-360.0, 360.0);
    m_spinStarAngle->setValue(0.0);
    m_spinStarAngle->setSuffix(QStringLiteral(" °"));

    form->addRow(tr("Points :"), m_spinStarPoints);
    form->addRow(tr("Outer Radius :"), m_spinStarOuterR);
    form->addRow(tr("Inner Radius :"), m_spinStarInnerR);
    form->addRow(tr("Center X :"), m_spinStarCx);
    form->addRow(tr("Center Y :"), m_spinStarCy);
    form->addRow(tr("Rotation Angle :"), m_spinStarAngle);
    layout->addWidget(grpBox);

    auto* btnCreate = new QPushButton(tr("Create / Apply (Enter or Right-Click)"), widget);
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnCreate->setToolTip(tr("Create star with current parameters, or press Enter / Right-Click in viewport"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        emit createStarRequested(
            static_cast<size_t>(m_spinStarPoints->value()),
            readDistanceMm(m_spinStarOuterR), readDistanceMm(m_spinStarInnerR),
            readDistanceMm(m_spinStarCx), readDistanceMm(m_spinStarCy), m_spinStarAngle->value()
        );
    });
    layout->addWidget(btnCreate);

    auto emitStarDraft = [this] {
        const double outerR = readDistanceMm(m_spinStarOuterR);
        const double innerR = readDistanceMm(m_spinStarInnerR);
        emit starParametersChanged(
            static_cast<size_t>(m_spinStarPoints->value()),
            outerR, innerR,
            readDistanceMm(m_spinStarCx), readDistanceMm(m_spinStarCy),
            m_spinStarAngle->value()
        );
        emit starRatioChanged(static_cast<size_t>(m_spinStarPoints->value()), outerR > 0.0 ? (innerR / outerR) : 0.5);
    };
    connect(m_spinStarPoints, QOverload<int>::of(&QSpinBox::valueChanged), this, emitStarDraft);
    connect(m_spinStarOuterR, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitStarDraft);
    connect(m_spinStarInnerR, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitStarDraft);
    connect(m_spinStarCx, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitStarDraft);
    connect(m_spinStarCy, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitStarDraft);
    connect(m_spinStarAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, emitStarDraft);

    auto* filter = new EnterKeyFilter(btnCreate, widget);
    m_spinStarPoints->installEventFilter(filter);
    m_spinStarOuterR->installEventFilter(filter);
    m_spinStarInnerR->installEventFilter(filter);
    m_spinStarCx->installEventFilter(filter);
    m_spinStarCy->installEventFilter(filter);
    m_spinStarAngle->installEventFilter(filter);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 7: Create Polyline
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createPolylinePanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Point Coordinate Entry"), widget);
    auto* form = new QFormLayout(grpBox);

    m_spinPolylineX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinPolylineX, -99999.0, 99999.0, 1.0, 0.0);

    m_spinPolylineY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinPolylineY, -99999.0, 99999.0, 1.0, 0.0);

    form->addRow(tr("Next Point X :"), m_spinPolylineX);
    form->addRow(tr("Next Point Y :"), m_spinPolylineY);
    layout->addWidget(grpBox);

    auto* btnAddPt = new QPushButton(tr("Add Point (Enter)"), widget);
    auto* btnUndoPt = new QPushButton(tr("Undo Last Point (Backspace)"), widget);
    auto* btnCloseFinish = new QPushButton(tr("Close & Finish Path (C)"), widget);
    auto* btnFinishOpen = new QPushButton(tr("Finish Open Path (Right Click)"), widget);

    connect(btnAddPt, &QPushButton::clicked, this, [this] {
        emit addPolylinePointRequested(readDistanceMm(m_spinPolylineX), readDistanceMm(m_spinPolylineY));
    });
    connect(btnUndoPt, &QPushButton::clicked, this, [this] {
        emit undoPolylinePointRequested();
    });
    connect(btnCloseFinish, &QPushButton::clicked, this, [this] {
        emit finishPolylineRequested(true);
    });
    connect(btnFinishOpen, &QPushButton::clicked, this, [this] {
        emit finishPolylineRequested(false);
    });

    layout->addWidget(btnAddPt);
    layout->addWidget(btnUndoPt);
    layout->addWidget(btnCloseFinish);
    layout->addWidget(btnFinishOpen);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 8: Create Text
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createTextPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Text Typography"), widget);
    auto* form = new QFormLayout(grpBox);

    m_editTextInput = new QLineEdit(QStringLiteral("DegMill"), grpBox);

    m_comboFontType = new QComboBox(grpBox);
    m_comboFontType->addItems({
        tr("TrueType (System Outlines)"),
        tr("Single-Line Hershey Sans (Standard CNC)"),
        tr("Single-Line Hershey Serif (Classic CNC)"),
        tr("Single-Line Hershey Script (Cursive CNC)"),
        tr("Single-Line Smooth Arcs (G2/G3 Arcs)")
    });
    m_comboFontType->setCurrentIndex(0); // TrueType default

    m_comboFontFamily = new QFontComboBox(grpBox);
    m_comboFontFamily->setEnabled(true);

    connect(m_comboFontType, &QComboBox::currentIndexChanged, this, [this](int idx) {
        const bool isTTF = (idx == 0);
        m_comboFontFamily->setEnabled(isTTF);
        m_checkTextBold->setEnabled(isTTF);
        m_checkTextItalic->setEnabled(isTTF);
        emitTextPreview();
    });

    m_spinTextHeight = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinTextHeight, 1.0, 1000.0, 1.0, 20.0, SpinUnitKind::CoarseLength);

    m_spinTextTracking = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinTextTracking, -50.0, 100.0, 0.5, 0.0, SpinUnitKind::FineLength);
    m_spinTextTracking->setToolTip(tr("Extra tracking / spacing between characters"));

    m_checkTextBold = new QCheckBox(tr("Bold"), grpBox);
    m_checkTextItalic = new QCheckBox(tr("Italic"), grpBox);
    m_checkTextBold->setEnabled(true);
    m_checkTextItalic->setEnabled(true);

    m_spinTextX = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinTextX, -99999.0, 99999.0, 1.0, 0.0, SpinUnitKind::CoarseLength);

    m_spinTextY = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinTextY, -99999.0, 99999.0, 1.0, 0.0, SpinUnitKind::CoarseLength);

    connect(m_editTextInput, &QLineEdit::textChanged, this, &ToolSettingsDock::emitTextPreview);
    connect(m_comboFontFamily, &QFontComboBox::currentFontChanged, this, &ToolSettingsDock::emitTextPreview);
    connect(m_spinTextHeight, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolSettingsDock::emitTextPreview);
    connect(m_spinTextTracking, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolSettingsDock::emitTextPreview);
    connect(m_checkTextBold, &QCheckBox::toggled, this, &ToolSettingsDock::emitTextPreview);
    connect(m_checkTextItalic, &QCheckBox::toggled, this, &ToolSettingsDock::emitTextPreview);
    connect(m_spinTextX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolSettingsDock::emitTextPreview);
    connect(m_spinTextY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolSettingsDock::emitTextPreview);

    form->addRow(tr("Text :"), m_editTextInput);
    form->addRow(tr("Font Type :"), m_comboFontType);
    form->addRow(tr("TTF Family :"), m_comboFontFamily);
    form->addRow(tr("Height :"), m_spinTextHeight);
    form->addRow(tr("Tracking :"), m_spinTextTracking);
    form->addRow(m_checkTextBold);
    form->addRow(m_checkTextItalic);
    form->addRow(tr("Origin X :"), m_spinTextX);
    form->addRow(tr("Origin Y :"), m_spinTextY);
    layout->addWidget(grpBox);

    m_btnCreateText = new QPushButton(tr("Create Text Vectors"), widget);
    m_btnCreateText->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    connect(m_btnCreateText, &QPushButton::clicked, this, [this] {
        emit createTextRequested(
            m_editTextInput->text(),
            m_comboFontFamily->currentFont().family(),
            readDistanceMm(m_spinTextHeight),
            m_checkTextBold->isChecked(),
            m_checkTextItalic->isChecked(),
            readDistanceMm(m_spinTextX),
            readDistanceMm(m_spinTextY),
            m_comboFontType->currentIndex(),
            readDistanceMm(m_spinTextTracking),
            m_editingTextGroupId
        );
    });
    layout->addWidget(m_btnCreateText);
    connect(m_editTextInput, &QLineEdit::returnPressed, m_btnCreateText, &QPushButton::click);

    m_btnNewText = new QPushButton(tr("New Text (Clear Edit)"), widget);
    m_btnNewText->setStyleSheet(QStringLiteral("padding: 4px;"));
    m_btnNewText->setVisible(false);
    connect(m_btnNewText, &QPushButton::clicked, this, &ToolSettingsDock::cancelTextEdit);
    layout->addWidget(m_btnNewText);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 9: Offset Vectors
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createOffsetPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    // 1. Distance
    auto* grpDist = new QGroupBox(tr("Offset Distance"), widget);
    auto* vDist = new QVBoxLayout(grpDist);
    m_spinOffsetDist = new QDoubleSpinBox(grpDist);
    registerDistanceSpin(m_spinOffsetDist, 0.001, 99999.0, 1.0, 5.0, SpinUnitKind::CoarseLength);
    vDist->addWidget(m_spinOffsetDist);
    layout->addWidget(grpDist);

    // 2. Direction
    auto* grpDir = new QGroupBox(tr("Offset Direction"), widget);
    auto* vDir = new QVBoxLayout(grpDir);
    m_radioOffsetOut  = new QRadioButton(tr("Outwards / Right"), grpDir);
    m_radioOffsetIn   = new QRadioButton(tr("Inwards / Left"), grpDir);
    m_radioOffsetBoth = new QRadioButton(tr("Both Sides"), grpDir);
    m_radioOffsetOut->setChecked(true);
    vDir->addWidget(m_radioOffsetOut);
    vDir->addWidget(m_radioOffsetIn);
    vDir->addWidget(m_radioOffsetBoth);
    layout->addWidget(grpDir);

    // 3. Corner Types
    auto* grpCorner = new QGroupBox(tr("Corner Types"), widget);
    auto* vCorner = new QVBoxLayout(grpCorner);
    m_radioCornerRound = new QRadioButton(tr("Radiused (Round)"), grpCorner);
    m_radioCornerSharp = new QRadioButton(tr("Sharp (Miter)"), grpCorner);
    m_radioCornerBevel = new QRadioButton(tr("Bevelled (Chamfer)"), grpCorner);
    m_radioCornerRound->setChecked(true);
    vCorner->addWidget(m_radioCornerRound);
    vCorner->addWidget(m_radioCornerSharp);
    vCorner->addWidget(m_radioCornerBevel);
    auto* hSharp = new QHBoxLayout;
    auto* lblSharp = new QLabel(tr("Maximum sharp offset distance:"), grpCorner);
    m_spinOffsetSharpPercent = new QDoubleSpinBox(grpCorner);
    m_spinOffsetSharpPercent->setRange(0.0, 100.0);
    m_spinOffsetSharpPercent->setDecimals(1);
    m_spinOffsetSharpPercent->setValue(100.0);
    m_spinOffsetSharpPercent->setSuffix(QStringLiteral(" %"));
    hSharp->addWidget(lblSharp);
    hSharp->addWidget(m_spinOffsetSharpPercent);
    vCorner->addLayout(hSharp);

    // Curve offset tolerance (sagitta)
    auto* hTol = new QHBoxLayout;
    auto* lblTol = new QLabel(tr("Curve tolerance:"), grpCorner);
    m_spinOffsetCurveTolerance = new QDoubleSpinBox(grpCorner);
    registerDistanceSpin(m_spinOffsetCurveTolerance, 0.001, 1.0, 0.005, 0.010, SpinUnitKind::FineLength);
    hTol->addWidget(lblTol);
    hTol->addWidget(m_spinOffsetCurveTolerance);
    vCorner->addLayout(hTol);
    layout->addWidget(grpCorner);

    // 4. Vector Options
    auto* grpOpts = new QGroupBox(tr("Vector Options"), widget);
    auto* vOpts = new QVBoxLayout(grpOpts);
    m_checkOffsetDeleteOrig = new QCheckBox(tr("Delete original vectors"), grpOpts);
    m_checkOffsetDeleteOrig->setChecked(false);
    m_checkOffsetSelectNew = new QCheckBox(tr("Select new vectors"), grpOpts);
    m_checkOffsetSelectNew->setChecked(true);
    vOpts->addWidget(m_checkOffsetDeleteOrig);
    vOpts->addWidget(m_checkOffsetSelectNew);
    layout->addWidget(grpOpts);

    auto* btnApply = new QPushButton(tr("Offset Vectors (Enter)"), widget);
    btnApply->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    btnApply->setToolTip(tr("Apply offset to selected vectors (Press Enter or click)"));

    auto* enterFilter = new EnterKeyFilter(btnApply, this);
    m_spinOffsetDist->installEventFilter(enterFilter);
    m_spinOffsetSharpPercent->installEventFilter(enterFilter);
    m_spinOffsetCurveTolerance->installEventFilter(enterFilter);

    auto triggerPreview = [this] { emitOffsetPreview(); };
    connect(m_spinOffsetDist, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, triggerPreview);
    connect(m_spinOffsetSharpPercent, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, triggerPreview);
    connect(m_spinOffsetCurveTolerance, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, triggerPreview);
    connect(m_radioOffsetOut, &QRadioButton::toggled, this, triggerPreview);
    connect(m_radioOffsetIn, &QRadioButton::toggled, this, triggerPreview);
    connect(m_radioOffsetBoth, &QRadioButton::toggled, this, triggerPreview);
    connect(m_radioCornerRound, &QRadioButton::toggled, this, triggerPreview);
    connect(m_radioCornerSharp, &QRadioButton::toggled, this, triggerPreview);
    connect(m_radioCornerBevel, &QRadioButton::toggled, this, triggerPreview);

    connect(btnApply, &QPushButton::clicked, this, [this] {
        int dir = 0;
        if (m_radioOffsetIn->isChecked()) dir = 1;
        else if (m_radioOffsetBoth->isChecked()) dir = 2;

        int corner = 0;
        if (m_radioCornerSharp->isChecked()) corner = 1;
        else if (m_radioCornerBevel->isChecked()) corner = 2;

        emit applyOffsetRequested(
            readDistanceMm(m_spinOffsetDist),
            dir,
            corner,
            m_spinOffsetSharpPercent->value(),
            readDistanceMm(m_spinOffsetCurveTolerance),
            m_checkOffsetDeleteOrig->isChecked(),
            m_checkOffsetSelectNew->isChecked()
        );
    });
    layout->addWidget(btnApply);

    layout->addStretch();
    return widget;
}

void ToolSettingsDock::emitOffsetPreview() {
    if (!m_spinOffsetDist || !m_radioOffsetIn || !m_radioOffsetBoth || !m_radioCornerSharp || !m_radioCornerBevel || !m_spinOffsetSharpPercent || !m_spinOffsetCurveTolerance) {
        return;
    }
    int dir = 0;
    if (m_radioOffsetIn->isChecked()) dir = 1;
    else if (m_radioOffsetBoth->isChecked()) dir = 2;

    int corner = 0;
    if (m_radioCornerSharp->isChecked()) corner = 1;
    else if (m_radioCornerBevel->isChecked()) corner = 2;

    emit offsetParametersChanged(
        readDistanceMm(m_spinOffsetDist),
        dir,
        corner,
        m_spinOffsetSharpPercent->value(),
        readDistanceMm(m_spinOffsetCurveTolerance)
    );
}

// ---------------------------------------------------------------------------
// Panel 10: Fillet / Chamfer
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createFilletPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Fillet & Corner Treatment"), widget);
    auto* vBox = new QVBoxLayout(grpBox);

    auto* lblRadius = new QLabel(tr("Fillet Radius:"), grpBox);
    vBox->addWidget(lblRadius);

    m_spinFilletRadius = new QDoubleSpinBox(grpBox);
    registerDistanceSpin(m_spinFilletRadius, 0.1, 9999.0, 0.5, 5.0, SpinUnitKind::CoarseLength);
    vBox->addWidget(m_spinFilletRadius);

    auto* lblMode = new QLabel(tr("Fillet Type:"), grpBox);
    lblMode->setStyleSheet(QStringLiteral("font-weight: bold; margin-top: 6px;"));
    vBox->addWidget(lblMode);

    m_radioFilletRound    = new QRadioButton(tr("Fillet Arc (Normal)"), grpBox);
    m_radioFilletDogBone  = new QRadioButton(tr("Dog Bone (CNC Relief)"), grpBox);
    m_radioFilletTBone    = new QRadioButton(tr("T-Bone (Edge Relief)"), grpBox);
    m_radioFilletExternal = new QRadioButton(tr("External Arc"), grpBox);
    m_radioFilletExtend   = new QRadioButton(tr("Extend to Sharp Corner"), grpBox);
    m_radioFilletRound->setChecked(true);

    vBox->addWidget(m_radioFilletRound);
    vBox->addWidget(m_radioFilletDogBone);
    vBox->addWidget(m_radioFilletTBone);
    vBox->addWidget(m_radioFilletExternal);
    vBox->addWidget(m_radioFilletExtend);

    layout->addWidget(grpBox);

    auto currentFilletType = [this]() -> core::FilletType {
        if (m_radioFilletDogBone && m_radioFilletDogBone->isChecked()) return core::FilletType::DogBone;
        if (m_radioFilletTBone && m_radioFilletTBone->isChecked()) return core::FilletType::TBone;
        if (m_radioFilletExternal && m_radioFilletExternal->isChecked()) return core::FilletType::External;
        if (m_radioFilletExtend && m_radioFilletExtend->isChecked()) return core::FilletType::ExtendCorner;
        return core::FilletType::Round;
    };

    auto emitSettings = [this, currentFilletType] {
        const auto type = currentFilletType();
        m_spinFilletRadius->setEnabled(type != core::FilletType::ExtendCorner);
        emit filletSettingsChanged(readDistanceMm(m_spinFilletRadius), type);
    };
    connect(m_spinFilletRadius, qOverload<double>(&QDoubleSpinBox::valueChanged), this, emitSettings);
    connect(m_radioFilletRound, &QRadioButton::toggled, this, emitSettings);
    connect(m_radioFilletDogBone, &QRadioButton::toggled, this, emitSettings);
    connect(m_radioFilletTBone, &QRadioButton::toggled, this, emitSettings);
    connect(m_radioFilletExternal, &QRadioButton::toggled, this, emitSettings);
    connect(m_radioFilletExtend, &QRadioButton::toggled, this, emitSettings);

    auto* lblHint = new QLabel(tr("Click any corner in the 2D view to apply the selected corner modification."), widget);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("color: #FF8C00; font-size: 11px; margin: 4px 0px;"));
    layout->addWidget(lblHint);

    auto* btnApply = new QPushButton(tr("Apply to All Selected Corners"), widget);
    btnApply->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    connect(btnApply, &QPushButton::clicked, this, [this, currentFilletType] {
        emit applyFilletRequested(readDistanceMm(m_spinFilletRadius), currentFilletType());
    });
    layout->addWidget(btnApply);

    auto* btnCancel = new QPushButton(tr("Cancel"), widget);
    btnCancel->setStyleSheet(QStringLiteral("padding: 5px; background-color: #444;"));
    connect(btnCancel, &QPushButton::clicked, this, [this] {
        emit cancelFilletRequested();
    });
    layout->addWidget(btnCancel);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 11: Vector Doctor
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createVectorDoctorPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Vector Doctor"), widget);
    auto* vBox = new QVBoxLayout(grpBox);

    // Scope selection (CAD/CAM standard)
    auto* scopeGroup = new QGroupBox(tr("Scope"), grpBox);
    auto* scopeLayout = new QVBoxLayout(scopeGroup);
    m_radioDoctorAll = new QRadioButton(tr("All Visible Layers"), scopeGroup);
    m_radioDoctorLayer = new QRadioButton(tr("Active Layer Only"), scopeGroup);
    m_radioDoctorSelected = new QRadioButton(tr("Selected Vectors"), scopeGroup);
    m_radioDoctorAll->setChecked(true);
    scopeLayout->addWidget(m_radioDoctorAll);
    scopeLayout->addWidget(m_radioDoctorLayer);
    scopeLayout->addWidget(m_radioDoctorSelected);
    vBox->addWidget(scopeGroup);

    // Tolerance input
    auto* tolLayout = new QHBoxLayout();
    auto* lblTol = new QLabel(tr("Tolerance (mm):"), grpBox);
    m_spinDoctorTolerance = new QDoubleSpinBox(grpBox);
    m_spinDoctorTolerance->setRange(0.001, 10.0);
    m_spinDoctorTolerance->setDecimals(3);
    m_spinDoctorTolerance->setValue(0.020);
    m_spinDoctorTolerance->setSingleStep(0.005);
    tolLayout->addWidget(lblTol);
    tolLayout->addWidget(m_spinDoctorTolerance);
    vBox->addLayout(tolLayout);

    m_lblDoctorStatus = new QLabel(
        tr("Click 'Identify Issues' to diagnose open loops, duplicate vectors, coincident nodes, and self-intersections."),
        grpBox
    );
    m_lblDoctorStatus->setWordWrap(true);
    vBox->addWidget(m_lblDoctorStatus);

    auto* btnCheck = new QPushButton(tr("Identify Issues"), grpBox);
    auto* btnClose = new QPushButton(tr("Auto-Close Open Vectors"), grpBox);
    auto* btnClean = new QPushButton(tr("Clean Duplicate Nodes"), grpBox);
    auto* btnDelDups = new QPushButton(tr("Delete Duplicate Vectors"), grpBox);
    auto* btnClear = new QPushButton(tr("Clear Markers"), grpBox);

    auto getDoctorScope = [this]() -> DoctorScope {
        if (m_radioDoctorSelected && m_radioDoctorSelected->isChecked()) {
            return DoctorScope::Selected;
        }
        if (m_radioDoctorLayer && m_radioDoctorLayer->isChecked()) {
            return DoctorScope::ActiveLayer;
        }
        return DoctorScope::AllVisibleLayers;
    };

    connect(btnCheck, &QPushButton::clicked, this, [this, getDoctorScope] {
        const auto scope = getDoctorScope();
        const double tol = m_spinDoctorTolerance ? m_spinDoctorTolerance->value() : 0.02;
        emit runVectorDoctorRequested(scope, tol);
    });
    connect(btnClose, &QPushButton::clicked, this, [this, getDoctorScope] {
        const auto scope = getDoctorScope();
        const double tol = m_spinDoctorTolerance ? m_spinDoctorTolerance->value() : 0.02;
        emit fixOpenVectorsRequested(scope, tol);
    });
    connect(btnClean, &QPushButton::clicked, this, [this, getDoctorScope] {
        const auto scope = getDoctorScope();
        const double tol = m_spinDoctorTolerance ? m_spinDoctorTolerance->value() : 0.02;
        emit cleanDuplicateNodesRequested(scope, tol);
    });
    connect(btnDelDups, &QPushButton::clicked, this, [this, getDoctorScope] {
        const auto scope = getDoctorScope();
        const double tol = m_spinDoctorTolerance ? m_spinDoctorTolerance->value() : 0.02;
        emit deleteDuplicateVectorsRequested(scope, tol);
    });
    connect(btnClear, &QPushButton::clicked, this, &ToolSettingsDock::clearDoctorMarkersRequested);

    vBox->addWidget(btnCheck);
    vBox->addWidget(btnClose);
    vBox->addWidget(btnClean);
    vBox->addWidget(btnDelDups);
    vBox->addWidget(btnClear);
    layout->addWidget(grpBox);

    layout->addStretch();
    return widget;
}

void ToolSettingsDock::setDoctorReportStatus(size_t contours, size_t openContours, size_t duplicateNodes, size_t selfIntersections, size_t duplicateVectors) {
    if (!m_lblDoctorStatus) return;
    if (openContours == 0 && duplicateNodes == 0 && selfIntersections == 0 && duplicateVectors == 0) {
        m_lblDoctorStatus->setText(
            tr("<b style='color:#00e676;'>✓ All Contours Healthy!</b><br>"
                           "Checked %1 contours. No errors detected.")
            .arg(contours)
        );
    } else {
        m_lblDoctorStatus->setText(
            tr("<b>Diagnostics Report:</b><br>"
                           "• Checked: %1 contours<br>"
                           "<span style='color:#ff3d00;'>• Open Endpoints: %2</span><br>"
                           "<span style='color:#ffb300;'>• Duplicate Nodes: %3</span><br>"
                           "<span style='color:#00ff00;'>• Self-Intersections: %4</span><br>"
                           "<span style='color:#00e5ff;'>• Duplicate Vectors: %5</span><br><br>"
                           "<i>(Diagnostic wireframe markers highlighted on 2D view)</i>")
            .arg(contours).arg(openContours).arg(duplicateNodes).arg(selfIntersections).arg(duplicateVectors)
        );
    }
}

// ---------------------------------------------------------------------------
// Panel 12: Measurement Tool
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createMeasurePanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);

    auto* grpBox = new QGroupBox(tr("Measurement Results"), widget);
    auto* form = new QFormLayout(grpBox);

    m_lblMeasureDist  = new QLabel(QStringLiteral("—"), grpBox);
    m_lblMeasureAngle = new QLabel(QStringLiteral("—"), grpBox);
    m_lblMeasureDx    = new QLabel(QStringLiteral("—"), grpBox);
    m_lblMeasureDy    = new QLabel(QStringLiteral("—"), grpBox);

    form->addRow(tr("Distance :"), m_lblMeasureDist);
    form->addRow(tr("Angle :"), m_lblMeasureAngle);
    form->addRow(tr("dX :"), m_lblMeasureDx);
    form->addRow(tr("dY :"), m_lblMeasureDy);
    layout->addWidget(grpBox);

    layout->addStretch();
    return widget;
}

void ToolSettingsDock::updateSelectionInfo(const core::BoundingBox2D& bbox, size_t nodeCount, double totalLength, bool isClosed) {
    m_currentSelBbox = bbox;
    m_lastSelNodeCount = nodeCount;
    m_lastSelTotalLengthMm = totalLength;
    m_lastSelClosed = isClosed;

    if (!bbox.isValid || nodeCount == 0) {
        m_lblSelWidth->setText(QStringLiteral("—"));
        m_lblSelHeight->setText(QStringLiteral("—"));
        m_lblSelCenter->setText(QStringLiteral("—"));
        m_lblSelNodes->setText(QStringLiteral("—"));
        m_lblSelLength->setText(QStringLiteral("—"));
        m_lblSelClosed->setText(QStringLiteral("—"));
        if (m_stackedWidget->currentIndex() == 0) {
            showPanel(ActivePanel::Empty);
        }
        return;
    }

    if (m_emptyPanelIndex >= 0 && m_stackedWidget->currentIndex() == m_emptyPanelIndex) {
        m_stackedWidget->setCurrentIndex(0);
    }

    const double w = bbox.width();
    const double h = bbox.height();
    const double cx = bbox.center().x;
    const double cy = bbox.center().y;
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);

    m_lblSelWidth->setText(QString::number(core::AppSettings::mmToUnit(w, m_displayUnit), 'f', m_displayDecimals) + sfx);
    m_lblSelHeight->setText(QString::number(core::AppSettings::mmToUnit(h, m_displayUnit), 'f', m_displayDecimals) + sfx);
    m_lblSelCenter->setText(QStringLiteral("(%1, %2)")
        .arg(core::AppSettings::mmToUnit(cx, m_displayUnit), 0, 'f', m_displayDecimals)
        .arg(core::AppSettings::mmToUnit(cy, m_displayUnit), 0, 'f', m_displayDecimals));
    m_lblSelNodes->setText(tr("%1 nodes").arg(nodeCount));
    m_lblSelLength->setText(QString::number(core::AppSettings::mmToUnit(totalLength, m_displayUnit), 'f', m_displayDecimals) + sfx);
    m_lblSelClosed->setText(isClosed ? tr("Closed Loop") : tr("Open Vector"));

    // Update Transform panel inputs
    m_isUpdatingTransformUI = true;
    writeDistanceMm(m_spinTransWidth, w);
    writeDistanceMm(m_spinTransHeight, h);
    m_spinTransScaleX->setValue(100.0);
    m_spinTransScaleY->setValue(100.0);
    m_spinTransAngle->setValue(0.0);

    // Calculate Anchor coordinate
    int anchorIdx = 4;
    for (int i = 0; i < 9; ++i) {
        if (m_radAnchors[i] && m_radAnchors[i]->isChecked()) {
            anchorIdx = i;
            break;
        }
    }
    double ax = cx, ay = cy;
    switch (anchorIdx) {
        case 0: ax = bbox.minPoint.x; ay = bbox.maxPoint.y; break;
        case 1: ax = cx;              ay = bbox.maxPoint.y; break;
        case 2: ax = bbox.maxPoint.x; ay = bbox.maxPoint.y; break;
        case 3: ax = bbox.minPoint.x; ay = cy; break;
        case 4: ax = cx;              ay = cy; break;
        case 5: ax = bbox.maxPoint.x; ay = cy; break;
        case 6: ax = bbox.minPoint.x; ay = bbox.minPoint.y; break;
        case 7: ax = cx;              ay = bbox.minPoint.y; break;
        case 8: ax = bbox.maxPoint.x; ay = bbox.minPoint.y; break;
        default: ax = cx; ay = cy; break;
    }
    writeDistanceMm(m_spinTransPosX, ax);
    writeDistanceMm(m_spinTransPosY, ay);
    writeDistanceMm(m_spinTransPivotX, cx);
    writeDistanceMm(m_spinTransPivotY, cy);
    m_isUpdatingTransformUI = false;
    emit clearTransformPreviewRequested();
}

void ToolSettingsDock::updateNodeInfo(size_t nodeIndex, const core::Point2D& pt, core::NodeType type) {
    m_lblNodeIndex->setText(QStringLiteral("# %1").arg(nodeIndex + 1));
    m_spinNodeX->blockSignals(true);
    m_spinNodeY->blockSignals(true);
    writeDistanceMm(m_spinNodeX, pt.x);
    writeDistanceMm(m_spinNodeY, pt.y);
    m_spinNodeX->blockSignals(false);
    m_spinNodeY->blockSignals(false);

    m_comboNodeType->blockSignals(true);
    if (type == core::NodeType::Symmetric) {
        m_comboNodeType->setCurrentIndex(2);
    } else if (type == core::NodeType::Smooth) {
        m_comboNodeType->setCurrentIndex(1);
    } else {
        m_comboNodeType->setCurrentIndex(0);
    }
    m_comboNodeType->blockSignals(false);
}

void ToolSettingsDock::setNodeEditDirectionArrowsVisible(bool show) {
    if (!m_chkNodeEditDirectionArrows) return;
    QSignalBlocker blocker(m_chkNodeEditDirectionArrows);
    m_chkNodeEditDirectionArrows->setChecked(show);
}

bool ToolSettingsDock::isNodeEditDirectionArrowsVisible() const noexcept {
    return m_chkNodeEditDirectionArrows ? m_chkNodeEditDirectionArrows->isChecked() : true;
}

void ToolSettingsDock::updateMeasurement(const core::Point2D& p1, const core::Point2D& p2) {
    const double dx = p2.x - p1.x;
    const double dy = p2.y - p1.y;
    const double dist = std::hypot(dx, dy);
    const double angle = std::atan2(dy, dx) * (180.0 / std::numbers::pi);
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);

    m_lblMeasureDist->setText(QString::number(core::AppSettings::mmToUnit(dist, m_displayUnit), 'f', m_displayDecimals) + sfx);
    m_lblMeasureAngle->setText(QStringLiteral("%1 °").arg(angle, 0, 'f', 2));
    m_lblMeasureDx->setText(QString::number(core::AppSettings::mmToUnit(dx, m_displayUnit), 'f', m_displayDecimals) + sfx);
    m_lblMeasureDy->setText(QString::number(core::AppSettings::mmToUnit(dy, m_displayUnit), 'f', m_displayDecimals) + sfx);
}

void ToolSettingsDock::updatePivot(const core::Point2D& pt) {
    if (m_isUpdatingTransformUI) return;
    m_isUpdatingTransformUI = true;
    if (m_spinTransPivotX) writeDistanceMm(m_spinTransPivotX, pt.x);
    if (m_spinTransPivotY) writeDistanceMm(m_spinTransPivotY, pt.y);
    m_isUpdatingTransformUI = false;
}

QWidget* ToolSettingsDock::createSplineVectorsPanel() {
    auto* panel = new QWidget();
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    auto* title = new QLabel(tr("Spline Vectors"), panel);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    title->setFont(titleFont);
    layout->addWidget(title);

    // Group 1: Settings
    auto* grpSettings = new QGroupBox(tr("Settings"), panel);
    auto* laySettings = new QVBoxLayout(grpSettings);

    auto* formTolerance = new QFormLayout();
    m_spinSplineTolerance = new QDoubleSpinBox(grpSettings);
    registerDistanceSpin(m_spinSplineTolerance, 0.001, 10.0, 0.005, 0.010, SpinUnitKind::FineLength);
    formTolerance->addRow(tr("Tolerance:"), m_spinSplineTolerance);
    laySettings->addLayout(formTolerance);

    m_radioSplineIgnoreStraight = new QRadioButton(tr("Ignore straight spans"), grpSettings);
    m_radioSplinePreserveStraight = new QRadioButton(tr("Preserve straight spans"), grpSettings);
    m_radioSplinePreserveStraight->setChecked(true);

    auto* btnGroup = new QButtonGroup(grpSettings);
    btnGroup->addButton(m_radioSplineIgnoreStraight);
    btnGroup->addButton(m_radioSplinePreserveStraight);

    laySettings->addWidget(m_radioSplineIgnoreStraight);
    laySettings->addWidget(m_radioSplinePreserveStraight);

    auto* grpKeepLines = new QWidget(grpSettings);
    auto* formKeepLines = new QFormLayout(grpKeepLines);
    formKeepLines->setContentsMargins(16, 2, 0, 2);
    m_spinSplineKeepLength = new QDoubleSpinBox(grpKeepLines);
    registerDistanceSpin(m_spinSplineKeepLength, 0.1, 1000.0, 0.5, 5.0, SpinUnitKind::CoarseLength);
    formKeepLines->addRow(tr("Keep lines longer than:"), m_spinSplineKeepLength);
    laySettings->addWidget(grpKeepLines);

    connect(m_radioSplinePreserveStraight, &QRadioButton::toggled, grpKeepLines, &QWidget::setEnabled);

    layout->addWidget(grpSettings);

    // Group 2: Selected Vectors Information
    auto* grpInfo = new QGroupBox(tr("Selected Vectors Information"), panel);
    auto* formInfo = new QFormLayout(grpInfo);

    m_lblSplineLines = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblSplineBeziers = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblSplineArcs = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblSplineTotalSpans = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblSplinePoints = new QLabel(QStringLiteral("0"), grpInfo);

    formInfo->addRow(tr("Lines:"), m_lblSplineLines);
    formInfo->addRow(tr("Beziers:"), m_lblSplineBeziers);
    formInfo->addRow(tr("Arcs:"), m_lblSplineArcs);
    formInfo->addRow(tr("Total spans:"), m_lblSplineTotalSpans);
    formInfo->addRow(tr("Points:"), m_lblSplinePoints);

    layout->addWidget(grpInfo);

    // Action Button
    auto* btnSpline = new QPushButton(tr("Spline"), panel);
    btnSpline->setStyleSheet(QStringLiteral("QPushButton { background-color: #D97724; color: white; font-weight: bold; padding: 6px; border-radius: 3px; } QPushButton:hover { background-color: #FF8C00; }"));
    layout->addWidget(btnSpline);

    connect(btnSpline, &QPushButton::clicked, this, [this]() {
        const double tol = m_spinSplineTolerance ? readDistanceMm(m_spinSplineTolerance) : 0.01;
        const bool preserve = m_radioSplinePreserveStraight ? m_radioSplinePreserveStraight->isChecked() : true;
        const double minLen = m_spinSplineKeepLength ? readDistanceMm(m_spinSplineKeepLength) : 5.0;
        emit applySplineVectorsRequested(tol, preserve, minLen);
    });

    layout->addStretch();
    return panel;
}

void ToolSettingsDock::updateSplineVectorInfo(size_t lines, size_t beziers, size_t arcs, size_t totalSpans, size_t points) {
    if (m_lblSplineLines) m_lblSplineLines->setText(QString::number(lines));
    if (m_lblSplineBeziers) m_lblSplineBeziers->setText(QString::number(beziers));
    if (m_lblSplineArcs) m_lblSplineArcs->setText(QString::number(arcs));
    if (m_lblSplineTotalSpans) m_lblSplineTotalSpans->setText(QString::number(totalSpans));
    if (m_lblSplinePoints) m_lblSplinePoints->setText(QString::number(points));
}

// ---------------------------------------------------------------------------
// Panel 15: Mirror Vectors (Mirror Vectors Spec)
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createMirrorVectorsPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    // Section 1: 2-Column Reflection Grid (Vertical & Horizontal)
    auto* grpReflect = new QGroupBox(tr("Mirror Direction"), widget);
    auto* reflectMainLayout = new QVBoxLayout(grpReflect);
    reflectMainLayout->setContentsMargins(6, 6, 6, 6);
    reflectMainLayout->setSpacing(6);

    auto* colsLayout = new QHBoxLayout();
    colsLayout->setSpacing(8);

    // Left Column: Vertical
    auto* colVertLayout = new QVBoxLayout();
    colVertLayout->setSpacing(4);

    const QString headerStyle = m_isLight
        ? QStringLiteral("background-color: #E2E8F0; color: #1E293B; font-weight: bold; padding: 4px; border-radius: 3px;")
        : QStringLiteral("background-color: #383838; color: #ffffff; font-weight: bold; padding: 4px; border-radius: 3px;");

    m_lblVertHeader = new QLabel(tr("Vertical"), grpReflect);
    m_lblVertHeader->setAlignment(Qt::AlignCenter);
    m_lblVertHeader->setStyleSheet(headerStyle);
    colVertLayout->addWidget(m_lblVertHeader);

    auto makeMirrorBtn = [this, grpReflect](const QString& iconPath, const QString& text, MirrorMode mode) {
        auto* btn = new QPushButton(ThemeIcon::get(iconPath, m_isLight), text, grpReflect);
        btn->setProperty("iconPath", iconPath);
        btn->setIconSize(QSize(20, 20));
        btn->setStyleSheet(QStringLiteral("text-align: left; padding: 5px 8px; font-weight: 500;"));
        connect(btn, &QPushButton::clicked, this, [this, mode]() {
            const bool copy = m_chkMirrorCopy ? m_chkMirrorCopy->isChecked() : true;
            const bool join = m_chkMirrorJoin ? m_chkMirrorJoin->isChecked() : false;
            emit mirrorRequested(mode, copy, join);
            emit mirrorPreviewRequested(false, mode, copy);
        });
        btn->installEventFilter(new ButtonHoverFilter([this, mode](bool enter) {
            const bool copy = m_chkMirrorCopy ? m_chkMirrorCopy->isChecked() : true;
            emit mirrorPreviewRequested(enter, mode, copy);
        }, btn));
        return btn;
    };

    auto* btnTop     = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-top.svg"),             tr("Top"),    MirrorMode::Top);
    auto* btnCenterV = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-center-v.svg"),        tr("Center"), MirrorMode::CenterV);
    auto* btnBottom  = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-bottom.svg"),          tr("Bottom"), MirrorMode::Bottom);

    colVertLayout->addWidget(btnTop);
    colVertLayout->addWidget(btnCenterV);
    colVertLayout->addWidget(btnBottom);
    colsLayout->addLayout(colVertLayout);

    // Right Column: Horizontal
    auto* colHorizLayout = new QVBoxLayout();
    colHorizLayout->setSpacing(4);

    m_lblHorizHeader = new QLabel(tr("Horizontal"), grpReflect);
    m_lblHorizHeader->setAlignment(Qt::AlignCenter);
    m_lblHorizHeader->setStyleSheet(headerStyle);
    colHorizLayout->addWidget(m_lblHorizHeader);

    auto* btnLeft    = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-left.svg"),            tr("Left"),   MirrorMode::Left);
    auto* btnCenterH = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-center-h.svg"),       tr("Center"), MirrorMode::CenterH);
    auto* btnRight   = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-right.svg"),           tr("Right"),  MirrorMode::Right);

    colHorizLayout->addWidget(btnLeft);
    colHorizLayout->addWidget(btnCenterH);
    colHorizLayout->addWidget(btnRight);
    colsLayout->addLayout(colHorizLayout);

    reflectMainLayout->addLayout(colsLayout);

    // Section 2: Model Centered Reflection (Sobre o modelo / Através do modelo)
    auto* modelRow = new QHBoxLayout();
    modelRow->setSpacing(6);
    auto* btnModelH = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-model-h.svg"), tr("Over Model (H)"), MirrorMode::ModelCenterH);
    btnModelH->setToolTip(tr("Mirror across model horizontal centerline"));
    auto* btnModelV = makeMirrorBtn(QStringLiteral(":/icons/icons/vectors/mirror-model-v.svg"), tr("Across Model (V)"), MirrorMode::ModelCenterV);
    btnModelV->setToolTip(tr("Mirror across model vertical centerline"));
    modelRow->addWidget(btnModelH);
    modelRow->addWidget(btnModelV);
    reflectMainLayout->addLayout(modelRow);

    // Section 3: Across Line
    auto* btnAcrossLine = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/join-line.svg"), m_isLight),
                                          tr("Across Selected Line"), grpReflect);
    btnAcrossLine->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/join-line.svg"));
    btnAcrossLine->setIconSize(QSize(20, 20));
    btnAcrossLine->setToolTip(tr("Mirror across a selected 2-point guide line"));
    btnAcrossLine->setStyleSheet(QStringLiteral("text-align: center; padding: 6px 8px; font-weight: 500;"));
    connect(btnAcrossLine, &QPushButton::clicked, this, [this]() {
        const bool copy = m_chkMirrorCopy ? m_chkMirrorCopy->isChecked() : true;
        const bool join = m_chkMirrorJoin ? m_chkMirrorJoin->isChecked() : false;
        emit mirrorAcrossLineRequested(copy, join);
    });
    reflectMainLayout->addWidget(btnAcrossLine);

    layout->addWidget(grpReflect);

    // Section 4: Options
    auto* grpOptions = new QGroupBox(tr("Options"), widget);
    auto* optLayout = new QVBoxLayout(grpOptions);
    optLayout->setContentsMargins(6, 6, 6, 6);
    optLayout->setSpacing(6);

    m_chkMirrorCopy = new QCheckBox(tr("Copy original vectors (Ctrl)"), grpOptions);
    m_chkMirrorCopy->setChecked(true);
    m_chkMirrorCopy->setToolTip(tr("Keep the original vectors and create mirrored duplicates"));

    m_chkMirrorJoin = new QCheckBox(tr("Join mirrored vectors"), grpOptions);
    m_chkMirrorJoin->setChecked(false);
    m_chkMirrorJoin->setToolTip(tr("Automatically join coincident nodes between original and mirrored vectors"));

    optLayout->addWidget(m_chkMirrorCopy);
    optLayout->addWidget(m_chkMirrorJoin);

    layout->addWidget(grpOptions);

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 16: Clip Vectors to Boundary (CAD/CAM Spec)
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createClipBoundaryPanel() {
    auto* widget = new QWidget(this);
    auto* layout = new QVBoxLayout(widget);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    auto* grpMode = new QGroupBox(tr("Clipping Mode"), widget);
    auto* modeLayout = new QVBoxLayout(grpMode);
    modeLayout->setContentsMargins(6, 6, 6, 6);
    modeLayout->setSpacing(6);

    m_rbClipInside = new QRadioButton(tr("Keep Inside Boundary (Crop)"), grpMode);
    m_rbClipInside->setChecked(true);
    m_rbClipInside->setToolTip(tr("Keeps all geometry located inside the boundary and discards the rest"));

    m_rbClipOutside = new QRadioButton(tr("Keep Outside Boundary (Punch)"), grpMode);
    m_rbClipOutside->setToolTip(tr("Keeps all geometry located outside the boundary and discards the inside"));

    auto* btnGrp = new QButtonGroup(grpMode);
    btnGrp->addButton(m_rbClipInside);
    btnGrp->addButton(m_rbClipOutside);

    modeLayout->addWidget(m_rbClipInside);
    modeLayout->addWidget(m_rbClipOutside);
    layout->addWidget(grpMode);

    auto* grpOptions = new QGroupBox(tr("Options"), widget);
    auto* optLayout = new QVBoxLayout(grpOptions);
    optLayout->setContentsMargins(6, 6, 6, 6);
    optLayout->setSpacing(6);

    m_chkClipDeleteBoundary = new QCheckBox(tr("Delete clipping boundary vector"), grpOptions);
    m_chkClipDeleteBoundary->setChecked(false);
    m_chkClipDeleteBoundary->setToolTip(tr("Removes the boundary vector after clipping is complete"));
    optLayout->addWidget(m_chkClipDeleteBoundary);
    layout->addWidget(grpOptions);

    auto* btnClip = new QPushButton(QIcon(QStringLiteral(":/icons/icons/vectors/vector-clip.svg")), tr("Clip Vectors"), widget);
    btnClip->setIconSize(QSize(20, 20));
    btnClip->setStyleSheet(QStringLiteral("QPushButton { background-color: #D97724; color: white; font-weight: bold; padding: 6px; border-radius: 3px; } QPushButton:hover { background-color: #FF8C00; }"));
    layout->addWidget(btnClip);

    connect(btnClip, &QPushButton::clicked, this, [this]() {
        const bool keepInside = m_rbClipInside ? m_rbClipInside->isChecked() : true;
        const bool deleteBoundary = m_chkClipDeleteBoundary ? m_chkClipDeleteBoundary->isChecked() : false;
        emit clipBoundaryRequested(keepInside, deleteBoundary);
    });

    layout->addStretch();
    return widget;
}

// ---------------------------------------------------------------------------
// Panel 17: Fit Arcs to Vectors (Fit Arcs Spec)
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createFitArcsVectorsPanel() {
    auto* panel = new QWidget();
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    auto* title = new QLabel(tr("Fit Arcs to Vectors"), panel);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    title->setFont(titleFont);
    layout->addWidget(title);

    // Group 1: Settings
    auto* grpSettings = new QGroupBox(tr("Settings"), panel);
    auto* laySettings = new QVBoxLayout(grpSettings);

    auto* formTolerance = new QFormLayout();
    m_spinFitArcsTolerance = new QDoubleSpinBox(grpSettings);
    registerDistanceSpin(m_spinFitArcsTolerance, 0.001, 10.0, 0.005, 0.010, SpinUnitKind::FineLength);
    formTolerance->addRow(tr("Tolerance:"), m_spinFitArcsTolerance);
    laySettings->addLayout(formTolerance);

    m_chkFitArcsPreserveCorners = new QCheckBox(tr("Preserve sharp corners"), grpSettings);
    m_chkFitArcsPreserveCorners->setChecked(true);
    laySettings->addWidget(m_chkFitArcsPreserveCorners);

    auto* grpCornerAngle = new QWidget(grpSettings);
    auto* formCornerAngle = new QFormLayout(grpCornerAngle);
    formCornerAngle->setContentsMargins(16, 2, 0, 2);
    m_spinFitArcsCornerAngle = new QDoubleSpinBox(grpCornerAngle);
    m_spinFitArcsCornerAngle->setRange(1.0, 179.0);
    m_spinFitArcsCornerAngle->setDecimals(1);
    m_spinFitArcsCornerAngle->setSingleStep(5.0);
    m_spinFitArcsCornerAngle->setValue(30.0);
    m_spinFitArcsCornerAngle->setSuffix(QStringLiteral("°"));
    formCornerAngle->addRow(tr("Corner angle threshold:"), m_spinFitArcsCornerAngle);
    laySettings->addWidget(grpCornerAngle);

    connect(m_chkFitArcsPreserveCorners, &QCheckBox::toggled, grpCornerAngle, &QWidget::setEnabled);

    layout->addWidget(grpSettings);

    // Group 2: Selected Vectors Information
    auto* grpInfo = new QGroupBox(tr("Selected Vectors Information"), panel);
    auto* formInfo = new QFormLayout(grpInfo);

    m_lblFitArcsLines = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblFitArcsBeziers = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblFitArcsArcs = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblFitArcsTotalSpans = new QLabel(QStringLiteral("0"), grpInfo);
    m_lblFitArcsPoints = new QLabel(QStringLiteral("0"), grpInfo);

    formInfo->addRow(tr("Lines:"), m_lblFitArcsLines);
    formInfo->addRow(tr("Beziers:"), m_lblFitArcsBeziers);
    formInfo->addRow(tr("Arcs:"), m_lblFitArcsArcs);
    formInfo->addRow(tr("Total spans:"), m_lblFitArcsTotalSpans);
    formInfo->addRow(tr("Points:"), m_lblFitArcsPoints);

    m_lblFitArcsSummary = new QLabel(grpInfo);
    m_lblFitArcsSummary->setWordWrap(true);
    m_lblFitArcsSummary->setStyleSheet(QStringLiteral("color: #4CAF50; font-weight: bold; margin-top: 4px;"));
    formInfo->addRow(m_lblFitArcsSummary);

    layout->addWidget(grpInfo);

    // Action Button
    auto* btnFitArcs = new QPushButton(QIcon(QStringLiteral(":/icons/icons/vectors/vector-fit-arcs.svg")), tr("Fit Arcs"), panel);
    btnFitArcs->setIconSize(QSize(20, 20));
    btnFitArcs->setStyleSheet(QStringLiteral("QPushButton { background-color: #D97724; color: white; font-weight: bold; padding: 6px; border-radius: 3px; } QPushButton:hover { background-color: #FF8C00; }"));
    layout->addWidget(btnFitArcs);

    connect(btnFitArcs, &QPushButton::clicked, this, [this]() {
        const double tol = m_spinFitArcsTolerance ? readDistanceMm(m_spinFitArcsTolerance) : 0.010;
        const bool preserve = m_chkFitArcsPreserveCorners ? m_chkFitArcsPreserveCorners->isChecked() : true;
        const double angle = m_spinFitArcsCornerAngle ? m_spinFitArcsCornerAngle->value() : 30.0;
        emit applyFitArcsRequested(tol, preserve, angle);
    });

    layout->addStretch();
    return panel;
}

void ToolSettingsDock::updateFitArcsVectorInfo(size_t lines, size_t beziers, size_t arcs, size_t totalSpans, size_t points) {
    if (m_lblFitArcsLines) m_lblFitArcsLines->setText(QString::number(lines));
    if (m_lblFitArcsBeziers) m_lblFitArcsBeziers->setText(QString::number(beziers));
    if (m_lblFitArcsArcs) m_lblFitArcsArcs->setText(QString::number(arcs));
    if (m_lblFitArcsTotalSpans) m_lblFitArcsTotalSpans->setText(QString::number(totalSpans));
    if (m_lblFitArcsPoints) m_lblFitArcsPoints->setText(QString::number(points));
}

void ToolSettingsDock::setFitArcsSummary(const QString& summary) {
    if (m_lblFitArcsSummary) {
        m_lblFitArcsSummary->setText(summary);
    }
}

QWidget* ToolSettingsDock::createNestingPanel() {
    auto* panel = new QWidget();
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    auto* title = new QLabel(tr("Nest Vectors"), panel);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    title->setFont(titleFont);
    layout->addWidget(title);

    // Group 1: Sheet / Boundary Container
    auto* grpSheet = new QGroupBox(tr("Sheet / Boundary Container"), panel);
    auto* laySheet = new QVBoxLayout(grpSheet);

    m_radNestSheetModel = new QRadioButton(tr("Model / Custom Sheet Dimensions"), grpSheet);
    m_radNestSelectedVector = new QRadioButton(tr("Within Container Vector"), grpSheet);
    m_radNestSheetModel->setChecked(true);
    laySheet->addWidget(m_radNestSheetModel);
    laySheet->addWidget(m_radNestSelectedVector);

    m_widgetNestDimensions = new QWidget(grpSheet);
    auto* formDims = new QFormLayout(m_widgetNestDimensions);
    formDims->setContentsMargins(16, 4, 0, 4);

    m_spinNestSheetW = new QDoubleSpinBox(m_widgetNestDimensions);
    registerDistanceSpin(m_spinNestSheetW, 1.0, 100000.0, 5.0, 1000.0, SpinUnitKind::CoarseLength);
    formDims->addRow(tr("Sheet Width (X):"), m_spinNestSheetW);

    m_spinNestSheetH = new QDoubleSpinBox(m_widgetNestDimensions);
    registerDistanceSpin(m_spinNestSheetH, 1.0, 100000.0, 5.0, 500.0, SpinUnitKind::CoarseLength);
    formDims->addRow(tr("Sheet Height (Y):"), m_spinNestSheetH);

    m_btnNestUseModelDims = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/align-center-stock.svg"), m_isLight),
                                            tr("Use Model Stock Dimensions"), m_widgetNestDimensions);
    m_btnNestUseModelDims->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/align-center-stock.svg"));
    formDims->addRow(m_btnNestUseModelDims);
    laySheet->addWidget(m_widgetNestDimensions);

    // Dedicated Container Vector Selection widget
    auto* widgetContainer = new QWidget(grpSheet);
    auto* layContainer = new QVBoxLayout(widgetContainer);
    layContainer->setContentsMargins(16, 4, 0, 4);

    auto* layContBtns = new QHBoxLayout();
    m_btnPickContainer = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/view/tool-select.svg"), m_isLight),
                                         tr("Set Selected as Container"), widgetContainer);
    m_btnPickContainer->setProperty("iconPath", QStringLiteral(":/icons/icons/view/tool-select.svg"));
    m_btnClearContainer = new QPushButton(tr("Clear"), widgetContainer);
    m_btnClearContainer->setEnabled(false);
    layContBtns->addWidget(m_btnPickContainer);
    layContBtns->addWidget(m_btnClearContainer);
    layContainer->addLayout(layContBtns);

    m_lblContainerDetails = new QLabel(tr("No container chosen"), widgetContainer);
    m_lblContainerDetails->setStyleSheet(QStringLiteral("color: #888; font-style: italic;"));
    layContainer->addWidget(m_lblContainerDetails);

    widgetContainer->setVisible(false);
    laySheet->addWidget(widgetContainer);

    connect(m_radNestSelectedVector, &QRadioButton::toggled, this, [this, widgetContainer](bool isContainer) {
        if (m_widgetNestDimensions) m_widgetNestDimensions->setVisible(!isContainer);
        widgetContainer->setVisible(isContainer);
    });

    connect(m_btnPickContainer, &QPushButton::clicked, this, [this]() {
        emit pickContainerVectorRequested();
    });

    connect(m_btnClearContainer, &QPushButton::clicked, this, [this]() {
        clearPickedContainerVector();
    });

    connect(m_btnNestUseModelDims, &QPushButton::clicked, this, [this]() {
        emit requestModelDimensionsForNesting();
    });

    layout->addWidget(grpSheet);

    // Group 2: Clearances & Spacing
    auto* grpSpacing = new QGroupBox(tr("Clearances & Margins"), panel);
    auto* formSpacing = new QFormLayout(grpSpacing);

    m_spinNestClearance = new QDoubleSpinBox(grpSpacing);
    registerDistanceSpin(m_spinNestClearance, 0.0, 500.0, 0.5, 6.0, SpinUnitKind::CoarseLength);
    formSpacing->addRow(tr("Part Clearance:"), m_spinNestClearance);

    m_spinNestMargin = new QDoubleSpinBox(grpSpacing);
    registerDistanceSpin(m_spinNestMargin, 0.0, 500.0, 1.0, 10.0, SpinUnitKind::CoarseLength);
    formSpacing->addRow(tr("Border Margin:"), m_spinNestMargin);

    layout->addWidget(grpSpacing);

    // Group 3: Part Rotations
    auto* grpRotations = new QGroupBox(tr("Part Rotations"), panel);
    auto* formRotations = new QFormLayout(grpRotations);

    m_checkAllowRotation = new QCheckBox(tr("Allow Part Rotation"), grpRotations);
    m_checkAllowRotation->setChecked(true);

    m_spinNestRotationStep = new QDoubleSpinBox(grpRotations);
    m_spinNestRotationStep->setRange(1.0, 180.0);
    m_spinNestRotationStep->setDecimals(1);
    m_spinNestRotationStep->setValue(45.0); // Default 45° per user request
    m_spinNestRotationStep->setSuffix(QStringLiteral("°"));
    m_spinNestRotationStep->setToolTip(tr("Rotation step in degrees (e.g. 45° tests 0°, 45°, 90°, 135°...)"));

    m_lblNestRotationWarning = new QLabel(tr("⚠️ Step < 10° tests 36+ angles per part and may take longer to compute."), grpRotations);
    m_lblNestRotationWarning->setStyleSheet(QStringLiteral("color: #d97706; font-size: 11px; font-weight: bold;"));
    m_lblNestRotationWarning->setWordWrap(true);
    m_lblNestRotationWarning->setVisible(false);

    auto updateRotWarning = [this]() {
        const bool allow = m_checkAllowRotation && m_checkAllowRotation->isChecked();
        const double step = m_spinNestRotationStep ? m_spinNestRotationStep->value() : 45.0;
        if (m_lblNestRotationWarning) {
            m_lblNestRotationWarning->setVisible(allow && step < 10.0);
        }
    };

    connect(m_spinNestRotationStep, &QDoubleSpinBox::valueChanged, this, [updateRotWarning](double) {
        updateRotWarning();
    });

    connect(m_checkAllowRotation, &QCheckBox::toggled, this, [this, updateRotWarning](bool allow) {
        if (m_spinNestRotationStep) {
            m_spinNestRotationStep->setEnabled(allow);
        }
        updateRotWarning();
    });

    m_chkAllowMirroring = new QCheckBox(tr("Allow Part Mirroring (Flip)"), grpRotations);
    m_chkAllowMirroring->setToolTip(tr("Allows parts to be flipped horizontally (for double-sided materials)."));
    m_chkAllowMirroring->setChecked(false);

    formRotations->addRow(m_checkAllowRotation);
    formRotations->addRow(tr("Rotation Step:"), m_spinNestRotationStep);
    formRotations->addRow(m_lblNestRotationWarning);
    formRotations->addRow(m_chkAllowMirroring);

    layout->addWidget(grpRotations);

    // Group 4: Nesting Options (Holes & Guillotine)
    auto* grpOptions = new QGroupBox(tr("Nesting Options"), panel);
    auto* layOptions = new QVBoxLayout(grpOptions);

    m_chkNestInHoles = new QCheckBox(tr("Nest in holes (Part-in-Part)"), grpOptions);
    m_chkNestInHoles->setChecked(false);
    layOptions->addWidget(m_chkNestInHoles);

    m_chkNestGuillotine = new QCheckBox(tr("Guillotine cuts (Straight through-cuts)"), grpOptions);
    m_chkNestGuillotine->setChecked(false);
    layOptions->addWidget(m_chkNestGuillotine);

    m_widgetNestGuillotineDir = new QWidget(grpOptions);
    auto* formGuillotineDir = new QFormLayout(m_widgetNestGuillotineDir);
    formGuillotineDir->setContentsMargins(16, 2, 0, 2);

    m_comboNestGuillotineDir = new QComboBox(m_widgetNestGuillotineDir);
    m_comboNestGuillotineDir->addItem(tr("Along X (Horizontal Strips)"));
    m_comboNestGuillotineDir->addItem(tr("Along Y (Vertical Columns)"));
    formGuillotineDir->addRow(tr("Cut Direction:"), m_comboNestGuillotineDir);

    m_widgetNestGuillotineDir->setEnabled(false);
    layOptions->addWidget(m_widgetNestGuillotineDir);

    connect(m_chkNestGuillotine, &QCheckBox::toggled, this, [this](bool guillotine) {
        if (m_widgetNestGuillotineDir) {
            m_widgetNestGuillotineDir->setEnabled(guillotine);
        }
        if (m_chkNestInHoles) {
            m_chkNestInHoles->setEnabled(!guillotine);
        }
    });

    layout->addWidget(grpOptions);

    // Group 5: Results & Material Utilization
    auto* grpResults = new QGroupBox(tr("Results & Utilization"), panel);
    auto* formResults = new QFormLayout(grpResults);

    m_lblNestSheetsUsed = new QLabel(QStringLiteral("-"), grpResults);
    m_lblNestPlacedCount = new QLabel(QStringLiteral("-"), grpResults);
    m_lblNestUnplacedCount = new QLabel(QStringLiteral("-"), grpResults);
    m_lblNestUtilization = new QLabel(QStringLiteral("-"), grpResults);
    m_lblNestUtilization->setStyleSheet(QStringLiteral("color: #4CAF50; font-weight: bold; font-size: 13px;"));

    formResults->addRow(tr("Sheets Used:"), m_lblNestSheetsUsed);
    formResults->addRow(tr("Placed Parts:"), m_lblNestPlacedCount);
    formResults->addRow(tr("Unplaced Parts:"), m_lblNestUnplacedCount);
    formResults->addRow(tr("Material Utilization:"), m_lblNestUtilization);

    layout->addWidget(grpResults);

    // Action Button
    auto* btnNest = new QPushButton(QIcon(QStringLiteral(":/icons/icons/vectors/nesting-vectors.svg")),
                                    tr("Nest Vectors"), panel);
    btnNest->setIconSize(QSize(20, 20));
    btnNest->setStyleSheet(QStringLiteral("QPushButton { background-color: #D97724; color: white; font-weight: bold; padding: 6px; border-radius: 3px; } QPushButton:hover { background-color: #FF8C00; }"));
    layout->addWidget(btnNest);

    connect(btnNest, &QPushButton::clicked, this, [this]() {
        geometry::NestSheet sheet;
        sheet.width = m_spinNestSheetW ? readDistanceMm(m_spinNestSheetW) : 1000.0;
        sheet.height = m_spinNestSheetH ? readDistanceMm(m_spinNestSheetH) : 500.0;
        sheet.margin = m_spinNestMargin ? readDistanceMm(m_spinNestMargin) : 10.0;

        geometry::NestConfig config;
        config.partClearance = m_spinNestClearance ? readDistanceMm(m_spinNestClearance) : 6.0;
        config.sheetMargin = sheet.margin;
        const bool allowRot = m_checkAllowRotation ? m_checkAllowRotation->isChecked() : true;
        config.rotationStepDeg = allowRot ? (m_spinNestRotationStep ? m_spinNestRotationStep->value() : 45.0) : 0.0;
        if (config.rotationStepDeg <= 0.0 || !allowRot) {
            config.defaultRotations = {0.0};
        } else {
            config.defaultRotations.clear();
            for (double d = 0.0; d < 359.999; d += config.rotationStepDeg) {
                config.defaultRotations.push_back(d);
            }
        }
        config.allowMirroring = m_chkAllowMirroring ? m_chkAllowMirroring->isChecked() : false;

        config.guillotineMode = m_chkNestGuillotine ? m_chkNestGuillotine->isChecked() : false;
        if (config.guillotineMode) {
            config.nestInHoles = false;
            config.guillotineDirection = (m_comboNestGuillotineDir && m_comboNestGuillotineDir->currentIndex() == 1)
                ? geometry::GuillotineDirection::AlongY
                : geometry::GuillotineDirection::AlongX;
        } else {
            config.nestInHoles = m_chkNestInHoles ? m_chkNestInHoles->isChecked() : true;
        }

        const bool useSelectedVector = m_radNestSelectedVector ? m_radNestSelectedVector->isChecked() : false;
        if (useSelectedVector && m_pickedContainerVector.has_value()) {
            sheet.containerVector = m_pickedContainerVector.value();
        }
        emit runNestingRequested(sheet, config, useSelectedVector);
    });

    layout->addStretch();
    return panel;
}

void ToolSettingsDock::setPickedContainerVector(const core::Polyline& poly) {
    m_pickedContainerVector = poly;
    const auto bbox = poly.boundingBox();
    if (m_lblContainerDetails) {
        const auto unit = core::AppSettings::instance().data().displayUnit;
        const int dec = core::AppSettings::decimalsForUnit(unit);
        const QString sfx = core::AppSettings::suffixForUnit(unit);
        m_lblContainerDetails->setText(tr("Container: %1 x %2%3 (%4 pts)")
            .arg(core::AppSettings::mmToUnit(bbox.width(), unit), 0, 'f', dec)
            .arg(core::AppSettings::mmToUnit(bbox.height(), unit), 0, 'f', dec)
            .arg(sfx)
            .arg(poly.pointCount()));
        m_lblContainerDetails->setStyleSheet(QStringLiteral("color: #4CAF50; font-weight: bold;"));
    }
    if (m_btnClearContainer) {
        m_btnClearContainer->setEnabled(true);
    }
}

void ToolSettingsDock::clearPickedContainerVector() {
    m_pickedContainerVector.reset();
    if (m_lblContainerDetails) {
        m_lblContainerDetails->setText(tr("No container chosen"));
        m_lblContainerDetails->setStyleSheet(QStringLiteral("color: #888; font-style: italic;"));
    }
    if (m_btnClearContainer) {
        m_btnClearContainer->setEnabled(false);
    }
}

void ToolSettingsDock::updateNestingResults(const geometry::NestResult& result) {
    if (m_lblNestSheetsUsed) {
        m_lblNestSheetsUsed->setText(QString::number(result.sheetsUsed));
    }
    if (m_lblNestPlacedCount) {
        m_lblNestPlacedCount->setText(QString::number(result.placedParts.size()));
    }
    if (m_lblNestUnplacedCount) {
        m_lblNestUnplacedCount->setText(QString::number(result.unplacedPartIds.size()));
    }
    if (m_lblNestUtilization) {
        m_lblNestUtilization->setText(QStringLiteral("%1%").arg(result.materialUtilizationPercent, 0, 'f', 1));
    }
}

void ToolSettingsDock::setModelDimensions(double width, double height) {
    if (m_spinNestSheetW && width > 0.0) {
        writeDistanceMm(m_spinNestSheetW, width);
    }
    if (m_spinNestSheetH && height > 0.0) {
        writeDistanceMm(m_spinNestSheetH, height);
    }
}

void ToolSettingsDock::updateRotateCenter(const core::Point2D& center) {
    if (m_spinRotateCenterX) writeDistanceMm(m_spinRotateCenterX, center.x);
    if (m_spinRotateCenterY) writeDistanceMm(m_spinRotateCenterY, center.y);
}

namespace {

QIcon createDirectionIconX(bool dirRight, bool isLight) {
    QPixmap pix(44, 40);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QPointF cLeft(13.0, 15.0);
    const QPointF cRight(31.0, 15.0);
    constexpr double radius = 5.5;

    const QColor baseColor = isLight ? QColor(50, 50, 55) : QColor(230, 230, 230);
    const QColor activeColor = isLight ? QColor(217, 119, 36) : QColor(241, 196, 15);
    const QColor arrowColor = isLight ? QColor(220, 38, 38) : QColor(255, 87, 34);

    const QPen basePen(baseColor, 2.0);
    const QPen activePen(activeColor, 2.0);
    const QPen arrowPen(arrowColor, 2.0);
    const QBrush arrowBrush(arrowColor);

    if (dirRight) {
        p.setPen(basePen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(cLeft, radius, radius);

        p.setPen(activePen);
        p.drawEllipse(cRight, radius, radius);

        p.setPen(arrowPen);
        p.setBrush(arrowBrush);
        p.drawLine(QPointF(10.0, 28.0), QPointF(32.0, 28.0));
        QPolygonF head;
        head << QPointF(35.0, 28.0) << QPointF(29.0, 24.5) << QPointF(29.0, 31.5);
        p.drawPolygon(head);
    } else {
        p.setPen(activePen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(cLeft, radius, radius);

        p.setPen(basePen);
        p.drawEllipse(cRight, radius, radius);

        p.setPen(arrowPen);
        p.setBrush(arrowBrush);
        p.drawLine(QPointF(34.0, 28.0), QPointF(12.0, 28.0));
        QPolygonF head;
        head << QPointF(9.0, 28.0) << QPointF(15.0, 24.5) << QPointF(15.0, 31.5);
        p.drawPolygon(head);
    }
    return QIcon(pix);
}

QIcon createDirectionIconY(bool dirUp, bool isLight) {
    QPixmap pix(44, 40);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QPointF cBottom(16.0, 26.0);
    const QPointF cTop(16.0, 11.0);
    constexpr double radius = 5.5;

    const QColor baseColor = isLight ? QColor(50, 50, 55) : QColor(230, 230, 230);
    const QColor activeColor = isLight ? QColor(217, 119, 36) : QColor(241, 196, 15);
    const QColor arrowColor = isLight ? QColor(220, 38, 38) : QColor(255, 87, 34);

    const QPen basePen(baseColor, 2.0);
    const QPen activePen(activeColor, 2.0);
    const QPen arrowPen(arrowColor, 2.0);
    const QBrush arrowBrush(arrowColor);

    if (dirUp) {
        p.setPen(basePen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(cBottom, radius, radius);

        p.setPen(activePen);
        p.drawEllipse(cTop, radius, radius);

        p.setPen(arrowPen);
        p.setBrush(arrowBrush);
        p.drawLine(QPointF(30.0, 30.0), QPointF(30.0, 9.0));
        QPolygonF head;
        head << QPointF(30.0, 6.0) << QPointF(26.5, 12.0) << QPointF(33.5, 12.0);
        p.drawPolygon(head);
    } else {
        p.setPen(activePen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(cBottom, radius, radius);

        p.setPen(basePen);
        p.drawEllipse(cTop, radius, radius);

        p.setPen(arrowPen);
        p.setBrush(arrowBrush);
        p.drawLine(QPointF(30.0, 8.0), QPointF(30.0, 29.0));
        QPolygonF head;
        head << QPointF(30.0, 32.0) << QPointF(26.5, 26.0) << QPointF(33.5, 26.0);
        p.drawPolygon(head);
    }
    return QIcon(pix);
}

} // namespace

void ToolSettingsDock::updateBlockDirIcons() {
    if (m_btnBlockDirX) {
        m_btnBlockDirX->setIcon(createDirectionIconX(m_blockDirRight, m_isLight));
        m_btnBlockDirX->setToolTip(m_blockDirRight
            ? tr("Horizontal Direction: Right (+X)\nClick to toggle direction to Left (-X)")
            : tr("Horizontal Direction: Left (-X)\nClick to toggle direction to Right (+X)"));
        m_btnBlockDirX->setStyleSheet(m_isLight
            ? QStringLiteral("QToolButton { background-color: #F1F5F9; border: 1px solid #CBD5E1; border-radius: 4px; padding: 2px; } "
                             "QToolButton:hover { background-color: #E2E8F0; border-color: #D97724; } "
                             "QToolButton:pressed { background-color: #CBD5E1; }")
            : QStringLiteral("QToolButton { background-color: #383838; border: 1px solid #555555; border-radius: 4px; padding: 2px; } "
                             "QToolButton:hover { background-color: #4a4a4a; border-color: #FF8C00; } "
                             "QToolButton:pressed { background-color: #2b2b2b; }"));
    }
    if (m_btnBlockDirY) {
        m_btnBlockDirY->setIcon(createDirectionIconY(m_blockDirUp, m_isLight));
        m_btnBlockDirY->setToolTip(m_blockDirUp
            ? tr("Vertical Direction: Up (+Y)\nClick to toggle direction to Down (-Y)")
            : tr("Vertical Direction: Down (-Y)\nClick to toggle direction to Up (+Y)"));
        m_btnBlockDirY->setStyleSheet(m_isLight
            ? QStringLiteral("QToolButton { background-color: #F1F5F9; border: 1px solid #CBD5E1; border-radius: 4px; padding: 2px; } "
                             "QToolButton:hover { background-color: #E2E8F0; border-color: #D97724; } "
                             "QToolButton:pressed { background-color: #CBD5E1; }")
            : QStringLiteral("QToolButton { background-color: #383838; border: 1px solid #555555; border-radius: 4px; padding: 2px; } "
                             "QToolButton:hover { background-color: #4a4a4a; border-color: #FF8C00; } "
                             "QToolButton:pressed { background-color: #2b2b2b; }"));
    }
}

QWidget* ToolSettingsDock::createBlockRotateCopyPanel() {
    auto* panel = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(panel);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(8);

    auto* tabs = new QTabWidget(panel);

    // --- Tab 1: Block Copy (Grid Array) ---
    auto* tabBlock = new QWidget(tabs);
    auto* layBlock = new QVBoxLayout(tabBlock);
    layBlock->setContentsMargins(4, 4, 4, 4);
    layBlock->setSpacing(8);

    auto* grpGrid = new QGroupBox(tr("Grid Dimensions"), tabBlock);
    auto* formGrid = new QFormLayout(grpGrid);
    m_spinBlockRows = new QSpinBox(grpGrid);
    m_spinBlockRows->setRange(1, 1000);
    m_spinBlockRows->setValue(2);
    formGrid->addRow(tr("Rows (Y):"), m_spinBlockRows);

    m_spinBlockCols = new QSpinBox(grpGrid);
    m_spinBlockCols->setRange(1, 1000);
    m_spinBlockCols->setValue(2);
    formGrid->addRow(tr("Columns (X):"), m_spinBlockCols);
    layBlock->addWidget(grpGrid);

    auto* grpSpacing = new QGroupBox(tr("Spacing Mode"), tabBlock);
    auto* laySpacing = new QVBoxLayout(grpSpacing);
    m_radBlockGap = new QRadioButton(tr("Gap Spacing (Clearance)"), grpSpacing);
    m_radBlockOffset = new QRadioButton(tr("Offset Spacing (Pitch)"), grpSpacing);
    m_radBlockGap->setChecked(true);
    laySpacing->addWidget(m_radBlockGap);
    laySpacing->addWidget(m_radBlockOffset);

    auto* formSpacingVal = new QFormLayout();
    m_spinBlockSpacingX = new QDoubleSpinBox(grpSpacing);
    registerDistanceSpin(m_spinBlockSpacingX, -10000.0, 10000.0, 1.0, 10.0, SpinUnitKind::CoarseLength);
    formSpacingVal->addRow(tr("Spacing X:"), m_spinBlockSpacingX);

    m_spinBlockSpacingY = new QDoubleSpinBox(grpSpacing);
    registerDistanceSpin(m_spinBlockSpacingY, -10000.0, 10000.0, 1.0, 10.0, SpinUnitKind::CoarseLength);
    formSpacingVal->addRow(tr("Spacing Y:"), m_spinBlockSpacingY);
    laySpacing->addLayout(formSpacingVal);
    layBlock->addWidget(grpSpacing);

    auto* grpShift = new QGroupBox(tr("Staggered Shift"), tabBlock);
    auto* formShift = new QFormLayout(grpShift);
    m_spinBlockRowShift = new QDoubleSpinBox(grpShift);
    registerDistanceSpin(m_spinBlockRowShift, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formShift->addRow(tr("Row Shift (X):"), m_spinBlockRowShift);

    m_spinBlockColShift = new QDoubleSpinBox(grpShift);
    registerDistanceSpin(m_spinBlockColShift, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formShift->addRow(tr("Column Shift (Y):"), m_spinBlockColShift);
    layBlock->addWidget(grpShift);

    // Directions: Canonical CAD/CAM layout with clickable direction toggle buttons
    auto* grpDir = new QGroupBox(tr("Directions"), tabBlock);
    auto* layDir = new QHBoxLayout(grpDir);
    layDir->setContentsMargins(4, 4, 4, 4);
    layDir->setSpacing(8);

    m_btnBlockDirX = new QToolButton(grpDir);
    m_btnBlockDirX->setIconSize(QSize(44, 40));
    m_btnBlockDirX->setFixedSize(56, 50);

    m_btnBlockDirY = new QToolButton(grpDir);
    m_btnBlockDirY->setIconSize(QSize(44, 40));
    m_btnBlockDirY->setFixedSize(56, 50);

    updateBlockDirIcons();

    connect(m_btnBlockDirX, &QToolButton::clicked, this, [this]() {
        m_blockDirRight = !m_blockDirRight;
        updateBlockDirIcons();
    });

    connect(m_btnBlockDirY, &QToolButton::clicked, this, [this]() {
        m_blockDirUp = !m_blockDirUp;
        updateBlockDirIcons();
    });

    layDir->addWidget(m_btnBlockDirX);
    layDir->addWidget(m_btnBlockDirY);
    layDir->addStretch();
    layBlock->addWidget(grpDir);

    auto* btnApplyBlock = new QPushButton(tr("Apply Block Copy"), tabBlock);
    btnApplyBlock->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/copy-block-array.svg"));
    btnApplyBlock->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/copy-block-array.svg"), m_isLight));
    connect(btnApplyBlock, &QPushButton::clicked, this, [this] {
        geometry::BlockCopyConfig cfg;
        cfg.rows = m_spinBlockRows ? m_spinBlockRows->value() : 2;
        cfg.cols = m_spinBlockCols ? m_spinBlockCols->value() : 2;
        cfg.dirRight = m_blockDirRight;
        cfg.dirUp = m_blockDirUp;
        cfg.useGap = m_radBlockGap ? m_radBlockGap->isChecked() : true;
        cfg.spacingX = m_spinBlockSpacingX ? readDistanceMm(m_spinBlockSpacingX) : 10.0;
        cfg.spacingY = m_spinBlockSpacingY ? readDistanceMm(m_spinBlockSpacingY) : 10.0;
        cfg.rowShiftX = m_spinBlockRowShift ? readDistanceMm(m_spinBlockRowShift) : 0.0;
        cfg.colShiftY = m_spinBlockColShift ? readDistanceMm(m_spinBlockColShift) : 0.0;
        emit blockCopyRequested(cfg);
    });
    layBlock->addWidget(btnApplyBlock);
    layBlock->addStretch();
    tabs->addTab(tabBlock, tr("Block Copy"));

    // --- Tab 2: Rotate Copy (Polar Array) ---
    auto* tabRotate = new QWidget(tabs);
    auto* layRotate = new QVBoxLayout(tabRotate);
    layRotate->setContentsMargins(4, 4, 4, 4);
    layRotate->setSpacing(8);

    auto* grpCenter = new QGroupBox(tr("Center of Rotation"), tabRotate);
    auto* formCenter = new QFormLayout(grpCenter);
    m_spinRotateCenterX = new QDoubleSpinBox(grpCenter);
    registerDistanceSpin(m_spinRotateCenterX, -100000.0, 100000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formCenter->addRow(tr("Center X:"), m_spinRotateCenterX);

    m_spinRotateCenterY = new QDoubleSpinBox(grpCenter);
    registerDistanceSpin(m_spinRotateCenterY, -100000.0, 100000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formCenter->addRow(tr("Center Y:"), m_spinRotateCenterY);

    auto* btnUseSelCenter = new QPushButton(tr("Use Selection Center"), grpCenter);
    connect(btnUseSelCenter, &QPushButton::clicked, this, &ToolSettingsDock::requestSelectionCenterForRotate);
    formCenter->addRow(btnUseSelCenter);
    layRotate->addWidget(grpCenter);

    auto* grpRotateParams = new QGroupBox(tr("Rotation Parameters"), tabRotate);
    auto* formRotateParams = new QFormLayout(grpRotateParams);
    m_spinRotateCount = new QSpinBox(grpRotateParams);
    m_spinRotateCount->setRange(1, 1000);
    m_spinRotateCount->setValue(6);
    formRotateParams->addRow(tr("Number of Copies:"), m_spinRotateCount);

    m_spinRotateTotalAngle = new QDoubleSpinBox(grpRotateParams);
    m_spinRotateTotalAngle->setRange(-3600.0, 3600.0);
    m_spinRotateTotalAngle->setDecimals(1);
    m_spinRotateTotalAngle->setValue(360.0);
    m_spinRotateTotalAngle->setSuffix(QStringLiteral(" °"));
    formRotateParams->addRow(tr("Total Angle:"), m_spinRotateTotalAngle);

    m_chkRotateObjects = new QCheckBox(tr("Rotate objects with curve"), grpRotateParams);
    m_chkRotateObjects->setChecked(true);
    formRotateParams->addRow(m_chkRotateObjects);
    layRotate->addWidget(grpRotateParams);

    auto* btnApplyRotate = new QPushButton(tr("Apply Rotate Copy"), tabRotate);
    btnApplyRotate->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/copy-rotate-array.svg"));
    btnApplyRotate->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/copy-rotate-array.svg"), m_isLight));
    connect(btnApplyRotate, &QPushButton::clicked, this, [this] {
        geometry::RotateCopyConfig cfg;
        cfg.count = m_spinRotateCount ? m_spinRotateCount->value() : 6;
        cfg.center = {
            m_spinRotateCenterX ? readDistanceMm(m_spinRotateCenterX) : 0.0,
            m_spinRotateCenterY ? readDistanceMm(m_spinRotateCenterY) : 0.0
        };
        cfg.totalAngleDeg = m_spinRotateTotalAngle ? m_spinRotateTotalAngle->value() : 360.0;
        cfg.rotateObjects = m_chkRotateObjects ? m_chkRotateObjects->isChecked() : true;
        emit rotateCopyRequested(cfg);
    });
    layRotate->addWidget(btnApplyRotate);
    layRotate->addStretch();
    tabs->addTab(tabRotate, tr("Rotate Copy"));

    mainLayout->addWidget(tabs);
    return panel;
}

QWidget* ToolSettingsDock::createPasteAlongCurvePanel() {
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    auto* grpDist = new QGroupBox(tr("Distribution Along Curve"), panel);
    auto* layDist = new QVBoxLayout(grpDist);
    m_radPasteCount = new QRadioButton(tr("Specify Number of Copies"), grpDist);
    m_radPasteDistance = new QRadioButton(tr("Specify Distance Along Curve"), grpDist);
    m_radPasteCount->setChecked(true);
    layDist->addWidget(m_radPasteCount);

    auto* formCount = new QFormLayout();
    m_spinPasteCount = new QSpinBox(grpDist);
    m_spinPasteCount->setRange(1, 1000);
    m_spinPasteCount->setValue(5);
    formCount->addRow(tr("Item Count:"), m_spinPasteCount);
    layDist->addLayout(formCount);

    layDist->addWidget(m_radPasteDistance);
    auto* formDist = new QFormLayout();
    m_spinPasteDistance = new QDoubleSpinBox(grpDist);
    registerDistanceSpin(m_spinPasteDistance, 0.1, 10000.0, 1.0, 20.0, SpinUnitKind::CoarseLength);
    m_spinPasteDistance->setEnabled(false);
    formDist->addRow(tr("Distance:"), m_spinPasteDistance);
    layDist->addLayout(formDist);

    connect(m_radPasteCount, &QRadioButton::toggled, this, [this](bool checked) {
        if (m_spinPasteCount) m_spinPasteCount->setEnabled(checked);
        if (m_spinPasteDistance) m_spinPasteDistance->setEnabled(!checked);
    });

    layout->addWidget(grpDist);

    auto* grpAlign = new QGroupBox(tr("Orientation"), panel);
    auto* layAlign = new QVBoxLayout(grpAlign);
    m_chkPasteAlignToCurve = new QCheckBox(tr("Align objects tangentially to curve"), grpAlign);
    m_chkPasteAlignToCurve->setChecked(true);
    layAlign->addWidget(m_chkPasteAlignToCurve);
    layout->addWidget(grpAlign);

    auto* lblHint = new QLabel(tr("Select subject vector(s) first, then select the guide curve last."), panel);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("color: #7f8c8d; font-style: italic;"));
    layout->addWidget(lblHint);

    auto* btnApply = new QPushButton(tr("Paste Along Curve"), panel);
    btnApply->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/copy-along-curve.svg"));
    btnApply->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/copy-along-curve.svg"), m_isLight));
    connect(btnApply, &QPushButton::clicked, this, [this] {
        geometry::PasteAlongCurveConfig cfg;
        cfg.useCount = m_radPasteCount ? m_radPasteCount->isChecked() : true;
        cfg.count = m_spinPasteCount ? m_spinPasteCount->value() : 5;
        cfg.distance = m_spinPasteDistance ? readDistanceMm(m_spinPasteDistance) : 20.0;
        cfg.alignToCurve = m_chkPasteAlignToCurve ? m_chkPasteAlignToCurve->isChecked() : true;
        emit pasteAlongCurveRequested(cfg);
    });
    layout->addWidget(btnApply);

    layout->addStretch();
    return panel;
}

QWidget* ToolSettingsDock::createEnvelopeDistortionPanel() {
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    auto* grpPreset = new QGroupBox(tr("Deformation Mode"), panel);
    auto* formPreset = new QFormLayout(grpPreset);

    m_comboEnvelopePreset = new QComboBox(grpPreset);
    m_comboEnvelopePreset->addItem(tr("Arc Top / Bottom (Curved Banner)"), static_cast<int>(geometry::EnvelopePreset::ArcTopBottom));
    m_comboEnvelopePreset->addItem(tr("Trapezoid Perspective (Taper)"), static_cast<int>(geometry::EnvelopePreset::TrapezoidPerspective));
    m_comboEnvelopePreset->addItem(tr("Hourglass Squeeze (Waist Pinch)"), static_cast<int>(geometry::EnvelopePreset::HourglassSqueeze));
    formPreset->addRow(tr("Preset:"), m_comboEnvelopePreset);

    m_spinEnvelopeIntensity = new QDoubleSpinBox(grpPreset);
    m_spinEnvelopeIntensity->setRange(-1.0, 1.0);
    m_spinEnvelopeIntensity->setDecimals(2);
    m_spinEnvelopeIntensity->setSingleStep(0.05);
    m_spinEnvelopeIntensity->setValue(0.5);
    formPreset->addRow(tr("Intensity:"), m_spinEnvelopeIntensity);

    layout->addWidget(grpPreset);

    auto* lblHint = new QLabel(tr("Deforms selected vector(s) non-linearly using mathematical envelope mapping."), panel);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("color: #7f8c8d; font-style: italic;"));
    layout->addWidget(lblHint);

    auto* btnApply = new QPushButton(tr("Apply Envelope Distortion"), panel);
    btnApply->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/distortion-envelope.svg"));
    btnApply->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/distortion-envelope.svg"), m_isLight));
    connect(btnApply, &QPushButton::clicked, this, [this] {
        const int idx = m_comboEnvelopePreset ? m_comboEnvelopePreset->currentIndex() : 0;
        const auto preset = static_cast<geometry::EnvelopePreset>(
            m_comboEnvelopePreset ? m_comboEnvelopePreset->itemData(idx).toInt() : 0
        );
        const double intensity = m_spinEnvelopeIntensity ? m_spinEnvelopeIntensity->value() : 0.5;
        emit envelopeDistortionRequested(preset, intensity);
    });
    layout->addWidget(btnApply);

    layout->addStretch();
    return panel;
}

QWidget* ToolSettingsDock::createTransformReliefPanel() {
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(8);

    // 1. Scale and Size
    auto* grpScale = new QGroupBox(tr("Scale and Size"), panel);
    auto* formScale = new QFormLayout(grpScale);

    m_spinReliefW = new QDoubleSpinBox(grpScale);
    registerDistanceSpin(m_spinReliefW, 0.001, 50000.0, 1.0, 100.0, SpinUnitKind::CoarseLength);
    formScale->addRow(tr("Width:"), m_spinReliefW);

    m_spinReliefH = new QDoubleSpinBox(grpScale);
    registerDistanceSpin(m_spinReliefH, 0.001, 50000.0, 1.0, 100.0, SpinUnitKind::CoarseLength);
    formScale->addRow(tr("Height:"), m_spinReliefH);

    m_spinReliefZRange = new QDoubleSpinBox(grpScale);
    registerDistanceSpin(m_spinReliefZRange, -1000.0, 1000.0, 0.5, 10.0, SpinUnitKind::CoarseLength);
    formScale->addRow(tr("Z Range:"), m_spinReliefZRange);

    m_chkReliefMaintainAspect = new QCheckBox(tr("Maintain aspect ratio"), grpScale);
    m_chkReliefMaintainAspect->setChecked(true);
    formScale->addRow(m_chkReliefMaintainAspect);

    auto* scaleModeLayout = new QHBoxLayout();
    m_radReliefScaleMm = new QRadioButton(QStringLiteral("mm"), grpScale);
    m_radReliefScalePercent = new QRadioButton(QStringLiteral("%"), grpScale);
    m_radReliefScaleMm->setChecked(true);
    scaleModeLayout->addWidget(new QLabel(tr("Scale in:"), grpScale));
    scaleModeLayout->addWidget(m_radReliefScaleMm);
    scaleModeLayout->addWidget(m_radReliefScalePercent);
    scaleModeLayout->addStretch();
    formScale->addRow(scaleModeLayout);

    layout->addWidget(grpScale);

    // 2. Origin Position (9-point anchor)
    auto* grpOrigin = new QGroupBox(tr("Origin Position"), panel);
    auto* originLayout = new QVBoxLayout(grpOrigin);

    auto* anchorGrid = new QGridLayout();
    anchorGrid->setSpacing(4);
    auto* anchorGroup = new QButtonGroup(grpOrigin);
    for (int i = 0; i < 9; ++i) {
        m_radReliefAnchors[i] = new QRadioButton(grpOrigin);
        anchorGroup->addButton(m_radReliefAnchors[i], i);
        anchorGrid->addWidget(m_radReliefAnchors[i], i / 3, i % 3, Qt::AlignCenter);
    }
    m_radReliefAnchors[4]->setChecked(true); // Center default
    originLayout->addLayout(anchorGrid);

    auto* formOrigin = new QFormLayout();
    m_spinReliefOriginX = new QDoubleSpinBox(grpOrigin);
    registerDistanceSpin(m_spinReliefOriginX, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formOrigin->addRow(tr("X:"), m_spinReliefOriginX);

    m_spinReliefOriginY = new QDoubleSpinBox(grpOrigin);
    registerDistanceSpin(m_spinReliefOriginY, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formOrigin->addRow(tr("Y:"), m_spinReliefOriginY);
    originLayout->addLayout(formOrigin);

    layout->addWidget(grpOrigin);

    // 3. Move
    auto* grpMove = new QGroupBox(tr("Move"), panel);
    auto* formMove = new QFormLayout(grpMove);

    m_spinReliefMoveDx = new QDoubleSpinBox(grpMove);
    registerDistanceSpin(m_spinReliefMoveDx, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formMove->addRow(tr("dX:"), m_spinReliefMoveDx);

    m_spinReliefMoveDy = new QDoubleSpinBox(grpMove);
    registerDistanceSpin(m_spinReliefMoveDy, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    formMove->addRow(tr("dY:"), m_spinReliefMoveDy);

    layout->addWidget(grpMove);

    // 4. Rotate
    auto* grpRotate = new QGroupBox(tr("Rotate"), panel);
    auto* formRotate = new QFormLayout(grpRotate);

    m_spinReliefRotateAngle = new QDoubleSpinBox(grpRotate);
    m_spinReliefRotateAngle->setRange(-360.0, 360.0);
    m_spinReliefRotateAngle->setDecimals(1);
    m_spinReliefRotateAngle->setSuffix(QStringLiteral("°"));
    formRotate->addRow(tr("Angle:"), m_spinReliefRotateAngle);

    auto* rotBtnLayout = new QHBoxLayout();
    auto* btnRotateCW = new QPushButton(tr("90° CW"), grpRotate);
    auto* btnRotateCCW = new QPushButton(tr("90° CCW"), grpRotate);
    connect(btnRotateCW, &QPushButton::clicked, this, [this] {
        if (m_spinReliefRotateAngle) m_spinReliefRotateAngle->setValue(m_spinReliefRotateAngle->value() + 90.0);
    });
    connect(btnRotateCCW, &QPushButton::clicked, this, [this] {
        if (m_spinReliefRotateAngle) m_spinReliefRotateAngle->setValue(m_spinReliefRotateAngle->value() - 90.0);
    });
    rotBtnLayout->addWidget(btnRotateCW);
    rotBtnLayout->addWidget(btnRotateCCW);
    formRotate->addRow(rotBtnLayout);

    layout->addWidget(grpRotate);

    // 5. 3D Relief Actions
    auto* grpActions = new QGroupBox(tr("3D Relief Actions"), panel);
    auto* formActions = new QFormLayout(grpActions);

    m_comboReliefCombineMode = new QComboBox(grpActions);
    m_comboReliefCombineMode->addItem(tr("Add (+)"), 0);
    m_comboReliefCombineMode->addItem(tr("Merge High (++)"), 1);
    m_comboReliefCombineMode->addItem(tr("Subtract (-)"), 2);
    m_comboReliefCombineMode->addItem(tr("Merge Low (v)"), 3);
    m_comboReliefCombineMode->addItem(tr("Replace (R)"), 4);
    m_comboReliefCombineMode->setCurrentIndex(1); // Merge High default
    formActions->addRow(tr("Mode:"), m_comboReliefCombineMode);

    auto* actionBtnLayout = new QHBoxLayout();
    m_btnReliefPaste = new QPushButton(tr("Paste"), grpActions);
    m_btnReliefPaste->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));

    m_btnReliefPasteNewLayer = new QPushButton(tr("Paste to New Layer"), grpActions);
    m_btnReliefPasteNewLayer->setStyleSheet(QStringLiteral("background-color: #D97724; color: white; font-weight: bold; padding: 6px; border-radius: 3px;"));

    connect(m_btnReliefPaste, &QPushButton::clicked, this, [this] {
        emit pasteReliefRequested(false, m_comboReliefCombineMode ? m_comboReliefCombineMode->currentIndex() : 1);
    });
    connect(m_btnReliefPasteNewLayer, &QPushButton::clicked, this, [this] {
        emit pasteReliefRequested(true, m_comboReliefCombineMode ? m_comboReliefCombineMode->currentIndex() : 1);
    });

    actionBtnLayout->addWidget(m_btnReliefPaste);
    actionBtnLayout->addWidget(m_btnReliefPasteNewLayer);
    formActions->addRow(actionBtnLayout);

    layout->addWidget(grpActions);

    layout->addStretch();
    return panel;
}

// ---------------------------------------------------------------------------
// Panel 23: Create / Edit Bridges (Holding Tabs) (Holding Tabs Spec)
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createBridgesPanel() {
    auto* panel = new QWidget();
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(6);

    auto* titleLabel = new QLabel(tr("Tool Settings: Create Bridges"), panel);
    titleLabel->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 13px; color: #00838f; padding-bottom: 4px;"));
    layout->addWidget(titleLabel);

    // 1. Bridge Distribution Group
    auto* grpDist = new QGroupBox(tr("Bridge Distribution"), panel);
    auto* formDist = new QFormLayout(grpDist);

    m_comboBridgeDist = new QComboBox(grpDist);
    m_comboBridgeDist->addItem(tr("Constant number"), 0);
    m_comboBridgeDist->addItem(tr("Adaptive spacing"), 1);
    m_comboBridgeDist->addItem(tr("Constant spacing"), 2);
    formDist->addRow(tr("Method:"), m_comboBridgeDist);

    m_bridgeCountContainer = new QWidget(grpDist);
    auto* lytCount = new QHBoxLayout(m_bridgeCountContainer);
    lytCount->setContentsMargins(0, 0, 0, 0);
    m_spinBridgeCount = new QSpinBox(m_bridgeCountContainer);
    m_spinBridgeCount->setRange(1, 100);
    m_spinBridgeCount->setValue(4);
    lytCount->addWidget(m_spinBridgeCount);
    formDist->addRow(tr("Number:"), m_bridgeCountContainer);

    m_bridgeSpacingContainer = new QWidget(grpDist);
    auto* lytSpacing = new QHBoxLayout(m_bridgeSpacingContainer);
    lytSpacing->setContentsMargins(0, 0, 0, 0);
    m_spinBridgeSpacing = new QDoubleSpinBox(m_bridgeSpacingContainer);
    registerDistanceSpin(m_spinBridgeSpacing, 1.0, 5000.0, 5.0, 100.0, SpinUnitKind::CoarseLength);
    lytSpacing->addWidget(m_spinBridgeSpacing);
    formDist->addRow(tr("Distance:"), m_bridgeSpacingContainer);
    m_bridgeSpacingContainer->setVisible(false);

    connect(m_comboBridgeDist, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (m_bridgeCountContainer) m_bridgeCountContainer->setVisible(idx == 0);
        if (m_bridgeSpacingContainer) m_bridgeSpacingContainer->setVisible(idx != 0);
    });

    m_chkBridgeStartPoint = new QCheckBox(tr("Add bridge on start points"), grpDist);
    m_chkBridgeStartPoint->setChecked(false);
    formDist->addRow(m_chkBridgeStartPoint);

    layout->addWidget(grpDist);

    // 2. Bridge Dimensions & Type Group
    auto* grpDim = new QGroupBox(tr("Bridge Dimensions & Type"), panel);
    auto* formDim = new QFormLayout(grpDim);

    m_spinBridgeLength = new QDoubleSpinBox(grpDim);
    registerDistanceSpin(m_spinBridgeLength, 0.5, 500.0, 0.5, 5.0, SpinUnitKind::CoarseLength);
    formDim->addRow(tr("Length:"), m_spinBridgeLength);

    m_spinBridgeThickness = new QDoubleSpinBox(grpDim);
    registerDistanceSpin(m_spinBridgeThickness, 0.1, 100.0, 0.25, 1.5, SpinUnitKind::FineLength);
    formDim->addRow(tr("Thickness:"), m_spinBridgeThickness);

    auto* typeLayout = new QHBoxLayout();
    m_radBridge3D = new QRadioButton(tr("3D (Ramp)"), grpDim);
    m_radBridge2D = new QRadioButton(tr("2D (Flat)"), grpDim);
    m_radBridge3D->setChecked(true);
    typeLayout->addWidget(m_radBridge3D);
    typeLayout->addWidget(m_radBridge2D);
    formDim->addRow(tr("Type:"), typeLayout);

    layout->addWidget(grpDim);

    // 3. Actions Group
    auto* grpActions = new QGroupBox(tr("Actions"), panel);
    auto* lytActions = new QVBoxLayout(grpActions);

    auto* btnCreate = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/createbridgesbutton.svg"), m_isLight), tr("Create Bridges"), grpActions);
    btnCreate->setProperty("iconPath", QStringLiteral(":/icons/icons/vectors/createbridgesbutton.svg"));
    btnCreate->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    connect(btnCreate, &QPushButton::clicked, this, [this] {
        const int method = m_comboBridgeDist ? m_comboBridgeDist->currentIndex() : 0;
        const double val = (method == 0) ? (m_spinBridgeCount ? m_spinBridgeCount->value() : 4.0)
                                         : (m_spinBridgeSpacing ? readDistanceMm(m_spinBridgeSpacing) : 100.0);
        const double len = m_spinBridgeLength ? readDistanceMm(m_spinBridgeLength) : 5.0;
        const double thick = m_spinBridgeThickness ? readDistanceMm(m_spinBridgeThickness) : 1.5;
        const bool is3D = m_radBridge3D ? m_radBridge3D->isChecked() : true;
        const bool onStart = m_chkBridgeStartPoint ? m_chkBridgeStartPoint->isChecked() : false;
        emit createBridgesRequested(method, val, len, thick, is3D, onStart);
    });
    lytActions->addWidget(btnCreate);

    auto* btnDeleteAll = new QPushButton(tr("Delete All Bridges"), grpActions);
    btnDeleteAll->setStyleSheet(QStringLiteral("padding: 5px; color: #c0392b;"));
    connect(btnDeleteAll, &QPushButton::clicked, this, [this] {
        emit deleteAllBridgesRequested();
    });
    lytActions->addWidget(btnDeleteAll);

    layout->addWidget(grpActions);

    // Interactive guide hint
    auto* hint = new QLabel(tr("Interactive Canvas Controls:\n• Click selected vector or press 'I' to insert bridge\n• Drag turquoise circle to move bridge\n• Drag white handles to change length\n• Right-click or press 'D' to delete"), panel);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color: #7f8c8d; font-size: 11px; padding: 4px; border: 1px solid #34495e; border-radius: 4px; background-color: #1a252f;"));
    layout->addWidget(hint);

    layout->addStretch();
    return panel;
}

// ---------------------------------------------------------------------------
// Panel 25: Vectorize Bitmap (Stage 2 — HTML Preview Spec Column 3)
// ---------------------------------------------------------------------------
QWidget* ToolSettingsDock::createVectorizeBitmapPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("VectorizeBitmapPanel"));
    m_vecPanelRoot = panel;

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: SOURCE & TRACE MODE
    auto* grpSource = new QGroupBox(tr("SOURCE & TRACE MODE"), panel);
    auto* srcLay = new QVBoxLayout(grpSource);
    srcLay->setSpacing(6);

    auto* srcComboRow = new QHBoxLayout();
    srcComboRow->setSpacing(6);
    srcComboRow->addWidget(new QLabel(tr("Source"), grpSource));
    m_comboVecSource = new QComboBox(grpSource);
    m_comboVecSource->addItem(tr("Active Bitmap Layer"));
    m_comboVecSource->addItem(tr("All Visible Layers (Merged)"));
    m_comboVecSource->setToolTip(tr("Trace either the active bitmap layer or merge all visible sheets seamlessly"));
    srcComboRow->addWidget(m_comboVecSource, 1);
    srcLay->addLayout(srcComboRow);

    m_lblVecSourceInfo = new QLabel(tr("No active bitmap layer"), grpSource);
    m_lblVecSourceInfo->setObjectName(QStringLiteral("VectorizeSourceInfo"));
    m_lblVecSourceInfo->setWordWrap(true);
    srcLay->addWidget(m_lblVecSourceInfo);

    auto* modeRow = new QHBoxLayout();
    modeRow->setSpacing(6);
    m_btnVecBlackWhite = new QPushButton(tr("Black & White"), grpSource);
    m_btnVecBlackWhite->setCheckable(true);
    m_btnVecBlackWhite->setChecked(true);
    m_btnVecReduceColors = new QPushButton(tr("Reduce Colors"), grpSource);
    m_btnVecReduceColors->setCheckable(true);
    modeRow->addWidget(m_btnVecBlackWhite, 1);
    modeRow->addWidget(m_btnVecReduceColors, 1);
    srcLay->addLayout(modeRow);

    m_chkVecAutoOtsu = new QCheckBox(tr("Auto Threshold (Otsu)"), grpSource);
    m_chkVecAutoOtsu->setChecked(true);
    srcLay->addWidget(m_chkVecAutoOtsu);

    auto maybeRefreshPreview = [this]() {
        if (m_isUpdatingVecUi || !m_vecHasValidSource) return;
        if (m_btnVecPreview && m_btnVecPreview->isChecked()) {
            emit vectorizePreviewRequested(vectorizeConfig(), true);
        }
    };

    addIntSliderSpinRow(
        grpSource, srcLay, tr("Threshold"), 56,
        m_sliderVecThreshold, m_spinVecThreshold,
        0, 255, 1, 128, QString(), 64,
        &m_isUpdatingVecUi, maybeRefreshPreview, maybeRefreshPreview);
    layout->addWidget(grpSource);

    // Card 2: COLOR PALETTE (REDUCE COLORS)
    m_grpVecPalette = new QGroupBox(tr("COLOR PALETTE (REDUCE COLORS)"), panel);
    auto* palLay = new QVBoxLayout(m_grpVecPalette);
    palLay->setSpacing(6);

    auto onColorsChanged = [this]() {
        if (!m_isUpdatingVecUi && m_vecHasValidSource) {
            emit vectorizeSourceOrColorsChanged(vectorizeConfig());
        }
    };
    addIntSliderSpinRow(
        m_grpVecPalette, palLay, tr("Colors"), 56,
        m_sliderVecColors, m_spinVecColors,
        2, 16, 1, 4, QString(), 64,
        &m_isUpdatingVecUi, onColorsChanged, onColorsChanged);

    m_vecSwatchesHost = new QWidget(m_grpVecPalette);
    m_vecSwatchesGrid = new QGridLayout(m_vecSwatchesHost);
    m_vecSwatchesGrid->setContentsMargins(0, 2, 0, 2);
    m_vecSwatchesGrid->setSpacing(5);
    palLay->addWidget(m_vecSwatchesHost);
    layout->addWidget(m_grpVecPalette);

    // Card 3: CURVE & NOISE OPTIONS
    auto* grpCurve = new QGroupBox(tr("CURVE & NOISE OPTIONS"), panel);
    auto* curveLay = new QVBoxLayout(grpCurve);
    curveLay->setSpacing(6);

    addIntSliderSpinRow(
        grpCurve, curveLay, tr("Speckle"), 56,
        m_sliderVecSpeckle, m_spinVecSpeckle,
        0, 100, 1, 4, tr(" px"), 72,
        &m_isUpdatingVecUi, maybeRefreshPreview, maybeRefreshPreview);
    addDoubleSliderSpinRow(
        grpCurve, curveLay, tr("Smooth"), 56,
        m_sliderVecSmooth, m_spinVecSmooth,
        0.0, 1.0, 0.05, 2, 100.0, 0.25, QString(), 68,
        &m_isUpdatingVecUi, maybeRefreshPreview, maybeRefreshPreview);
    addDoubleSliderSpinRow(
        grpCurve, curveLay, tr("Corners"), 56,
        m_sliderVecCorners, m_spinVecCorners,
        0.0, 1.33, 0.05, 2, 100.0, 1.00, QString(), 68,
        &m_isUpdatingVecUi, maybeRefreshPreview, maybeRefreshPreview);
    layout->addWidget(grpCurve);

    // Action Buttons
    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(6);
    m_btnVecPreview = new QPushButton(tr("Preview Vectors"), panel);
    m_btnVecPreview->setCheckable(true);
    m_btnVecCreate = new QPushButton(tr("Create Vectors"), panel);
    m_btnVecCreate->setObjectName(QStringLiteral("BtnPrimaryAction"));
    btnRow->addWidget(m_btnVecPreview, 1);
    btnRow->addWidget(m_btnVecCreate, 1);
    layout->addLayout(btnRow);
    layout->addStretch();

    auto updateEnablement = [this]() {
        const bool hasSrc = m_vecHasValidSource;
        const bool isReduce = m_btnVecReduceColors && m_btnVecReduceColors->isChecked();
        const bool isAutoOtsu = m_chkVecAutoOtsu && m_chkVecAutoOtsu->isChecked();

        if (m_comboVecSource) m_comboVecSource->setEnabled(hasSrc);
        if (m_btnVecBlackWhite) m_btnVecBlackWhite->setEnabled(hasSrc);
        if (m_btnVecReduceColors) m_btnVecReduceColors->setEnabled(hasSrc);
        if (m_chkVecAutoOtsu) m_chkVecAutoOtsu->setEnabled(hasSrc && !isReduce);
        if (m_sliderVecThreshold) m_sliderVecThreshold->setEnabled(hasSrc && !isReduce && !isAutoOtsu);
        if (m_spinVecThreshold) m_spinVecThreshold->setEnabled(hasSrc && !isReduce && !isAutoOtsu);
        if (m_grpVecPalette) m_grpVecPalette->setEnabled(hasSrc && isReduce);
        if (m_sliderVecColors) m_sliderVecColors->setEnabled(hasSrc && isReduce);
        if (m_spinVecColors) m_spinVecColors->setEnabled(hasSrc && isReduce);
        if (m_sliderVecSpeckle) m_sliderVecSpeckle->setEnabled(hasSrc);
        if (m_spinVecSpeckle) m_spinVecSpeckle->setEnabled(hasSrc);
        if (m_sliderVecSmooth) m_sliderVecSmooth->setEnabled(hasSrc);
        if (m_spinVecSmooth) m_spinVecSmooth->setEnabled(hasSrc);
        if (m_sliderVecCorners) m_sliderVecCorners->setEnabled(hasSrc);
        if (m_spinVecCorners) m_spinVecCorners->setEnabled(hasSrc);
        if (m_btnVecPreview) m_btnVecPreview->setEnabled(hasSrc);
        if (m_btnVecCreate) m_btnVecCreate->setEnabled(hasSrc);
        updateVecSwatchStyles();
    };

    connect(m_comboVecSource, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_isUpdatingVecUi) return;
        emit vectorizeSourceOrColorsChanged(vectorizeConfig());
    });

    connect(m_btnVecBlackWhite, &QPushButton::clicked, this, [this, updateEnablement, maybeRefreshPreview]() {
        m_isUpdatingVecUi = true;
        m_btnVecBlackWhite->setChecked(true);
        m_btnVecReduceColors->setChecked(false);
        m_isUpdatingVecUi = false;
        updateEnablement();
        maybeRefreshPreview();
    });

    connect(m_btnVecReduceColors, &QPushButton::clicked, this, [this, updateEnablement, maybeRefreshPreview]() {
        m_isUpdatingVecUi = true;
        m_btnVecBlackWhite->setChecked(false);
        m_btnVecReduceColors->setChecked(true);
        m_isUpdatingVecUi = false;
        updateEnablement();
        if (m_vecPalette.empty()) {
            emit vectorizeSourceOrColorsChanged(vectorizeConfig());
        } else {
            maybeRefreshPreview();
        }
    });

    connect(m_chkVecAutoOtsu, &QCheckBox::toggled, this, [this, updateEnablement, maybeRefreshPreview](bool) {
        updateEnablement();
        maybeRefreshPreview();
    });

    connect(m_btnVecPreview, &QPushButton::toggled, this, [this](bool checked) {
        if (m_isUpdatingVecUi) return;
        emit vectorizePreviewRequested(vectorizeConfig(), checked);
    });

    connect(m_btnVecCreate, &QPushButton::clicked, this, [this]() {
        if (!m_vecHasValidSource) return;
        emit vectorizeCreateRequested(vectorizeConfig());
    });

    updateEnablement();
    return panel;
}

void ToolSettingsDock::updateVecSwatchStyles() {
    const bool enabled = m_grpVecPalette && m_grpVecPalette->isEnabled();
    const QString uncheckedBorder = m_isLight ? QStringLiteral("#CBD5E1") : QStringLiteral("#52525B");
    for (size_t i = 0; i < m_vecSwatchButtons.size() && i < m_vecPalette.size(); ++i) {
        auto* btn = m_vecSwatchButtons[i];
        if (!btn) continue;
        const auto& c = m_vecPalette[i];
        const bool sel = btn->isChecked();
        const QString borderCol = sel ? QStringLiteral("#D97724") : uncheckedBorder;
        const int borderPx = sel ? 2 : 1;
        btn->setStyleSheet(QStringLiteral(
            "QToolButton { background-color: rgb(%1, %2, %3); border: %4px solid %5; border-radius: 4px; }"
            "QToolButton:hover:enabled { border: 2px solid #D97724; }"
            "QToolButton:disabled { opacity: 0.4; }"
        ).arg(c.r).arg(c.g).arg(c.b).arg(borderPx).arg(borderCol));
        btn->setEnabled(enabled);
    }
}

void ToolSettingsDock::setVectorizeContext(const QString& sourceSummary,
                                           bool hasValidSource,
                                           const std::vector<geometry::RgbColor>& palette,
                                           const std::vector<bool>& selectedMask,
                                           int detectedOtsu) {
    m_isUpdatingVecUi = true;
    m_vecHasValidSource = hasValidSource;
    m_vecPalette = palette;
    m_vecSelectedMask = selectedMask;
    if (m_vecSelectedMask.size() != m_vecPalette.size()) {
        m_vecSelectedMask.assign(m_vecPalette.size(), false);
        if (!m_vecSelectedMask.empty()) m_vecSelectedMask[0] = true;
    }

    if (m_lblVecSourceInfo) {
        m_lblVecSourceInfo->setText(sourceSummary);
    }
    if (m_chkVecAutoOtsu && m_chkVecAutoOtsu->isChecked() && m_sliderVecThreshold) {
        m_sliderVecThreshold->setValue(std::clamp(detectedOtsu, 0, 255));
    }

    if (m_vecSwatchesGrid && m_vecSwatchesHost) {
        for (auto* btn : m_vecSwatchButtons) {
            if (btn) {
                m_vecSwatchesGrid->removeWidget(btn);
                btn->deleteLater();
            }
        }
        m_vecSwatchButtons.clear();

        constexpr int kCols = 6;
        for (size_t i = 0; i < m_vecPalette.size(); ++i) {
            auto* sw = new QToolButton(m_vecSwatchesHost);
            sw->setCheckable(true);
            sw->setChecked(i < m_vecSelectedMask.size() ? m_vecSelectedMask[i] : false);
            sw->setFixedSize(24, 24);
            const auto& c = m_vecPalette[i];
            sw->setToolTip(tr("RGB(%1, %2, %3) — %4% — click to include/exclude")
                .arg(c.r).arg(c.g).arg(c.b)
                .arg(c.ratio * 100.0, 0, 'f', 1));
            connect(sw, &QToolButton::toggled, this, [this, i](bool checked) {
                if (i < m_vecSelectedMask.size()) {
                    m_vecSelectedMask[i] = checked;
                }
                updateVecSwatchStyles();
                if (!m_isUpdatingVecUi && m_btnVecPreview && m_btnVecPreview->isChecked()) {
                    emit vectorizePreviewRequested(vectorizeConfig(), true);
                }
            });
            m_vecSwatchesGrid->addWidget(sw, static_cast<int>(i) / kCols, static_cast<int>(i) % kCols);
            m_vecSwatchButtons.push_back(sw);
        }
    }

    const bool isReduce = m_btnVecReduceColors && m_btnVecReduceColors->isChecked();
    const bool isAutoOtsu = m_chkVecAutoOtsu && m_chkVecAutoOtsu->isChecked();
    if (m_comboVecSource) m_comboVecSource->setEnabled(hasValidSource);
    if (m_btnVecBlackWhite) m_btnVecBlackWhite->setEnabled(hasValidSource);
    if (m_btnVecReduceColors) m_btnVecReduceColors->setEnabled(hasValidSource);
    if (m_chkVecAutoOtsu) m_chkVecAutoOtsu->setEnabled(hasValidSource && !isReduce);
    if (m_sliderVecThreshold) m_sliderVecThreshold->setEnabled(hasValidSource && !isReduce && !isAutoOtsu);
    if (m_spinVecThreshold) m_spinVecThreshold->setEnabled(hasValidSource && !isReduce && !isAutoOtsu);
    if (m_grpVecPalette) m_grpVecPalette->setEnabled(hasValidSource && isReduce);
    if (m_sliderVecColors) m_sliderVecColors->setEnabled(hasValidSource && isReduce);
    if (m_spinVecColors) m_spinVecColors->setEnabled(hasValidSource && isReduce);
    if (m_sliderVecSpeckle) m_sliderVecSpeckle->setEnabled(hasValidSource);
    if (m_spinVecSpeckle) m_spinVecSpeckle->setEnabled(hasValidSource);
    if (m_sliderVecSmooth) m_sliderVecSmooth->setEnabled(hasValidSource);
    if (m_spinVecSmooth) m_spinVecSmooth->setEnabled(hasValidSource);
    if (m_sliderVecCorners) m_sliderVecCorners->setEnabled(hasValidSource);
    if (m_spinVecCorners) m_spinVecCorners->setEnabled(hasValidSource);
    if (m_btnVecPreview) m_btnVecPreview->setEnabled(hasValidSource);
    if (m_btnVecCreate) m_btnVecCreate->setEnabled(hasValidSource);
    updateVecSwatchStyles();
    m_isUpdatingVecUi = false;
}

void ToolSettingsDock::setVectorizePreviewActive(bool active) {
    if (m_btnVecPreview && m_btnVecPreview->isChecked() != active) {
        QSignalBlocker b(m_btnVecPreview);
        m_btnVecPreview->setChecked(active);
    }
}

VectorizeBitmapConfig ToolSettingsDock::vectorizeConfig() const {
    VectorizeBitmapConfig cfg;
    cfg.sourceMode = m_comboVecSource ? m_comboVecSource->currentIndex() : 0;
    cfg.reduceColors = m_btnVecReduceColors && m_btnVecReduceColors->isChecked();
    cfg.autoOtsu = !m_chkVecAutoOtsu || m_chkVecAutoOtsu->isChecked();
    cfg.threshold = m_sliderVecThreshold ? m_sliderVecThreshold->value() : 128;
    cfg.colorCount = m_sliderVecColors ? m_sliderVecColors->value() : 4;
    cfg.selectedSwatches = m_vecSelectedMask;
    cfg.specklePx = m_sliderVecSpeckle ? m_sliderVecSpeckle->value() : 4;
    cfg.smoothTolerance = m_sliderVecSmooth ? static_cast<double>(m_sliderVecSmooth->value()) / 100.0 : 0.25;
    cfg.cornerThreshold = m_sliderVecCorners ? static_cast<double>(m_sliderVecCorners->value()) / 100.0 : 1.00;
    return cfg;
}

QWidget* ToolSettingsDock::createReliefFromImagePanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("ReliefFromImagePanel"));
    m_relImgPanelRoot = panel;

    m_relImgPreviewTimer = new QTimer(panel);
    m_relImgPreviewTimer->setSingleShot(true);
    m_relImgPreviewTimer->setInterval(85);
    connect(m_relImgPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingRelImgUi && m_relImgHasValidSource) {
            emit reliefFromImagePreviewRequested(reliefFromImageConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: SOURCE BITMAP
    auto* grpSource = new QGroupBox(tr("SOURCE BITMAP"), panel);
    auto* srcLay = new QVBoxLayout(grpSource);
    srcLay->setSpacing(6);

    auto* srcRow = new QHBoxLayout();
    srcRow->setSpacing(6);
    auto* lblSrc = new QLabel(tr("Source"), grpSource);
    lblSrc->setFixedWidth(64);
    m_comboRelImgSource = new QComboBox(grpSource);
    m_comboRelImgSource->addItem(tr("Active Bitmap Layer"));
    m_comboRelImgSource->addItem(tr("All Visible Layers (Merged)"));
    srcRow->addWidget(lblSrc);
    srcRow->addWidget(m_comboRelImgSource, 1);
    srcLay->addLayout(srcRow);

    m_lblRelImgSourceInfo = new QLabel(tr("No active bitmap layer"), grpSource);
    m_lblRelImgSourceInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblRelImgSourceInfo->setWordWrap(true);
    srcLay->addWidget(m_lblRelImgSourceInfo);

    auto* chanRow = new QHBoxLayout();
    chanRow->setSpacing(6);
    auto* lblChan = new QLabel(tr("Channel"), grpSource);
    lblChan->setFixedWidth(64);
    m_comboRelImgChannel = new QComboBox(grpSource);
    m_comboRelImgChannel->addItem(tr("Luminance (Rec. 709)"));
    m_comboRelImgChannel->addItem(tr("Red"));
    m_comboRelImgChannel->addItem(tr("Green"));
    m_comboRelImgChannel->addItem(tr("Blue"));
    m_comboRelImgChannel->addItem(tr("Alpha"));
    chanRow->addWidget(lblChan);
    chanRow->addWidget(m_comboRelImgChannel, 1);
    srcLay->addLayout(chanRow);
    layout->addWidget(grpSource);

    // Card 2: HEIGHT & TONE MAPPING
    auto* grpMap = new QGroupBox(tr("HEIGHT & TONE MAPPING"), panel);
    auto* mapLay = new QVBoxLayout(grpMap);
    mapLay->setSpacing(6);

    auto* zRow = new QHBoxLayout();
    zRow->setSpacing(6);
    zRow->addWidget(new QLabel(tr("Max Z"), grpMap));
    m_spinRelImgMaxZ = new QDoubleSpinBox(grpMap);
    registerDistanceSpin(m_spinRelImgMaxZ, -200.0, 200.0, 0.5, 5.0, SpinUnitKind::CoarseLength);
    zRow->addWidget(m_spinRelImgMaxZ, 1);

    zRow->addWidget(new QLabel(tr("Base Z"), grpMap));
    m_spinRelImgBaseZ = new QDoubleSpinBox(grpMap);
    registerDistanceSpin(m_spinRelImgBaseZ, -200.0, 200.0, 0.25, 0.0, SpinUnitKind::FineLength);
    zRow->addWidget(m_spinRelImgBaseZ, 1);
    mapLay->addLayout(zRow);

    auto relImgDraft = [this]() { scheduleReliefFromImagePreview(false); };
    auto relImgCommit = [this]() { scheduleReliefFromImagePreview(true); };

    addDoubleSliderSpinRow(
        grpMap, mapLay, tr("Gamma"), 68,
        m_sliderRelImgGamma, m_spinRelImgGamma,
        0.20, 3.00, 0.05, 2, 100.0, 1.00, QString(), 68,
        &m_isUpdatingRelImgUi, relImgDraft, relImgCommit);
    addDoubleSliderSpinRow(
        grpMap, mapLay, tr("Pre-Smooth"), 68,
        m_sliderRelImgPreSmooth, m_spinRelImgPreSmooth,
        0.0, 5.0, 0.2, 1, 10.0, 0.0, tr(" px"), 72,
        &m_isUpdatingRelImgUi, relImgDraft, relImgCommit);
    addIntSliderSpinRow(
        grpMap, mapLay, tr("Bas-Relief"), 68,
        m_sliderRelImgBasRelief, m_spinRelImgBasRelief,
        0, 100, 5, 0, QStringLiteral("%"), 64,
        &m_isUpdatingRelImgUi, relImgDraft, relImgCommit);

    m_chkRelImgInvert = new QCheckBox(tr("Invert Depth (Dark High)"), grpMap);
    mapLay->addWidget(m_chkRelImgInvert);

    m_chkRelImgZeroBg = new QCheckBox(tr("Zero Pure Background (Skip Cutoff)"), grpMap);
    mapLay->addWidget(m_chkRelImgZeroBg);

    addIntSliderSpinRow(
        grpMap, mapLay, tr("Threshold"), 68,
        m_sliderRelImgBgThresh, m_spinRelImgBgThresh,
        0, 30, 1, 2, QStringLiteral("%"), 64,
        &m_isUpdatingRelImgUi, relImgDraft, relImgCommit);
    layout->addWidget(grpMap);

    // Card 3: COMBINE MODE
    auto* grpCombine = new QGroupBox(tr("COMBINE MODE"), panel);
    auto* combGrid = new QGridLayout(grpCombine);
    combGrid->setSpacing(5);

    struct CombineDef {
        const char* label;
        const char* iconPath;
    };
    static constexpr CombineDef kCombineDefs[6] = {
        {"Add",        ":/icons/icons/relief/ReliefLayerAdd.svg"},
        {"Subtract",   ":/icons/icons/relief/ReliefLayerSubtract.svg"},
        {"Merge High", ":/icons/icons/relief/ReliefLayerMergeHigh.svg"},
        {"Merge Low",  ":/icons/icons/relief/ReliefLayerMergeLow.svg"},
        {"Multiply",   ":/icons/icons/relief/ReliefLayerMultiply.svg"},
        {"Replace",    ":/icons/icons/relief/ReliefLayerReplace.svg"}
    };

    for (int i = 0; i < 6; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCombineDefs[i].label), grpCombine);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("iconPath", QString::fromLatin1(kCombineDefs[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kCombineDefs[i].iconPath), m_isLight));
        btn->setIconSize(QSize(16, 16));
        m_btnRelImgBlend[i] = btn;
        combGrid->addWidget(btn, i / 3, i % 3);
    }
    layout->addWidget(grpCombine);

    // Preview & Actions
    m_btnRelImgPreview = new QPushButton(tr("Live Preview 3D"), panel);
    m_btnRelImgPreview->setCheckable(true);
    m_btnRelImgPreview->setChecked(true);
    layout->addWidget(m_btnRelImgPreview);

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(6);
    m_btnRelImgCancel = new QPushButton(tr("Cancel"), panel);
    m_btnRelImgApply = new QPushButton(tr("Apply Relief"), panel);
    m_btnRelImgApply->setObjectName(QStringLiteral("BtnPrimaryAction"));
    actionRow->addWidget(m_btnRelImgCancel, 1);
    actionRow->addWidget(m_btnRelImgApply, 1);
    layout->addLayout(actionRow);
    layout->addStretch();

    auto updateEnablement = [this]() {
        const bool hasSrc = m_relImgHasValidSource;
        const bool zeroBg = m_chkRelImgZeroBg && m_chkRelImgZeroBg->isChecked();
        if (m_comboRelImgSource) m_comboRelImgSource->setEnabled(hasSrc);
        if (m_comboRelImgChannel) m_comboRelImgChannel->setEnabled(hasSrc);
        if (m_spinRelImgMaxZ) m_spinRelImgMaxZ->setEnabled(hasSrc);
        if (m_spinRelImgBaseZ) m_spinRelImgBaseZ->setEnabled(hasSrc);
        if (m_sliderRelImgGamma) m_sliderRelImgGamma->setEnabled(hasSrc);
        if (m_spinRelImgGamma) m_spinRelImgGamma->setEnabled(hasSrc);
        if (m_sliderRelImgPreSmooth) m_sliderRelImgPreSmooth->setEnabled(hasSrc);
        if (m_spinRelImgPreSmooth) m_spinRelImgPreSmooth->setEnabled(hasSrc);
        if (m_sliderRelImgBasRelief) m_sliderRelImgBasRelief->setEnabled(hasSrc);
        if (m_spinRelImgBasRelief) m_spinRelImgBasRelief->setEnabled(hasSrc);
        if (m_chkRelImgInvert) m_chkRelImgInvert->setEnabled(hasSrc);
        if (m_chkRelImgZeroBg) m_chkRelImgZeroBg->setEnabled(hasSrc);
        if (m_sliderRelImgBgThresh) m_sliderRelImgBgThresh->setEnabled(hasSrc && zeroBg);
        if (m_spinRelImgBgThresh) m_spinRelImgBgThresh->setEnabled(hasSrc && zeroBg);
        for (int i = 0; i < 6; ++i) {
            if (m_btnRelImgBlend[i]) m_btnRelImgBlend[i]->setEnabled(hasSrc);
        }
        if (m_btnRelImgPreview) m_btnRelImgPreview->setEnabled(hasSrc);
        if (m_btnRelImgApply) m_btnRelImgApply->setEnabled(hasSrc);
    };
    updateEnablement();

    connect(m_comboRelImgSource, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_isUpdatingRelImgUi) return;
        emit reliefFromImageSourceChanged(reliefFromImageConfig());
        scheduleReliefFromImagePreview(true);
    });
    connect(m_comboRelImgChannel, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
    });
    m_spinRelImgMaxZ->setKeyboardTracking(false);
    m_spinRelImgBaseZ->setKeyboardTracking(false);
    connect(m_spinRelImgMaxZ, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double) {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(false);
    });
    connect(m_spinRelImgBaseZ, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double) {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(false);
    });
    connect(m_spinRelImgMaxZ, &QAbstractSpinBox::editingFinished, this, [this]() {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
    });
    connect(m_spinRelImgBaseZ, &QAbstractSpinBox::editingFinished, this, [this]() {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
    });

    connect(m_chkRelImgInvert, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
    });
    connect(m_chkRelImgZeroBg, &QCheckBox::toggled, this, [this, updateEnablement](bool) {
        updateEnablement();
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
    });

    for (int i = 0; i < 6; ++i) {
        connect(m_btnRelImgBlend[i], &QPushButton::clicked, this, [this, i]() {
            m_relImgBlendModeIndex = i;
            for (int j = 0; j < 6; ++j) {
                if (m_btnRelImgBlend[j]) {
                    QSignalBlocker b(m_btnRelImgBlend[j]);
                    m_btnRelImgBlend[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
        });
    }

    connect(m_btnRelImgPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingRelImgUi) scheduleReliefFromImagePreview(true);
    });
    connect(m_btnRelImgCancel, &QPushButton::clicked, this, [this]() {
        if (m_relImgPreviewTimer) m_relImgPreviewTimer->stop();
        emit reliefFromImageCancelRequested();
    });
    connect(m_btnRelImgApply, &QPushButton::clicked, this, [this]() {
        if (m_relImgPreviewTimer) m_relImgPreviewTimer->stop();
        emit reliefFromImageApplyRequested(reliefFromImageConfig());
    });

    return panel;
}

QWidget* ToolSettingsDock::createSmoothReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("SmoothReliefPanel"));
    m_smoothPanelRoot = panel;

    m_smoothPreviewTimer = new QTimer(panel);
    m_smoothPreviewTimer->setSingleShot(true);
    m_smoothPreviewTimer->setInterval(85);
    connect(m_smoothPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingSmoothUi && m_smoothHasRelief) {
            emit smoothReliefPreviewRequested(smoothReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: SMOOTHING ALGORITHM
    auto* grpAlgo = new QGroupBox(tr("SMOOTHING ALGORITHM"), panel);
    auto* algoLay = new QVBoxLayout(grpAlgo);
    algoLay->setSpacing(6);

    auto* modeRow = new QHBoxLayout();
    modeRow->setSpacing(6);
    m_btnSmoothUniform = new QPushButton(tr("Uniform (Standard)"), grpAlgo);
    m_btnSmoothUniform->setCheckable(true);
    m_btnSmoothUniform->setChecked(true);
    m_btnSmoothPreserve = new QPushButton(tr("Preserve Details"), grpAlgo);
    m_btnSmoothPreserve->setCheckable(true);
    modeRow->addWidget(m_btnSmoothUniform, 1);
    modeRow->addWidget(m_btnSmoothPreserve, 1);
    algoLay->addLayout(modeRow);

    auto smoothDraft = [this]() { scheduleSmoothReliefPreview(false); };
    auto smoothCommit = [this]() { scheduleSmoothReliefPreview(true); };

    addDistanceSliderSpinRow(
        grpAlgo, algoLay, tr("Radius"), 72,
        m_sliderSmoothRadius, m_spinSmoothRadius,
        SpinUnitKind::FineLength, 0.2, 15.0, 0.2, 10.0, 1.5, 76,
        &m_isUpdatingSmoothUi, smoothDraft, smoothCommit);
    addIntSliderSpinRow(
        grpAlgo, algoLay, tr("Passes"), 72,
        m_sliderSmoothPasses, m_spinSmoothPasses,
        1, 10, 1, 2, QString(), 64,
        &m_isUpdatingSmoothUi, smoothDraft, smoothCommit);
    addIntSliderSpinRow(
        grpAlgo, algoLay, tr("Edge Guard"), 72,
        m_sliderSmoothEdgeGuard, m_spinSmoothEdgeGuard,
        0, 100, 5, 65, QStringLiteral("%"), 64,
        &m_isUpdatingSmoothUi, smoothDraft, smoothCommit);
    layout->addWidget(grpAlgo);

    // Card 2: TARGET SCOPE
    auto* grpScope = new QGroupBox(tr("TARGET SCOPE"), panel);
    auto* scopeLay = new QVBoxLayout(grpScope);
    scopeLay->setSpacing(6);

    auto* scopeRow = new QHBoxLayout();
    scopeRow->setSpacing(6);
    m_btnSmoothScopeWhole = new QPushButton(tr("Whole Layer"), grpScope);
    m_btnSmoothScopeWhole->setCheckable(true);
    m_btnSmoothScopeWhole->setChecked(true);
    m_btnSmoothScopeVectors = new QPushButton(tr("Selected Vectors"), grpScope);
    m_btnSmoothScopeVectors->setCheckable(true);
    scopeRow->addWidget(m_btnSmoothScopeWhole, 1);
    scopeRow->addWidget(m_btnSmoothScopeVectors, 1);
    scopeLay->addLayout(scopeRow);

    m_lblSmoothScopeInfo = new QLabel(tr("Applying across entire active relief layer."), grpScope);
    m_lblSmoothScopeInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblSmoothScopeInfo->setWordWrap(true);
    scopeLay->addWidget(m_lblSmoothScopeInfo);

    addDistanceSliderSpinRow(
        grpScope, scopeLay, tr("Feather Edge"), 72,
        m_sliderSmoothFeather, m_spinSmoothFeather,
        SpinUnitKind::FineLength, 0.0, 15.0, 0.5, 10.0, 2.0, 76,
        &m_isUpdatingSmoothUi, smoothDraft, smoothCommit);
    layout->addWidget(grpScope);

    // Preview & Actions
    m_btnSmoothPreview = new QPushButton(tr("Live Preview 3D"), panel);
    m_btnSmoothPreview->setCheckable(true);
    m_btnSmoothPreview->setChecked(true);
    layout->addWidget(m_btnSmoothPreview);

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(6);
    m_btnSmoothCancel = new QPushButton(tr("Cancel"), panel);
    m_btnSmoothApply = new QPushButton(tr("Apply Smooth"), panel);
    m_btnSmoothApply->setObjectName(QStringLiteral("BtnPrimaryAction"));
    actionRow->addWidget(m_btnSmoothCancel, 1);
    actionRow->addWidget(m_btnSmoothApply, 1);
    layout->addLayout(actionRow);
    layout->addStretch();

    auto updateEnablement = [this]() {
        const bool hasRel = m_smoothHasRelief;
        const bool preserve = m_btnSmoothPreserve && m_btnSmoothPreserve->isChecked();
        const bool hasVecs = m_smoothClosedVectorCount > 0;
        const bool useVecs = hasVecs && m_btnSmoothScopeVectors && m_btnSmoothScopeVectors->isChecked();

        if (m_btnSmoothUniform) m_btnSmoothUniform->setEnabled(hasRel);
        if (m_btnSmoothPreserve) m_btnSmoothPreserve->setEnabled(hasRel);
        if (m_sliderSmoothRadius) m_sliderSmoothRadius->setEnabled(hasRel);
        if (m_spinSmoothRadius) m_spinSmoothRadius->setEnabled(hasRel);
        if (m_sliderSmoothPasses) m_sliderSmoothPasses->setEnabled(hasRel);
        if (m_spinSmoothPasses) m_spinSmoothPasses->setEnabled(hasRel);
        if (m_sliderSmoothEdgeGuard) m_sliderSmoothEdgeGuard->setEnabled(hasRel && preserve);
        if (m_spinSmoothEdgeGuard) m_spinSmoothEdgeGuard->setEnabled(hasRel && preserve);
        if (m_btnSmoothScopeWhole) m_btnSmoothScopeWhole->setEnabled(hasRel);
        if (m_btnSmoothScopeVectors) m_btnSmoothScopeVectors->setEnabled(hasRel && hasVecs);
        if (m_sliderSmoothFeather) m_sliderSmoothFeather->setEnabled(hasRel && useVecs);
        if (m_spinSmoothFeather) m_spinSmoothFeather->setEnabled(hasRel && useVecs);
        if (m_btnSmoothPreview) m_btnSmoothPreview->setEnabled(hasRel);
        if (m_btnSmoothApply) m_btnSmoothApply->setEnabled(hasRel);
    };
    updateEnablement();

    connect(m_btnSmoothUniform, &QPushButton::clicked, this, [this, updateEnablement]() {
        QSignalBlocker b1(m_btnSmoothUniform);
        QSignalBlocker b2(m_btnSmoothPreserve);
        m_btnSmoothUniform->setChecked(true);
        m_btnSmoothPreserve->setChecked(false);
        updateEnablement();
        if (!m_isUpdatingSmoothUi) scheduleSmoothReliefPreview(true);
    });
    connect(m_btnSmoothPreserve, &QPushButton::clicked, this, [this, updateEnablement]() {
        QSignalBlocker b1(m_btnSmoothUniform);
        QSignalBlocker b2(m_btnSmoothPreserve);
        m_btnSmoothUniform->setChecked(false);
        m_btnSmoothPreserve->setChecked(true);
        updateEnablement();
        if (!m_isUpdatingSmoothUi) scheduleSmoothReliefPreview(true);
    });

    connect(m_btnSmoothScopeWhole, &QPushButton::clicked, this, [this, updateEnablement]() {
        QSignalBlocker b1(m_btnSmoothScopeWhole);
        QSignalBlocker b2(m_btnSmoothScopeVectors);
        m_btnSmoothScopeWhole->setChecked(true);
        m_btnSmoothScopeVectors->setChecked(false);
        if (m_lblSmoothScopeInfo) {
            m_lblSmoothScopeInfo->setText(tr("Applying across entire active relief layer."));
        }
        updateEnablement();
        if (!m_isUpdatingSmoothUi) scheduleSmoothReliefPreview(true);
    });
    connect(m_btnSmoothScopeVectors, &QPushButton::clicked, this, [this, updateEnablement]() {
        if (m_smoothClosedVectorCount == 0) return;
        QSignalBlocker b1(m_btnSmoothScopeWhole);
        QSignalBlocker b2(m_btnSmoothScopeVectors);
        m_btnSmoothScopeWhole->setChecked(false);
        m_btnSmoothScopeVectors->setChecked(true);
        if (m_lblSmoothScopeInfo) {
            m_lblSmoothScopeInfo->setText(tr("Smoothing restricted to %1 selected closed vector(s).")
                .arg(m_smoothClosedVectorCount));
        }
        updateEnablement();
        if (!m_isUpdatingSmoothUi) scheduleSmoothReliefPreview(true);
    });

    connect(m_btnSmoothPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingSmoothUi) scheduleSmoothReliefPreview(true);
    });
    connect(m_btnSmoothCancel, &QPushButton::clicked, this, [this]() {
        if (m_smoothPreviewTimer) m_smoothPreviewTimer->stop();
        emit smoothReliefCancelRequested();
    });
    connect(m_btnSmoothApply, &QPushButton::clicked, this, [this]() {
        if (m_smoothPreviewTimer) m_smoothPreviewTimer->stop();
        emit smoothReliefApplyRequested(smoothReliefConfig());
    });

    return panel;
}

void ToolSettingsDock::setReliefFromImageContext(const QString& sourceSummary, bool hasValidSource) {
    m_isUpdatingRelImgUi = true;
    m_relImgHasValidSource = hasValidSource;
    if (m_lblRelImgSourceInfo) {
        m_lblRelImgSourceInfo->setText(sourceSummary);
    }
    const bool zeroBg = m_chkRelImgZeroBg && m_chkRelImgZeroBg->isChecked();
    if (m_comboRelImgSource) m_comboRelImgSource->setEnabled(hasValidSource);
    if (m_comboRelImgChannel) m_comboRelImgChannel->setEnabled(hasValidSource);
    if (m_spinRelImgMaxZ) m_spinRelImgMaxZ->setEnabled(hasValidSource);
    if (m_spinRelImgBaseZ) m_spinRelImgBaseZ->setEnabled(hasValidSource);
    if (m_sliderRelImgGamma) m_sliderRelImgGamma->setEnabled(hasValidSource);
    if (m_spinRelImgGamma) m_spinRelImgGamma->setEnabled(hasValidSource);
    if (m_sliderRelImgPreSmooth) m_sliderRelImgPreSmooth->setEnabled(hasValidSource);
    if (m_spinRelImgPreSmooth) m_spinRelImgPreSmooth->setEnabled(hasValidSource);
    if (m_sliderRelImgBasRelief) m_sliderRelImgBasRelief->setEnabled(hasValidSource);
    if (m_spinRelImgBasRelief) m_spinRelImgBasRelief->setEnabled(hasValidSource);
    if (m_chkRelImgInvert) m_chkRelImgInvert->setEnabled(hasValidSource);
    if (m_chkRelImgZeroBg) m_chkRelImgZeroBg->setEnabled(hasValidSource);
    if (m_sliderRelImgBgThresh) m_sliderRelImgBgThresh->setEnabled(hasValidSource && zeroBg);
    if (m_spinRelImgBgThresh) m_spinRelImgBgThresh->setEnabled(hasValidSource && zeroBg);
    for (int i = 0; i < 6; ++i) {
        if (m_btnRelImgBlend[i]) m_btnRelImgBlend[i]->setEnabled(hasValidSource);
    }
    if (m_btnRelImgPreview) m_btnRelImgPreview->setEnabled(hasValidSource);
    if (m_btnRelImgApply) m_btnRelImgApply->setEnabled(hasValidSource);
    m_isUpdatingRelImgUi = false;
}

ReliefFromImageConfig ToolSettingsDock::reliefFromImageConfig() const {
    ReliefFromImageConfig cfg;
    cfg.sourceMode = m_comboRelImgSource ? m_comboRelImgSource->currentIndex() : 0;
    cfg.livePreview = !m_btnRelImgPreview || m_btnRelImgPreview->isChecked();

    auto& p = cfg.params;
    p.channel = static_cast<relief::ImageReliefChannel>(
        m_comboRelImgChannel ? std::clamp(m_comboRelImgChannel->currentIndex(), 0, 4) : 0);
    p.maxZ = m_spinRelImgMaxZ ? readDistanceMm(m_spinRelImgMaxZ) : 5.0;
    p.baseZ = m_spinRelImgBaseZ ? readDistanceMm(m_spinRelImgBaseZ) : 0.0;
    p.gamma = m_sliderRelImgGamma ? static_cast<double>(m_sliderRelImgGamma->value()) / 100.0 : 1.0;
    p.preSmoothPx = m_sliderRelImgPreSmooth ? static_cast<double>(m_sliderRelImgPreSmooth->value()) / 10.0 : 0.0;
    p.basReliefStrength = m_sliderRelImgBasRelief ? static_cast<double>(m_sliderRelImgBasRelief->value()) / 100.0 : 0.0;
    p.invert = m_chkRelImgInvert && m_chkRelImgInvert->isChecked();
    p.zeroBackground = m_chkRelImgZeroBg && m_chkRelImgZeroBg->isChecked();
    p.backgroundThreshold = m_sliderRelImgBgThresh ? static_cast<double>(m_sliderRelImgBgThresh->value()) / 100.0 : 0.02;
    p.blendMode = static_cast<relief::BlendMode>(std::clamp(m_relImgBlendModeIndex, 0, 5));
    return cfg;
}

void ToolSettingsDock::setSmoothReliefContext(size_t selectedClosedVectorsCount, bool hasRelief) {
    m_isUpdatingSmoothUi = true;
    m_smoothClosedVectorCount = selectedClosedVectorsCount;
    m_smoothHasRelief = hasRelief;

    const bool hasVecs = selectedClosedVectorsCount > 0;
    if (m_btnSmoothScopeWhole && m_btnSmoothScopeVectors) {
        m_btnSmoothScopeWhole->setChecked(!hasVecs);
        m_btnSmoothScopeVectors->setChecked(hasVecs);
    }
    if (m_lblSmoothScopeInfo) {
        m_lblSmoothScopeInfo->setText(hasVecs
            ? tr("Smoothing restricted to %1 selected closed vector(s).").arg(selectedClosedVectorsCount)
            : tr("Applying across entire active relief layer."));
    }

    const bool preserve = m_btnSmoothPreserve && m_btnSmoothPreserve->isChecked();
    const bool useVecs = hasVecs && m_btnSmoothScopeVectors && m_btnSmoothScopeVectors->isChecked();
    if (m_btnSmoothUniform) m_btnSmoothUniform->setEnabled(hasRelief);
    if (m_btnSmoothPreserve) m_btnSmoothPreserve->setEnabled(hasRelief);
    if (m_sliderSmoothRadius) m_sliderSmoothRadius->setEnabled(hasRelief);
    if (m_spinSmoothRadius) m_spinSmoothRadius->setEnabled(hasRelief);
    if (m_sliderSmoothPasses) m_sliderSmoothPasses->setEnabled(hasRelief);
    if (m_spinSmoothPasses) m_spinSmoothPasses->setEnabled(hasRelief);
    if (m_sliderSmoothEdgeGuard) m_sliderSmoothEdgeGuard->setEnabled(hasRelief && preserve);
    if (m_spinSmoothEdgeGuard) m_spinSmoothEdgeGuard->setEnabled(hasRelief && preserve);
    if (m_btnSmoothScopeWhole) m_btnSmoothScopeWhole->setEnabled(hasRelief);
    if (m_btnSmoothScopeVectors) m_btnSmoothScopeVectors->setEnabled(hasRelief && hasVecs);
    if (m_sliderSmoothFeather) m_sliderSmoothFeather->setEnabled(hasRelief && useVecs);
    if (m_spinSmoothFeather) m_spinSmoothFeather->setEnabled(hasRelief && useVecs);
    if (m_btnSmoothPreview) m_btnSmoothPreview->setEnabled(hasRelief);
    if (m_btnSmoothApply) m_btnSmoothApply->setEnabled(hasRelief);
    m_isUpdatingSmoothUi = false;
}

SmoothReliefConfig ToolSettingsDock::smoothReliefConfig() const {
    SmoothReliefConfig cfg;
    cfg.livePreview = !m_btnSmoothPreview || m_btnSmoothPreview->isChecked();
    cfg.params.mode = (m_btnSmoothPreserve && m_btnSmoothPreserve->isChecked())
        ? relief::SmoothMode::PreserveDetails
        : relief::SmoothMode::Uniform;
    cfg.params.radiusMm = m_spinSmoothRadius ? readDistanceMm(m_spinSmoothRadius) : 1.5;
    cfg.params.passes = m_sliderSmoothPasses ? m_sliderSmoothPasses->value() : 2;
    cfg.params.detailPreservation = m_sliderSmoothEdgeGuard ? static_cast<double>(m_sliderSmoothEdgeGuard->value()) / 100.0 : 0.65;
    cfg.params.clipToVectors = (m_smoothClosedVectorCount > 0) && m_btnSmoothScopeVectors && m_btnSmoothScopeVectors->isChecked();
    cfg.params.featherMm = m_spinSmoothFeather ? readDistanceMm(m_spinSmoothFeather) : 2.0;
    return cfg;
}

void ToolSettingsDock::scheduleReliefFromImagePreview(bool immediate) {
    if (!m_relImgHasValidSource) return;
    if (immediate) {
        if (m_relImgPreviewTimer) m_relImgPreviewTimer->stop();
        emit reliefFromImagePreviewRequested(reliefFromImageConfig());
    } else if (m_relImgPreviewTimer) {
        m_relImgPreviewTimer->start();
    }
}

void ToolSettingsDock::scheduleSmoothReliefPreview(bool immediate) {
    if (!m_smoothHasRelief) return;
    if (immediate) {
        if (m_smoothPreviewTimer) m_smoothPreviewTimer->stop();
        emit smoothReliefPreviewRequested(smoothReliefConfig());
    } else if (m_smoothPreviewTimer) {
        m_smoothPreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createShapeEditorPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("ShapeEditorPanel"));
    m_shapePanelRoot = panel;

    m_shapePreviewTimer = new QTimer(panel);
    m_shapePreviewTimer->setSingleShot(true);
    m_shapePreviewTimer->setInterval(85);
    connect(m_shapePreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingShapeUi && m_shapeClosedVectorCount > 0) {
            emit shapeEditorPreviewRequested(shapeEditorConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: TARGET & SHAPE PROFILE
    auto* grpProfile = new QGroupBox(tr("TARGET & SHAPE PROFILE"), panel);
    auto* profileLay = new QVBoxLayout(grpProfile);
    profileLay->setSpacing(6);

    m_lblShapeTargetInfo = new QLabel(tr("Select one or more closed vectors."), grpProfile);
    m_lblShapeTargetInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblShapeTargetInfo->setWordWrap(true);
    profileLay->addWidget(m_lblShapeTargetInfo);

    auto* profGrid = new QGridLayout();
    profGrid->setSpacing(5);
    struct ProfileDef {
        const char* label;
        const char* iconPath;
    };
    static constexpr ProfileDef kProfiles[4] = {
        {"Dome",    ":/icons/icons/relief/ShapeDome.svg"},
        {"Pyramid", ":/icons/icons/relief/ShapePyramid.svg"},
        {"Cone",    ":/icons/icons/relief/ShapeCone.svg"},
        {"Flat",    ":/icons/icons/relief/ShapeFlat.svg"}
    };
    for (int i = 0; i < 4; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kProfiles[i].label), grpProfile);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("iconPath", QString::fromLatin1(kProfiles[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kProfiles[i].iconPath), m_isLight));
        btn->setIconSize(QSize(18, 18));
        m_btnShapeProfile[i] = btn;
        profGrid->addWidget(btn, i / 2, i % 2);
    }
    profileLay->addLayout(profGrid);
    layout->addWidget(grpProfile);

    // Card 2: SHAPE PARAMETERS
    auto* grpParams = new QGroupBox(tr("SHAPE PARAMETERS"), panel);
    auto* paramsLay = new QVBoxLayout(grpParams);
    paramsLay->setSpacing(6);

    auto shapeDraft = [this]() { scheduleShapeEditorPreview(false); };
    auto shapeCommit = [this]() { scheduleShapeEditorPreview(true); };

    auto grabLastRowLabel = [](QVBoxLayout* lay) -> QLabel* {
        if (!lay || lay->count() == 0) return nullptr;
        auto* rowLay = lay->itemAt(lay->count() - 1)->layout();
        if (!rowLay || rowLay->count() == 0) return nullptr;
        return qobject_cast<QLabel*>(rowLay->itemAt(0)->widget());
    };

    addDoubleSliderSpinRow(
        grpParams, paramsLay, tr("Angle"), 76,
        m_sliderShapeAngle, m_spinShapeAngle,
        0.1, 89.9, 0.5, 1, 10.0, 45.0, QStringLiteral("°"), 74,
        &m_isUpdatingShapeUi, shapeDraft, shapeCommit);
    m_lblShapeAngle = grabLastRowLabel(paramsLay);

    addDistanceSliderSpinRow(
        grpParams, paramsLay, tr("Cone Height"), 76,
        m_sliderShapeConeH, m_spinShapeConeH,
        SpinUnitKind::CoarseLength, 0.1, 100.0, 0.5, 10.0, 10.0, 74,
        &m_isUpdatingShapeUi, shapeDraft, shapeCommit);
    m_lblShapeConeH = grabLastRowLabel(paramsLay);

    addDistanceSliderSpinRow(
        grpParams, paramsLay, tr("Start Height"), 76,
        m_sliderShapeStartH, m_spinShapeStartH,
        SpinUnitKind::CoarseLength, -50.0, 100.0, 0.5, 10.0, 0.0, 74,
        &m_isUpdatingShapeUi, shapeDraft, shapeCommit);

    addDoubleSliderSpinRow(
        grpParams, paramsLay, tr("Draft Angle"), 76,
        m_sliderShapeDraft, m_spinShapeDraft,
        0.0, 45.0, 0.5, 1, 10.0, 0.0, QStringLiteral("°"), 74,
        &m_isUpdatingShapeUi, shapeDraft, shapeCommit);

    auto* radRow = new QHBoxLayout();
    radRow->setSpacing(6);
    m_chkShapeAutoRadius = new QCheckBox(tr("Auto Radius"), grpParams);
    m_chkShapeAutoRadius->setChecked(true);
    m_spinShapeRadius = new QDoubleSpinBox(grpParams);
    registerDistanceSpin(m_spinShapeRadius, 0.1, 1000.0, 1.0, 20.0, SpinUnitKind::CoarseLength);
    m_spinShapeRadius->setKeyboardTracking(false);
    radRow->addWidget(m_chkShapeAutoRadius);
    radRow->addWidget(m_spinShapeRadius, 1);
    paramsLay->addLayout(radRow);

    auto* apexRow = new QHBoxLayout();
    apexRow->setSpacing(4);
    m_chkShapeAutoApex = new QCheckBox(tr("Auto Apex"), grpParams);
    m_chkShapeAutoApex->setChecked(true);
    m_spinShapeApexX = new QDoubleSpinBox(grpParams);
    registerDistanceSpin(m_spinShapeApexX, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    m_spinShapeApexX->setPrefix(QStringLiteral("X "));
    m_spinShapeApexX->setKeyboardTracking(false);
    m_spinShapeApexY = new QDoubleSpinBox(grpParams);
    registerDistanceSpin(m_spinShapeApexY, -10000.0, 10000.0, 1.0, 0.0, SpinUnitKind::CoarseLength);
    m_spinShapeApexY->setPrefix(QStringLiteral("Y "));
    m_spinShapeApexY->setKeyboardTracking(false);
    apexRow->addWidget(m_chkShapeAutoApex);
    apexRow->addWidget(m_spinShapeApexX, 1);
    apexRow->addWidget(m_spinShapeApexY, 1);
    paramsLay->addLayout(apexRow);
    layout->addWidget(grpParams);

    // Card 3: HEIGHT LIMIT & COMBINE MODE
    auto* grpLimitComb = new QGroupBox(tr("HEIGHT LIMIT & COMBINE MODE"), panel);
    auto* limitCombLay = new QVBoxLayout(grpLimitComb);
    limitCombLay->setSpacing(6);

    auto* limitRow = new QHBoxLayout();
    limitRow->setSpacing(5);
    static constexpr const char* kLimitLabels[3] = {"No Limit", "Limit To", "Scale To"};
    for (int i = 0; i < 3; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kLimitLabels[i]), grpLimitComb);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnShapeLimit[i] = btn;
        limitRow->addWidget(btn, 1);
    }
    limitCombLay->addLayout(limitRow);

    addDistanceSliderSpinRow(
        grpLimitComb, limitCombLay, tr("Limit Height"), 76,
        m_sliderShapeLimitH, m_spinShapeLimitH,
        SpinUnitKind::CoarseLength, -50.0, 100.0, 0.5, 10.0, 10.0, 74,
        &m_isUpdatingShapeUi, shapeDraft, shapeCommit);
    m_lblShapeLimitH = grabLastRowLabel(limitCombLay);

    auto* combGrid = new QGridLayout();
    combGrid->setSpacing(5);
    struct CombineDef {
        const char* label;
        const char* iconPath;
    };
    static constexpr CombineDef kCombineDefs[6] = {
        {"Add",        ":/icons/icons/relief/ReliefLayerAdd.svg"},
        {"Subtract",   ":/icons/icons/relief/ReliefLayerSubtract.svg"},
        {"Merge High", ":/icons/icons/relief/ReliefLayerMergeHigh.svg"},
        {"Merge Low",  ":/icons/icons/relief/ReliefLayerMergeLow.svg"},
        {"Multiply",   ":/icons/icons/relief/ReliefLayerMultiply.svg"},
        {"Replace",    ":/icons/icons/relief/ReliefLayerReplace.svg"}
    };
    for (int i = 0; i < 6; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCombineDefs[i].label), grpLimitComb);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("iconPath", QString::fromLatin1(kCombineDefs[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kCombineDefs[i].iconPath), m_isLight));
        btn->setIconSize(QSize(16, 16));
        m_btnShapeBlend[i] = btn;
        combGrid->addWidget(btn, i / 3, i % 3);
    }
    limitCombLay->addLayout(combGrid);
    layout->addWidget(grpLimitComb);

    // Preview & Actions
    m_btnShapePreview = new QPushButton(tr("Live Preview 3D"), panel);
    m_btnShapePreview->setCheckable(true);
    m_btnShapePreview->setChecked(true);
    layout->addWidget(m_btnShapePreview);

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(6);
    m_btnShapeApply = new QPushButton(tr("Apply"), panel);
    m_btnShapeApply->setObjectName(QStringLiteral("BtnPrimaryAction"));
    m_btnShapeReset = new QPushButton(tr("Reset"), panel);
    m_btnShapeClose = new QPushButton(tr("Close"), panel);
    actionRow->addWidget(m_btnShapeApply, 2);
    actionRow->addWidget(m_btnShapeReset, 1);
    actionRow->addWidget(m_btnShapeClose, 1);
    layout->addLayout(actionRow);
    layout->addStretch();

    updateShapeEditorEnablement();

    for (int i = 0; i < 4; ++i) {
        connect(m_btnShapeProfile[i], &QPushButton::clicked, this, [this, i]() {
            m_shapeProfileIndex = i;
            for (int j = 0; j < 4; ++j) {
                if (m_btnShapeProfile[j]) {
                    QSignalBlocker b(m_btnShapeProfile[j]);
                    m_btnShapeProfile[j]->setChecked(j == i);
                }
            }
            updateShapeEditorEnablement();
            if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
        });
    }

    for (int i = 0; i < 3; ++i) {
        connect(m_btnShapeLimit[i], &QPushButton::clicked, this, [this, i]() {
            m_shapeLimitIndex = i;
            for (int j = 0; j < 3; ++j) {
                if (m_btnShapeLimit[j]) {
                    QSignalBlocker b(m_btnShapeLimit[j]);
                    m_btnShapeLimit[j]->setChecked(j == i);
                }
            }
            updateShapeEditorEnablement();
            if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
        });
    }

    for (int i = 0; i < 6; ++i) {
        connect(m_btnShapeBlend[i], &QPushButton::clicked, this, [this, i]() {
            m_shapeBlendModeIndex = i;
            for (int j = 0; j < 6; ++j) {
                if (m_btnShapeBlend[j]) {
                    QSignalBlocker b(m_btnShapeBlend[j]);
                    m_btnShapeBlend[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
        });
    }

    connect(m_chkShapeAutoRadius, &QCheckBox::toggled, this, [this](bool) {
        updateShapeEditorEnablement();
        if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
    });
    connect(m_spinShapeRadius, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) {
        if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
    });

    connect(m_chkShapeAutoApex, &QCheckBox::toggled, this, [this](bool) {
        updateShapeEditorEnablement();
        if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
    });
    connect(m_spinShapeApexX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) {
        if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
    });
    connect(m_spinShapeApexY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) {
        if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
    });

    connect(m_btnShapePreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingShapeUi) scheduleShapeEditorPreview(true);
    });
    connect(m_btnShapeApply, &QPushButton::clicked, this, [this]() {
        if (m_shapePreviewTimer) m_shapePreviewTimer->stop();
        emit shapeEditorApplyRequested(shapeEditorConfig());
    });
    connect(m_btnShapeReset, &QPushButton::clicked, this, [this]() {
        resetShapeEditorConfig();
        scheduleShapeEditorPreview(true);
    });
    connect(m_btnShapeClose, &QPushButton::clicked, this, [this]() {
        if (m_shapePreviewTimer) m_shapePreviewTimer->stop();
        emit shapeEditorCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateShapeEditorEnablement() {
    const bool hasTarget = (m_shapeClosedVectorCount > 0);
    const bool useAngle = (m_shapeProfileIndex == 0 || m_shapeProfileIndex == 1);
    const bool isCone = (m_shapeProfileIndex == 2);
    const bool manualRadius = m_chkShapeAutoRadius && !m_chkShapeAutoRadius->isChecked();
    const bool manualApex = isCone && m_chkShapeAutoApex && !m_chkShapeAutoApex->isChecked();
    const bool useLimit = (m_shapeLimitIndex != 0);

    if (m_lblShapeAngle) m_lblShapeAngle->setEnabled(useAngle);
    if (m_sliderShapeAngle) m_sliderShapeAngle->setEnabled(useAngle);
    if (m_spinShapeAngle) m_spinShapeAngle->setEnabled(useAngle);

    if (m_lblShapeConeH) m_lblShapeConeH->setEnabled(isCone);
    if (m_sliderShapeConeH) m_sliderShapeConeH->setEnabled(isCone);
    if (m_spinShapeConeH) m_spinShapeConeH->setEnabled(isCone);

    if (m_spinShapeRadius) m_spinShapeRadius->setEnabled(manualRadius);

    if (m_chkShapeAutoApex) m_chkShapeAutoApex->setEnabled(isCone);
    if (m_spinShapeApexX) m_spinShapeApexX->setEnabled(manualApex);
    if (m_spinShapeApexY) m_spinShapeApexY->setEnabled(manualApex);

    if (m_lblShapeLimitH) m_lblShapeLimitH->setEnabled(useLimit);
    if (m_sliderShapeLimitH) m_sliderShapeLimitH->setEnabled(useLimit);
    if (m_spinShapeLimitH) m_spinShapeLimitH->setEnabled(useLimit);

    if (m_btnShapeApply) m_btnShapeApply->setEnabled(hasTarget);
}

void ToolSettingsDock::setShapeEditorContext(
    size_t selectedClosedVectorsCount,
    const core::StockMaterial& stock
) {
    m_shapeClosedVectorCount = selectedClosedVectorsCount;
    m_isUpdatingShapeUi = true;

    const auto bounds = stock.physicalBounds();
    if (m_spinShapeApexX && m_spinShapeApexY) {
        m_spinShapeApexX->setRange(bounds.minPoint.x - 1000.0, bounds.maxPoint.x + 1000.0);
        m_spinShapeApexY->setRange(bounds.minPoint.y - 1000.0, bounds.maxPoint.y + 1000.0);
    }

    if (m_lblShapeTargetInfo) {
        if (selectedClosedVectorsCount == 0) {
            m_lblShapeTargetInfo->setText(tr("Select one or more closed vectors to model shapes."));
        } else if (selectedClosedVectorsCount == 1) {
            m_lblShapeTargetInfo->setText(tr("1 closed vector selected (live 3D relief active)."));
        } else {
            m_lblShapeTargetInfo->setText(tr("%1 closed vectors selected (islands preserved via even-odd rule).")
                .arg(selectedClosedVectorsCount));
        }
    }

    updateShapeEditorEnablement();
    m_isUpdatingShapeUi = false;
}

ShapeEditorConfig ToolSettingsDock::shapeEditorConfig() const {
    ShapeEditorConfig cfg;
    cfg.livePreview = !m_btnShapePreview || m_btnShapePreview->isChecked();
    switch (m_shapeProfileIndex) {
        case 1: cfg.params.profileType = relief::ShapeProfileType::Pyramid; break;
        case 2: cfg.params.profileType = relief::ShapeProfileType::Cone; break;
        case 3: cfg.params.profileType = relief::ShapeProfileType::Flat; break;
        default: cfg.params.profileType = relief::ShapeProfileType::Dome; break;
    }
    cfg.params.angleDeg = m_spinShapeAngle ? m_spinShapeAngle->value() : 45.0;
    cfg.params.coneMaxHeight = m_spinShapeConeH ? readDistanceMm(m_spinShapeConeH) : 10.0;
    cfg.params.startHeight = m_spinShapeStartH ? readDistanceMm(m_spinShapeStartH) : 0.0;
    cfg.params.draftAngleDeg = m_spinShapeDraft ? m_spinShapeDraft->value() : 0.0;
    const bool autoRad = !m_chkShapeAutoRadius || m_chkShapeAutoRadius->isChecked();
    cfg.params.customRadius = autoRad ? 0.0 : (m_spinShapeRadius ? readDistanceMm(m_spinShapeRadius) : 0.0);
    cfg.params.autoConeCenter = !m_chkShapeAutoApex || m_chkShapeAutoApex->isChecked();
    cfg.params.coneCenter = core::Point2D(
        m_spinShapeApexX ? readDistanceMm(m_spinShapeApexX) : 0.0,
        m_spinShapeApexY ? readDistanceMm(m_spinShapeApexY) : 0.0
    );
    switch (m_shapeLimitIndex) {
        case 1: cfg.params.limitMode = relief::HeightLimitMode::LimitToHeight; break;
        case 2: cfg.params.limitMode = relief::HeightLimitMode::ScaleToHeight; break;
        default: cfg.params.limitMode = relief::HeightLimitMode::NoLimit; break;
    }
    cfg.params.limitHeight = m_spinShapeLimitH ? readDistanceMm(m_spinShapeLimitH) : 10.0;

    static constexpr relief::BlendMode kModes[6] = {
        relief::BlendMode::Add,
        relief::BlendMode::Subtract,
        relief::BlendMode::MergeHigh,
        relief::BlendMode::MergeLow,
        relief::BlendMode::Multiply,
        relief::BlendMode::Replace
    };
    cfg.blendMode = kModes[std::clamp(m_shapeBlendModeIndex, 0, 5)];
    return cfg;
}

void ToolSettingsDock::setShapeEditorConfig(const ShapeEditorConfig& config) {
    m_isUpdatingShapeUi = true;
    switch (config.params.profileType) {
        case relief::ShapeProfileType::Dome: m_shapeProfileIndex = 0; break;
        case relief::ShapeProfileType::Pyramid: m_shapeProfileIndex = 1; break;
        case relief::ShapeProfileType::Cone: m_shapeProfileIndex = 2; break;
        case relief::ShapeProfileType::Flat: m_shapeProfileIndex = 3; break;
    }
    for (int i = 0; i < 4; ++i) {
        if (m_btnShapeProfile[i]) m_btnShapeProfile[i]->setChecked(i == m_shapeProfileIndex);
    }

    if (m_spinShapeAngle) m_spinShapeAngle->setValue(config.params.angleDeg);
    if (m_sliderShapeAngle) m_sliderShapeAngle->setValue(static_cast<int>(std::lround(config.params.angleDeg * 10.0)));
    writeDistanceSliderMm(m_sliderShapeConeH, 10.0, m_spinShapeConeH, config.params.coneMaxHeight);
    writeDistanceSliderMm(m_sliderShapeStartH, 10.0, m_spinShapeStartH, config.params.startHeight);
    if (m_spinShapeDraft) m_spinShapeDraft->setValue(config.params.draftAngleDeg);
    if (m_sliderShapeDraft) m_sliderShapeDraft->setValue(static_cast<int>(std::lround(config.params.draftAngleDeg * 10.0)));

    const bool autoRad = (config.params.customRadius <= 0.0);
    if (m_chkShapeAutoRadius) m_chkShapeAutoRadius->setChecked(autoRad);
    if (m_spinShapeRadius && config.params.customRadius > 0.0) writeDistanceMm(m_spinShapeRadius, config.params.customRadius);

    if (m_chkShapeAutoApex) m_chkShapeAutoApex->setChecked(config.params.autoConeCenter);
    if (m_spinShapeApexX) writeDistanceMm(m_spinShapeApexX, config.params.coneCenter.x);
    if (m_spinShapeApexY) writeDistanceMm(m_spinShapeApexY, config.params.coneCenter.y);

    switch (config.params.limitMode) {
        case relief::HeightLimitMode::NoLimit: m_shapeLimitIndex = 0; break;
        case relief::HeightLimitMode::LimitToHeight: m_shapeLimitIndex = 1; break;
        case relief::HeightLimitMode::ScaleToHeight: m_shapeLimitIndex = 2; break;
    }
    for (int i = 0; i < 3; ++i) {
        if (m_btnShapeLimit[i]) m_btnShapeLimit[i]->setChecked(i == m_shapeLimitIndex);
    }
    writeDistanceSliderMm(m_sliderShapeLimitH, 10.0, m_spinShapeLimitH, config.params.limitHeight);

    m_shapeBlendModeIndex = static_cast<int>(config.blendMode);
    for (int i = 0; i < 6; ++i) {
        if (m_btnShapeBlend[i]) m_btnShapeBlend[i]->setChecked(i == m_shapeBlendModeIndex);
    }

    if (m_btnShapePreview) m_btnShapePreview->setChecked(config.livePreview);
    updateShapeEditorEnablement();
    m_isUpdatingShapeUi = false;
}

void ToolSettingsDock::resetShapeEditorConfig() {
    ShapeEditorConfig def;
    if (m_btnShapePreview) def.livePreview = m_btnShapePreview->isChecked();
    setShapeEditorConfig(def);
}

void ToolSettingsDock::scheduleShapeEditorPreview(bool immediate) {
    if (m_shapeClosedVectorCount == 0) {
        if (m_shapePreviewTimer) m_shapePreviewTimer->stop();
        emit shapeEditorPreviewRequested(shapeEditorConfig());
        return;
    }
    if (immediate) {
        if (m_shapePreviewTimer) m_shapePreviewTimer->stop();
        emit shapeEditorPreviewRequested(shapeEditorConfig());
    } else if (m_shapePreviewTimer) {
        m_shapePreviewTimer->start();
    }
}

namespace {

void setSlotStatusBadge(QLabel* lbl, const QString& text, const char* state) {
    if (!lbl) return;
    lbl->setText(text);
    lbl->setProperty("statusState", QString::fromLatin1(state));
    if (lbl->style()) {
        lbl->style()->unpolish(lbl);
        lbl->style()->polish(lbl);
    }
}

} // namespace

QWidget* ToolSettingsDock::createExtrudeReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("ExtrudeReliefPanel"));
    m_extrudePanelRoot = panel;

    m_extrudePreviewTimer = new QTimer(panel);
    m_extrudePreviewTimer->setSingleShot(true);
    m_extrudePreviewTimer->setInterval(85);
    connect(m_extrudePreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingExtrudeUi) {
            emit extrudePreviewRequested(extrudeReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: DRIVE & PROFILES
    auto* grpSlots = new QGroupBox(tr("DRIVE & PROFILES"), panel);
    auto* slotsLay = new QVBoxLayout(grpSlots);
    slotsLay->setSpacing(6);

    auto makeSlotRow = [&](const QString& title,
                           QLabel*& outStatus,
                           QPushButton* outToggleFlip,
                           const QString& flipText,
                           int roleId,
                           QPushButton*& outClear,
                           const QString& initialMsg,
                           const char* initialState) {
        auto* card = new QFrame(grpSlots);
        card->setObjectName(QStringLiteral("SlotCard"));
        auto* rowLay = new QHBoxLayout(card);
        rowLay->setContentsMargins(7, 5, 7, 5);
        rowLay->setSpacing(6);

        auto* metaLay = new QVBoxLayout();
        metaLay->setSpacing(2);
        auto* lblTitle = new QLabel(title, card);
        lblTitle->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 11px;"));
        outStatus = new QLabel(initialMsg, card);
        outStatus->setObjectName(QStringLiteral("SlotStatusPill"));
        outStatus->setProperty("statusState", QString::fromLatin1(initialState));
        outStatus->setWordWrap(true);
        metaLay->addWidget(lblTitle);
        metaLay->addWidget(outStatus);
        rowLay->addLayout(metaLay, 1);

        auto* btnLay = new QHBoxLayout();
        btnLay->setSpacing(3);
        if (outToggleFlip) {
            outToggleFlip->setParent(card);
            outToggleFlip->setText(flipText);
            outToggleFlip->setCheckable(true);
            outToggleFlip->setMinimumWidth(34);
            btnLay->addWidget(outToggleFlip);
        }
        auto* btnSel = new QPushButton(tr("Select"), card);
        btnSel->setMinimumWidth(46);
        connect(btnSel, &QPushButton::clicked, this, [this, roleId]() {
            emit extrudeSelectRoleRequested(roleId);
        });
        btnLay->addWidget(btnSel);

        outClear = new QPushButton(tr("Clear"), card);
        outClear->setMinimumWidth(42);
        btnLay->addWidget(outClear);

        rowLay->addLayout(btnLay);
        slotsLay->addWidget(card);
    };

    m_btnExtrudeRevDrive = new QPushButton();
    m_btnExtrudeRevDrive->setToolTip(tr("Non-destructively reverse Drive Curve evaluation direction"));
    makeSlotRow(tr("Drive Curve(s)"), m_lblExtrudeDriveStatus,
                m_btnExtrudeRevDrive, tr("Rev"), 0, m_btnExtrudeClearDrive,
                tr("No drive curve assigned"), "missing");

    m_btnExtrudeFlipStart = new QPushButton();
    m_btnExtrudeFlipStart->setToolTip(tr("Non-destructively flip Start Profile left-to-right"));
    makeSlotRow(tr("Start Cross-Section"), m_lblExtrudeStartStatus,
                m_btnExtrudeFlipStart, tr("Flip"), 1, m_btnExtrudeClearStart,
                tr("Select an open profile curve"), "missing");

    m_btnExtrudeFlipEnd = new QPushButton();
    m_btnExtrudeFlipEnd->setToolTip(tr("Non-destructively flip End Profile left-to-right"));
    makeSlotRow(tr("End Profile (Optional)"), m_lblExtrudeEndStatus,
                m_btnExtrudeFlipEnd, tr("Flip"), 2, m_btnExtrudeClearEnd,
                tr("Not assigned (uses Start)"), "optional");

    makeSlotRow(tr("Z Modulation (Optional)"), m_lblExtrudeZModStatus,
                nullptr, QString(), 3, m_btnExtrudeClearZMod,
                tr("Constant 100%"), "optional");

    layout->addWidget(grpSlots);

    // Card 2: ORIENTATION & CORNERS
    auto* grpOrient = new QGroupBox(tr("ORIENTATION & CORNERS"), panel);
    auto* orientLay = new QVBoxLayout(grpOrient);
    orientLay->setSpacing(6);

    auto* alignRow = new QHBoxLayout();
    alignRow->setSpacing(5);
    static constexpr const char* kAlignLabels[3] = {"Center", "Inside", "Outside"};
    for (int i = 0; i < 3; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kAlignLabels[i]), grpOrient);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnExtrudeAlign[i] = btn;
        alignRow->addWidget(btn, 1);
    }
    orientLay->addLayout(alignRow);

    auto* cornerRow = new QHBoxLayout();
    cornerRow->setSpacing(5);
    static constexpr const char* kCornerLabels[2] = {"Square (Miter)", "Round Corners"};
    for (int i = 0; i < 2; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCornerLabels[i]), grpOrient);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnExtrudeCorner[i] = btn;
        cornerRow->addWidget(btn, 1);
    }
    orientLay->addLayout(cornerRow);

    m_chkExtrudeMirrorHalf = new QCheckBox(tr("Mirror Half-Profile (Symmetric)"), grpOrient);
    orientLay->addWidget(m_chkExtrudeMirrorHalf);

    auto extDraft = [this]() { scheduleExtrudePreview(false); };
    auto extCommit = [this]() { scheduleExtrudePreview(true); };

    addDoubleSliderSpinRow(
        grpOrient, orientLay, tr("Height Scale"), 78,
        m_sliderExtrudeScale, m_spinExtrudeScale,
        0.10, 5.00, 0.05, 2, 100.0, 1.00, tr(" x"), 74,
        &m_isUpdatingExtrudeUi, extDraft, extCommit);

    addDistanceSliderSpinRow(
        grpOrient, orientLay, tr("Base Z Offset"), 78,
        m_sliderExtrudeZOffset, m_spinExtrudeZOffset,
        SpinUnitKind::CoarseLength, -50.0, 100.0, 0.5, 10.0, 0.0, 74,
        &m_isUpdatingExtrudeUi, extDraft, extCommit);

    layout->addWidget(grpOrient);

    // Card 3: COMBINE MODE
    auto* grpComb = new QGroupBox(tr("COMBINE MODE"), panel);
    auto* combLay = new QVBoxLayout(grpComb);
    combLay->setSpacing(5);
    auto* combGrid = new QGridLayout();
    combGrid->setSpacing(5);
    struct CombineDef { const char* label; const char* iconPath; };
    static constexpr CombineDef kCombineDefs[6] = {
        {"Add",        ":/icons/icons/relief/ReliefLayerAdd.svg"},
        {"Subtract",   ":/icons/icons/relief/ReliefLayerSubtract.svg"},
        {"Merge High", ":/icons/icons/relief/ReliefLayerMergeHigh.svg"},
        {"Merge Low",  ":/icons/icons/relief/ReliefLayerMergeLow.svg"},
        {"Multiply",   ":/icons/icons/relief/ReliefLayerMultiply.svg"},
        {"Replace",    ":/icons/icons/relief/ReliefLayerReplace.svg"}
    };
    for (int i = 0; i < 6; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCombineDefs[i].label), grpComb);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("iconPath", QString::fromLatin1(kCombineDefs[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kCombineDefs[i].iconPath), m_isLight));
        btn->setIconSize(QSize(16, 16));
        m_btnExtrudeBlend[i] = btn;
        combGrid->addWidget(btn, i / 3, i % 3);
    }
    combLay->addLayout(combGrid);
    layout->addWidget(grpComb);

    m_btnExtrudePreview = new QPushButton(tr("Live Preview 3D"), panel);
    m_btnExtrudePreview->setCheckable(true);
    m_btnExtrudePreview->setChecked(true);
    layout->addWidget(m_btnExtrudePreview);

    auto* actRow = new QHBoxLayout();
    actRow->setSpacing(6);
    m_btnExtrudeApply = new QPushButton(tr("Apply"), panel);
    m_btnExtrudeApply->setObjectName(QStringLiteral("BtnPrimaryAction"));
    m_btnExtrudeReset = new QPushButton(tr("Reset"), panel);
    m_btnExtrudeClose = new QPushButton(tr("Close"), panel);
    actRow->addWidget(m_btnExtrudeApply, 2);
    actRow->addWidget(m_btnExtrudeReset, 1);
    actRow->addWidget(m_btnExtrudeClose, 1);
    layout->addLayout(actRow);
    layout->addStretch();

    updateExtrudeEnablement();

    connect(m_btnExtrudeRevDrive, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeFlipStart, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeFlipEnd, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeClearDrive, &QPushButton::clicked, this, [this]() {
        setExtrudeDriveCurves({});
        scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeClearStart, &QPushButton::clicked, this, [this]() {
        setExtrudeStartProfile(std::nullopt);
        scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeClearEnd, &QPushButton::clicked, this, [this]() {
        setExtrudeEndProfile(std::nullopt);
        scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeClearZMod, &QPushButton::clicked, this, [this]() {
        setExtrudeZModulation(std::nullopt);
        scheduleExtrudePreview(true);
    });

    for (int i = 0; i < 3; ++i) {
        connect(m_btnExtrudeAlign[i], &QPushButton::clicked, this, [this, i]() {
            m_extrudeAlignIndex = i;
            for (int j = 0; j < 3; ++j) {
                if (m_btnExtrudeAlign[j]) {
                    QSignalBlocker b(m_btnExtrudeAlign[j]);
                    m_btnExtrudeAlign[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
        });
    }
    for (int i = 0; i < 2; ++i) {
        connect(m_btnExtrudeCorner[i], &QPushButton::clicked, this, [this, i]() {
            m_extrudeCornerIndex = i;
            for (int j = 0; j < 2; ++j) {
                if (m_btnExtrudeCorner[j]) {
                    QSignalBlocker b(m_btnExtrudeCorner[j]);
                    m_btnExtrudeCorner[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
        });
    }
    connect(m_chkExtrudeMirrorHalf, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
    });
    for (int i = 0; i < 6; ++i) {
        connect(m_btnExtrudeBlend[i], &QPushButton::clicked, this, [this, i]() {
            m_extrudeBlendModeIndex = i;
            for (int j = 0; j < 6; ++j) {
                if (m_btnExtrudeBlend[j]) {
                    QSignalBlocker b(m_btnExtrudeBlend[j]);
                    m_btnExtrudeBlend[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
        });
    }
    connect(m_btnExtrudePreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingExtrudeUi) scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeApply, &QPushButton::clicked, this, [this]() {
        if (m_extrudePreviewTimer) m_extrudePreviewTimer->stop();
        emit extrudeApplyRequested(extrudeReliefConfig());
    });
    connect(m_btnExtrudeReset, &QPushButton::clicked, this, [this]() {
        resetExtrudeReliefConfig();
        scheduleExtrudePreview(true);
    });
    connect(m_btnExtrudeClose, &QPushButton::clicked, this, [this]() {
        if (m_extrudePreviewTimer) m_extrudePreviewTimer->stop();
        emit extrudeCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateExtrudeEnablement() {
    const bool hasDrive = !m_extrudeDriveCurves.empty();
    const bool hasStart = (m_extrudeStartProfile.pointCount() >= 2 && !m_extrudeStartProfile.isClosed());
    const bool hasEnd = m_extrudeEndProfile.has_value() && m_extrudeEndProfile->pointCount() >= 2 && !m_extrudeEndProfile->isClosed();
    const bool hasZMod = m_extrudeZModulation.has_value() && m_extrudeZModulation->pointCount() >= 2 && !m_extrudeZModulation->isClosed();

    if (m_btnExtrudeRevDrive) m_btnExtrudeRevDrive->setEnabled(hasDrive);
    if (m_btnExtrudeClearDrive) m_btnExtrudeClearDrive->setEnabled(hasDrive);
    if (m_btnExtrudeFlipStart) m_btnExtrudeFlipStart->setEnabled(hasStart);
    if (m_btnExtrudeClearStart) m_btnExtrudeClearStart->setEnabled(hasStart);
    if (m_btnExtrudeFlipEnd) m_btnExtrudeFlipEnd->setEnabled(hasEnd);
    if (m_btnExtrudeClearEnd) m_btnExtrudeClearEnd->setEnabled(hasEnd);
    if (m_btnExtrudeClearZMod) m_btnExtrudeClearZMod->setEnabled(hasZMod);
    if (m_btnExtrudeApply) m_btnExtrudeApply->setEnabled(hasDrive && hasStart);
}

void ToolSettingsDock::setExtrudeDriveCurves(const std::vector<core::Polyline>& curves) {
    m_extrudeDriveCurves.clear();
    size_t closedCount = 0;
    size_t openCount = 0;
    for (const auto& c : curves) {
        if (c.pointCount() >= 2) {
            m_extrudeDriveCurves.push_back(c);
            if (c.isClosed()) ++closedCount;
            else ++openCount;
        }
    }
    if (m_extrudeDriveCurves.empty()) {
        setSlotStatusBadge(m_lblExtrudeDriveStatus, tr("No drive curve assigned"), "missing");
    } else if (m_extrudeDriveCurves.size() == 1) {
        setSlotStatusBadge(
            m_lblExtrudeDriveStatus,
            closedCount == 1
                ? tr("1 closed curve (%1 mm)").arg(m_extrudeDriveCurves[0].totalLength(), 0, 'f', 1)
                : tr("1 open curve (%1 mm)").arg(m_extrudeDriveCurves[0].totalLength(), 0, 'f', 1),
            "ok");
    } else {
        setSlotStatusBadge(
            m_lblExtrudeDriveStatus,
            tr("%1 curves (%2 closed, %3 open)").arg(m_extrudeDriveCurves.size()).arg(closedCount).arg(openCount),
            "ok");
    }
    updateExtrudeEnablement();
}

void ToolSettingsDock::setExtrudeStartProfile(const std::optional<core::Polyline>& profile) {
    if (profile.has_value() && profile->pointCount() >= 2 && !profile->isClosed()) {
        m_extrudeStartProfile = *profile;
        const auto bb = m_extrudeStartProfile.boundingBox();
        setSlotStatusBadge(
            m_lblExtrudeStartStatus,
            tr("Open (%1 x %2 mm)").arg(bb.width(), 0, 'f', 1).arg(bb.height(), 0, 'f', 1),
            "ok");
    } else {
        m_extrudeStartProfile.clear();
        setSlotStatusBadge(m_lblExtrudeStartStatus, tr("Select an open profile curve"), "missing");
    }
    updateExtrudeEnablement();
}

void ToolSettingsDock::setExtrudeEndProfile(const std::optional<core::Polyline>& profile) {
    if (profile.has_value() && profile->pointCount() >= 2 && !profile->isClosed()) {
        m_extrudeEndProfile = *profile;
        const auto bb = m_extrudeEndProfile->boundingBox();
        setSlotStatusBadge(
            m_lblExtrudeEndStatus,
            tr("Open (%1 x %2 mm)").arg(bb.width(), 0, 'f', 1).arg(bb.height(), 0, 'f', 1),
            "ok");
    } else {
        m_extrudeEndProfile.reset();
        setSlotStatusBadge(m_lblExtrudeEndStatus, tr("Not assigned (uses Start)"), "optional");
    }
    updateExtrudeEnablement();
}

void ToolSettingsDock::setExtrudeZModulation(const std::optional<core::Polyline>& curve) {
    if (curve.has_value() && curve->pointCount() >= 2 && !curve->isClosed()) {
        m_extrudeZModulation = *curve;
        const auto bb = m_extrudeZModulation->boundingBox();
        setSlotStatusBadge(
            m_lblExtrudeZModStatus,
            tr("Open (%1 x %2 mm)").arg(bb.width(), 0, 'f', 1).arg(bb.height(), 0, 'f', 1),
            "ok");
    } else {
        m_extrudeZModulation.reset();
        setSlotStatusBadge(m_lblExtrudeZModStatus, tr("Constant 100%"), "optional");
    }
    updateExtrudeEnablement();
}

ExtrudeReliefConfig ToolSettingsDock::extrudeReliefConfig() const {
    ExtrudeReliefConfig cfg;
    cfg.livePreview = !m_btnExtrudePreview || m_btnExtrudePreview->isChecked();
    cfg.params.driveCurves = m_extrudeDriveCurves;
    cfg.params.startProfile = m_extrudeStartProfile;
    cfg.params.endProfile = m_extrudeEndProfile;
    cfg.params.zModulationCurve = m_extrudeZModulation;
    cfg.params.reverseDrive = m_btnExtrudeRevDrive && m_btnExtrudeRevDrive->isChecked();
    cfg.params.flipStartProfile = m_btnExtrudeFlipStart && m_btnExtrudeFlipStart->isChecked();
    cfg.params.flipEndProfile = m_btnExtrudeFlipEnd && m_btnExtrudeFlipEnd->isChecked();
    cfg.params.mirrorHalfProfile = m_chkExtrudeMirrorHalf && m_chkExtrudeMirrorHalf->isChecked();
    switch (m_extrudeAlignIndex) {
        case 1: cfg.params.sideAlignment = relief::ExtrudeSideAlignment::InsideLeft; break;
        case 2: cfg.params.sideAlignment = relief::ExtrudeSideAlignment::OutsideRight; break;
        default: cfg.params.sideAlignment = relief::ExtrudeSideAlignment::Center; break;
    }
    cfg.params.cornerMode = (m_extrudeCornerIndex == 1)
        ? relief::ExtrudeCornerMode::Round
        : relief::ExtrudeCornerMode::SquareMiter;
    cfg.params.heightScale = m_spinExtrudeScale ? m_spinExtrudeScale->value() : 1.0;
    cfg.params.zOffset = m_spinExtrudeZOffset ? readDistanceMm(m_spinExtrudeZOffset) : 0.0;

    static constexpr relief::BlendMode kModes[6] = {
        relief::BlendMode::Add,
        relief::BlendMode::Subtract,
        relief::BlendMode::MergeHigh,
        relief::BlendMode::MergeLow,
        relief::BlendMode::Multiply,
        relief::BlendMode::Replace
    };
    cfg.params.blendMode = kModes[std::clamp(m_extrudeBlendModeIndex, 0, 5)];
    return cfg;
}

void ToolSettingsDock::resetExtrudeReliefConfig() {
    m_isUpdatingExtrudeUi = true;
    if (m_btnExtrudeRevDrive) m_btnExtrudeRevDrive->setChecked(false);
    if (m_btnExtrudeFlipStart) m_btnExtrudeFlipStart->setChecked(false);
    if (m_btnExtrudeFlipEnd) m_btnExtrudeFlipEnd->setChecked(false);
    m_extrudeAlignIndex = 0;
    for (int i = 0; i < 3; ++i) {
        if (m_btnExtrudeAlign[i]) {
            QSignalBlocker b(m_btnExtrudeAlign[i]);
            m_btnExtrudeAlign[i]->setChecked(i == 0);
        }
    }
    m_extrudeCornerIndex = 0;
    for (int i = 0; i < 2; ++i) {
        if (m_btnExtrudeCorner[i]) {
            QSignalBlocker b(m_btnExtrudeCorner[i]);
            m_btnExtrudeCorner[i]->setChecked(i == 0);
        }
    }
    if (m_chkExtrudeMirrorHalf) m_chkExtrudeMirrorHalf->setChecked(false);
    if (m_spinExtrudeScale) m_spinExtrudeScale->setValue(1.0);
    writeDistanceSliderMm(m_sliderExtrudeZOffset, 10.0, m_spinExtrudeZOffset, 0.0);
    if (m_extrudeBlendModeIndex != 0) {
        m_extrudeBlendModeIndex = 0;
    }
    for (int i = 0; i < 6; ++i) {
        if (m_btnExtrudeBlend[i]) {
            QSignalBlocker b(m_btnExtrudeBlend[i]);
            m_btnExtrudeBlend[i]->setChecked(i == 0);
        }
    }
    setExtrudeDriveCurves({});
    setExtrudeStartProfile(std::nullopt);
    setExtrudeEndProfile(std::nullopt);
    setExtrudeZModulation(std::nullopt);
    m_isUpdatingExtrudeUi = false;
}

void ToolSettingsDock::scheduleExtrudePreview(bool immediate) {
    if (immediate) {
        if (m_extrudePreviewTimer) m_extrudePreviewTimer->stop();
        emit extrudePreviewRequested(extrudeReliefConfig());
    } else if (m_extrudePreviewTimer) {
        m_extrudePreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createTwoRailSweepPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("TwoRailSweepPanel"));
    m_twoRailPanelRoot = panel;

    m_twoRailPreviewTimer = new QTimer(panel);
    m_twoRailPreviewTimer->setSingleShot(true);
    m_twoRailPreviewTimer->setInterval(85);
    connect(m_twoRailPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingTwoRailUi) {
            emit twoRailPreviewRequested(twoRailSweepConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: DRIVE RAILS (1 & 2)
    auto* grpRails = new QGroupBox(tr("DRIVE RAILS (1 & 2)"), panel);
    auto* railsLay = new QVBoxLayout(grpRails);
    railsLay->setSpacing(6);

    auto makeRailSlot = [&](const QString& title,
                            QLabel*& outStatus,
                            QPushButton*& outRev,
                            int roleId,
                            const QString& initText) {
        auto* card = new QFrame(grpRails);
        card->setObjectName(QStringLiteral("SlotCard"));
        auto* rowLay = new QHBoxLayout(card);
        rowLay->setContentsMargins(7, 5, 7, 5);
        rowLay->setSpacing(6);

        auto* metaLay = new QVBoxLayout();
        metaLay->setSpacing(2);
        auto* lblTitle = new QLabel(title, card);
        lblTitle->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 11px;"));
        outStatus = new QLabel(initText, card);
        outStatus->setObjectName(QStringLiteral("SlotStatusPill"));
        outStatus->setProperty("statusState", QStringLiteral("missing"));
        outStatus->setWordWrap(true);
        metaLay->addWidget(lblTitle);
        metaLay->addWidget(outStatus);
        rowLay->addLayout(metaLay, 1);

        auto* btnLay = new QHBoxLayout();
        btnLay->setSpacing(3);
        outRev = new QPushButton(tr("Reverse"), card);
        outRev->setCheckable(true);
        outRev->setToolTip(tr("Non-destructively reverse rail direction to eliminate twist"));
        btnLay->addWidget(outRev);

        auto* btnSel = new QPushButton(tr("Select"), card);
        connect(btnSel, &QPushButton::clicked, this, [this, roleId]() {
            emit twoRailSelectRoleRequested(roleId);
        });
        btnLay->addWidget(btnSel);
        rowLay->addLayout(btnLay);
        railsLay->addWidget(card);
    };

    makeRailSlot(tr("Rail 1 (Left / Outer)"), m_lblTwoRail1Status, m_btnTwoRail1Rev, 0, tr("Rail 1 not selected"));
    makeRailSlot(tr("Rail 2 (Right / Inner)"), m_lblTwoRail2Status, m_btnTwoRail2Rev, 1, tr("Rail 2 not selected"));

    m_btnTwoRailSwap = new QPushButton(tr("Swap Rails 1 <-> 2"), grpRails);
    railsLay->addWidget(m_btnTwoRailSwap);

    m_chkTwoRailAutoSeam = new QCheckBox(tr("Auto-Align Closed Seam"), grpRails);
    m_chkTwoRailAutoSeam->setChecked(true);
    railsLay->addWidget(m_chkTwoRailAutoSeam);

    auto trDraft = [this]() { scheduleTwoRailPreview(false); };
    auto trCommit = [this]() { scheduleTwoRailPreview(true); };

    addDoubleSliderSpinRow(
        grpRails, railsLay, tr("Seam Shift"), 76,
        m_sliderTwoRailSeamShift, m_spinTwoRailSeamShift,
        -50.0, 50.0, 1.0, 1, 10.0, 0.0, QStringLiteral(" %"), 72,
        &m_isUpdatingTwoRailUi, trDraft, trCommit);
    if (railsLay->count() > 0) {
        if (auto* rowLay = railsLay->itemAt(railsLay->count() - 1)->layout()) {
            m_lblTwoRailSeamShift = qobject_cast<QLabel*>(rowLay->itemAt(0)->widget());
        }
    }

    layout->addWidget(grpRails);

    // Card 2: CROSS SECTION PROFILES
    auto* grpSec = new QGroupBox(tr("CROSS SECTION PROFILES"), panel);
    auto* secLay = new QVBoxLayout(grpSec);
    secLay->setSpacing(6);

    m_lblTwoRailSecHint = new QLabel(
        tr("Rails OK — select an OPEN profile vector on 2D and click + Add"),
        grpSec);
    m_lblTwoRailSecHint->setStyleSheet(QStringLiteral("color: #D97724; font-size: 11px; font-weight: 600;"));
    m_lblTwoRailSecHint->setWordWrap(true);
    m_lblTwoRailSecHint->hide();
    secLay->addWidget(m_lblTwoRailSecHint);

    m_listTwoRailSections = new QListWidget(grpSec);
    m_listTwoRailSections->setMaximumHeight(110);
    m_listTwoRailSections->setSelectionMode(QAbstractItemView::SingleSelection);
    secLay->addWidget(m_listTwoRailSections);

    auto* secEditRow = new QHBoxLayout();
    secEditRow->setSpacing(4);
    m_btnTwoRailSecFlip = new QPushButton(tr("Flip"), grpSec);
    m_btnTwoRailSecFlip->setCheckable(true);
    auto* lblPos = new QLabel(tr("Pos:"), grpSec);
    m_spinTwoRailSecPos = new QDoubleSpinBox(grpSec);
    m_spinTwoRailSecPos->setRange(0.0, 100.0);
    m_spinTwoRailSecPos->setSingleStep(5.0);
    m_spinTwoRailSecPos->setDecimals(1);
    m_spinTwoRailSecPos->setSuffix(QStringLiteral(" %"));
    m_spinTwoRailSecPos->setKeyboardTracking(false);
    secEditRow->addWidget(m_btnTwoRailSecFlip);
    secEditRow->addWidget(lblPos);
    secEditRow->addWidget(m_spinTwoRailSecPos, 1);
    secLay->addLayout(secEditRow);

    auto* secBtnsRow = new QHBoxLayout();
    secBtnsRow->setSpacing(4);
    auto* btnAddSec = new QPushButton(tr("+ Add"), grpSec);
    m_btnTwoRailSecRemove = new QPushButton(tr("Remove"), grpSec);
    m_btnTwoRailSecUp = new QPushButton(tr("Up"), grpSec);
    m_btnTwoRailSecDown = new QPushButton(tr("Dn"), grpSec);
    secBtnsRow->addWidget(btnAddSec, 1);
    secBtnsRow->addWidget(m_btnTwoRailSecRemove, 1);
    secBtnsRow->addWidget(m_btnTwoRailSecUp);
    secBtnsRow->addWidget(m_btnTwoRailSecDown);
    secLay->addLayout(secBtnsRow);

    layout->addWidget(grpSec);

    // Card 3: SWEEP OPTIONS & COMBINE
    auto* grpOpt = new QGroupBox(tr("SWEEP OPTIONS & COMBINE"), panel);
    auto* optLay = new QVBoxLayout(grpOpt);
    optLay->setSpacing(6);

    auto* scaleModeRow = new QHBoxLayout();
    scaleModeRow->setSpacing(5);
    static constexpr const char* kScaleLabels[2] = {"Proportional Z", "Constant Height"};
    for (int i = 0; i < 2; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kScaleLabels[i]), grpOpt);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnTwoRailScale[i] = btn;
        scaleModeRow->addWidget(btn, 1);
    }
    optLay->addLayout(scaleModeRow);

    m_chkTwoRailSpanAlign = new QCheckBox(tr("Sweep Between Spans (Node-to-Node)"), grpOpt);
    m_chkTwoRailSmoothBlend = new QCheckBox(tr("Smooth Section Blend (Cosine)"), grpOpt);
    m_chkTwoRailSmoothBlend->setChecked(true);
    optLay->addWidget(m_chkTwoRailSpanAlign);
    optLay->addWidget(m_chkTwoRailSmoothBlend);

    addDoubleSliderSpinRow(
        grpOpt, optLay, tr("Height Scale"), 76,
        m_sliderTwoRailHeightScale, m_spinTwoRailHeightScale,
        0.10, 5.00, 0.05, 2, 100.0, 1.00, tr(" x"), 72,
        &m_isUpdatingTwoRailUi, trDraft, trCommit);

    auto* combGrid = new QGridLayout();
    combGrid->setSpacing(5);
    struct CombineDef { const char* label; const char* iconPath; };
    static constexpr CombineDef kCombineDefs[6] = {
        {"Add",        ":/icons/icons/relief/ReliefLayerAdd.svg"},
        {"Subtract",   ":/icons/icons/relief/ReliefLayerSubtract.svg"},
        {"Merge High", ":/icons/icons/relief/ReliefLayerMergeHigh.svg"},
        {"Merge Low",  ":/icons/icons/relief/ReliefLayerMergeLow.svg"},
        {"Multiply",   ":/icons/icons/relief/ReliefLayerMultiply.svg"},
        {"Replace",    ":/icons/icons/relief/ReliefLayerReplace.svg"}
    };
    for (int i = 0; i < 6; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCombineDefs[i].label), grpOpt);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("iconPath", QString::fromLatin1(kCombineDefs[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kCombineDefs[i].iconPath), m_isLight));
        btn->setIconSize(QSize(16, 16));
        m_btnTwoRailBlend[i] = btn;
        combGrid->addWidget(btn, i / 3, i % 3);
    }
    optLay->addLayout(combGrid);
    layout->addWidget(grpOpt);

    m_btnTwoRailPreview = new QPushButton(tr("Live Preview 3D"), panel);
    m_btnTwoRailPreview->setCheckable(true);
    m_btnTwoRailPreview->setChecked(true);
    layout->addWidget(m_btnTwoRailPreview);

    auto* actRow = new QHBoxLayout();
    actRow->setSpacing(6);
    m_btnTwoRailApply = new QPushButton(tr("Apply"), panel);
    m_btnTwoRailApply->setObjectName(QStringLiteral("BtnPrimaryAction"));
    m_btnTwoRailReset = new QPushButton(tr("Reset"), panel);
    m_btnTwoRailClose = new QPushButton(tr("Close"), panel);
    actRow->addWidget(m_btnTwoRailApply, 2);
    actRow->addWidget(m_btnTwoRailReset, 1);
    actRow->addWidget(m_btnTwoRailClose, 1);
    layout->addLayout(actRow);
    layout->addStretch();

    auto refreshSectionsList = [this](int selectRow) {
        if (!m_listTwoRailSections) return;
        QSignalBlocker b(m_listTwoRailSections);
        m_listTwoRailSections->clear();
        for (size_t i = 0; i < m_twoRailSections.size(); ++i) {
            const auto& sec = m_twoRailSections[i];
            const auto bb = sec.profile.boundingBox();
            const QString txt = QStringLiteral("#%1  %2 (%3 x %4 mm)  @ %5%")
                .arg(i + 1)
                .arg(sec.flipProfile ? tr("Flipped") : tr("Open"))
                .arg(bb.width(), 0, 'f', 1)
                .arg(bb.height(), 0, 'f', 1)
                .arg(sec.railPosition * 100.0, 0, 'f', 0);
            m_listTwoRailSections->addItem(txt);
        }
        if (selectRow >= 0 && selectRow < m_listTwoRailSections->count()) {
            m_listTwoRailSections->setCurrentRow(selectRow);
        }
    };

    auto syncSelectedSecControls = [this]() {
        const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
        const bool validRow = (row >= 0 && static_cast<size_t>(row) < m_twoRailSections.size());
        if (m_btnTwoRailSecFlip) {
            QSignalBlocker b(m_btnTwoRailSecFlip);
            m_btnTwoRailSecFlip->setChecked(validRow && m_twoRailSections[static_cast<size_t>(row)].flipProfile);
        }
        if (m_spinTwoRailSecPos) {
            QSignalBlocker b(m_spinTwoRailSecPos);
            m_spinTwoRailSecPos->setValue(validRow ? (m_twoRailSections[static_cast<size_t>(row)].railPosition * 100.0) : 0.0);
        }
        updateTwoRailEnablement();
    };

    updateTwoRailEnablement();

    connect(m_btnTwoRail1Rev, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
    });
    connect(m_btnTwoRail2Rev, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
    });
    connect(m_btnTwoRailSwap, &QPushButton::clicked, this, [this]() {
        swapTwoRailRails();
        scheduleTwoRailPreview(true);
    });
    connect(m_chkTwoRailAutoSeam, &QCheckBox::toggled, this, [this](bool) {
        updateTwoRailEnablement();
        if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
    });

    connect(btnAddSec, &QPushButton::clicked, this, [this]() {
        emit twoRailSelectRoleRequested(2);
    });
    connect(m_listTwoRailSections, &QListWidget::currentRowChanged, this, [syncSelectedSecControls](int) {
        syncSelectedSecControls();
    });
    connect(m_btnTwoRailSecFlip, &QPushButton::toggled, this, [this, refreshSectionsList](bool checked) {
        const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
        if (row >= 0 && static_cast<size_t>(row) < m_twoRailSections.size()) {
            m_twoRailSections[static_cast<size_t>(row)].flipProfile = checked;
            refreshSectionsList(row);
            if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
        }
    });
    connect(m_spinTwoRailSecPos, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this, refreshSectionsList](double val) {
        const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
        if (row >= 0 && static_cast<size_t>(row) < m_twoRailSections.size()) {
            m_twoRailSections[static_cast<size_t>(row)].railPosition = std::clamp(val / 100.0, 0.0, 1.0);
            refreshSectionsList(row);
            if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
        }
    });
    connect(m_btnTwoRailSecRemove, &QPushButton::clicked, this, [this, refreshSectionsList, syncSelectedSecControls]() {
        const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
        if (row >= 0 && static_cast<size_t>(row) < m_twoRailSections.size()) {
            m_twoRailSections.erase(m_twoRailSections.begin() + row);
            const int nextRow = std::min(row, static_cast<int>(m_twoRailSections.size()) - 1);
            refreshSectionsList(nextRow);
            syncSelectedSecControls();
            scheduleTwoRailPreview(true);
        }
    });
    connect(m_btnTwoRailSecUp, &QPushButton::clicked, this, [this, refreshSectionsList, syncSelectedSecControls]() {
        const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
        if (row > 0 && static_cast<size_t>(row) < m_twoRailSections.size()) {
            std::swap(m_twoRailSections[static_cast<size_t>(row)], m_twoRailSections[static_cast<size_t>(row - 1)]);
            refreshSectionsList(row - 1);
            syncSelectedSecControls();
            scheduleTwoRailPreview(true);
        }
    });
    connect(m_btnTwoRailSecDown, &QPushButton::clicked, this, [this, refreshSectionsList, syncSelectedSecControls]() {
        const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
        if (row >= 0 && static_cast<size_t>(row + 1) < m_twoRailSections.size()) {
            std::swap(m_twoRailSections[static_cast<size_t>(row)], m_twoRailSections[static_cast<size_t>(row + 1)]);
            refreshSectionsList(row + 1);
            syncSelectedSecControls();
            scheduleTwoRailPreview(true);
        }
    });

    for (int i = 0; i < 2; ++i) {
        connect(m_btnTwoRailScale[i], &QPushButton::clicked, this, [this, i]() {
            m_twoRailScaleMode = i;
            for (int j = 0; j < 2; ++j) {
                if (m_btnTwoRailScale[j]) {
                    QSignalBlocker b(m_btnTwoRailScale[j]);
                    m_btnTwoRailScale[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
        });
    }
    connect(m_chkTwoRailSpanAlign, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
    });
    connect(m_chkTwoRailSmoothBlend, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
    });
    for (int i = 0; i < 6; ++i) {
        connect(m_btnTwoRailBlend[i], &QPushButton::clicked, this, [this, i]() {
            m_twoRailBlendModeIndex = i;
            for (int j = 0; j < 6; ++j) {
                if (m_btnTwoRailBlend[j]) {
                    QSignalBlocker b(m_btnTwoRailBlend[j]);
                    m_btnTwoRailBlend[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
        });
    }
    connect(m_btnTwoRailPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingTwoRailUi) scheduleTwoRailPreview(true);
    });
    connect(m_btnTwoRailApply, &QPushButton::clicked, this, [this]() {
        if (m_twoRailPreviewTimer) m_twoRailPreviewTimer->stop();
        emit twoRailApplyRequested(twoRailSweepConfig());
    });
    connect(m_btnTwoRailReset, &QPushButton::clicked, this, [this]() {
        resetTwoRailSweepConfig();
        scheduleTwoRailPreview(true);
    });
    connect(m_btnTwoRailClose, &QPushButton::clicked, this, [this]() {
        if (m_twoRailPreviewTimer) m_twoRailPreviewTimer->stop();
        emit twoRailCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateTwoRailEnablement() {
    const bool hasR1 = (m_twoRail1.pointCount() >= 2);
    const bool hasR2 = (m_twoRail2.pointCount() >= 2);
    const bool bothClosed = hasR1 && hasR2 && m_twoRail1.isClosed() && m_twoRail2.isClosed();
    const int row = m_listTwoRailSections ? m_listTwoRailSections->currentRow() : -1;
    const bool validRow = (row >= 0 && static_cast<size_t>(row) < m_twoRailSections.size());

    if (m_btnTwoRail1Rev) m_btnTwoRail1Rev->setEnabled(hasR1);
    if (m_btnTwoRail2Rev) m_btnTwoRail2Rev->setEnabled(hasR2);
    if (m_btnTwoRailSwap) m_btnTwoRailSwap->setEnabled(hasR1 || hasR2);
    if (m_chkTwoRailAutoSeam) m_chkTwoRailAutoSeam->setEnabled(bothClosed);
    if (m_lblTwoRailSeamShift) m_lblTwoRailSeamShift->setEnabled(bothClosed);
    if (m_sliderTwoRailSeamShift) m_sliderTwoRailSeamShift->setEnabled(bothClosed);
    if (m_spinTwoRailSeamShift) m_spinTwoRailSeamShift->setEnabled(bothClosed);

    if (m_btnTwoRailSecRemove) m_btnTwoRailSecRemove->setEnabled(validRow);
    if (m_btnTwoRailSecUp) m_btnTwoRailSecUp->setEnabled(validRow && row > 0);
    if (m_btnTwoRailSecDown) m_btnTwoRailSecDown->setEnabled(validRow && static_cast<size_t>(row + 1) < m_twoRailSections.size());
    if (m_btnTwoRailSecFlip) m_btnTwoRailSecFlip->setEnabled(validRow);
    if (m_spinTwoRailSecPos) m_spinTwoRailSecPos->setEnabled(validRow);

    if (m_btnTwoRailApply) m_btnTwoRailApply->setEnabled(hasR1 && hasR2 && !m_twoRailSections.empty());
    if (m_lblTwoRailSecHint) {
        m_lblTwoRailSecHint->setVisible(hasR1 && hasR2 && m_twoRailSections.empty());
    }
}

void ToolSettingsDock::setTwoRail1(const std::optional<core::Polyline>& rail) {
    if (rail.has_value() && rail->pointCount() >= 2) {
        m_twoRail1 = *rail;
        const QString kind = m_twoRail1.isClosed() ? tr("Closed loop") : tr("Open curve");
        setSlotStatusBadge(m_lblTwoRail1Status, tr("%1 (%2 mm)").arg(kind).arg(m_twoRail1.totalLength(), 0, 'f', 1), "ok");
    } else {
        m_twoRail1.clear();
        setSlotStatusBadge(m_lblTwoRail1Status, tr("Rail 1 not selected"), "missing");
    }
    updateTwoRailEnablement();
}

void ToolSettingsDock::setTwoRail2(const std::optional<core::Polyline>& rail) {
    if (rail.has_value() && rail->pointCount() >= 2) {
        m_twoRail2 = *rail;
        const QString kind = m_twoRail2.isClosed() ? tr("Closed loop") : tr("Open curve");
        setSlotStatusBadge(m_lblTwoRail2Status, tr("%1 (%2 mm)").arg(kind).arg(m_twoRail2.totalLength(), 0, 'f', 1), "ok");
    } else {
        m_twoRail2.clear();
        setSlotStatusBadge(m_lblTwoRail2Status, tr("Rail 2 not selected"), "missing");
    }
    updateTwoRailEnablement();
}

void ToolSettingsDock::swapTwoRailRails() {
    std::swap(m_twoRail1, m_twoRail2);
    const std::optional<core::Polyline> r1 = (m_twoRail1.pointCount() >= 2) ? std::optional<core::Polyline>(m_twoRail1) : std::nullopt;
    const std::optional<core::Polyline> r2 = (m_twoRail2.pointCount() >= 2) ? std::optional<core::Polyline>(m_twoRail2) : std::nullopt;
    setTwoRail1(r1);
    setTwoRail2(r2);
}

bool ToolSettingsDock::addTwoRailCrossSection(const core::Polyline& profile) {
    if (profile.pointCount() < 2 || profile.isClosed()) {
        return false;
    }
    relief::SweepCrossSection sec;
    sec.profile = profile;
    sec.flipProfile = false;
    m_twoRailSections.push_back(std::move(sec));

    // Rebalance station positions evenly across [0..1] when adding sections
    const size_t n = m_twoRailSections.size();
    for (size_t i = 0; i < n; ++i) {
        m_twoRailSections[i].railPosition = (n == 1)
            ? 0.0
            : (static_cast<double>(i) / static_cast<double>(n - 1));
    }

    if (m_listTwoRailSections) {
        QSignalBlocker b(m_listTwoRailSections);
        m_listTwoRailSections->clear();
        for (size_t i = 0; i < n; ++i) {
            const auto bb = m_twoRailSections[i].profile.boundingBox();
            m_listTwoRailSections->addItem(
                QStringLiteral("#%1  %2 (%3 x %4 mm)  @ %5%")
                    .arg(i + 1)
                    .arg(m_twoRailSections[i].flipProfile ? tr("Flipped") : tr("Open"))
                    .arg(bb.width(), 0, 'f', 1)
                    .arg(bb.height(), 0, 'f', 1)
                    .arg(m_twoRailSections[i].railPosition * 100.0, 0, 'f', 0));
        }
        m_listTwoRailSections->setCurrentRow(static_cast<int>(n - 1));
    }
    if (m_btnTwoRailSecFlip) {
        QSignalBlocker b(m_btnTwoRailSecFlip);
        m_btnTwoRailSecFlip->setChecked(false);
    }
    if (m_spinTwoRailSecPos) {
        QSignalBlocker b(m_spinTwoRailSecPos);
        m_spinTwoRailSecPos->setValue(m_twoRailSections.back().railPosition * 100.0);
    }
    updateTwoRailEnablement();
    return true;
}

void ToolSettingsDock::clearTwoRailCrossSections() {
    m_twoRailSections.clear();
    if (m_listTwoRailSections) {
        QSignalBlocker b(m_listTwoRailSections);
        m_listTwoRailSections->clear();
    }
    updateTwoRailEnablement();
}

TwoRailSweepUiConfig ToolSettingsDock::twoRailSweepConfig() const {
    TwoRailSweepUiConfig cfg;
    cfg.livePreview = !m_btnTwoRailPreview || m_btnTwoRailPreview->isChecked();
    cfg.params.leftRail = m_twoRail1;
    cfg.params.rightRail = m_twoRail2;
    cfg.params.crossSections = m_twoRailSections;
    cfg.params.reverseRail1 = m_btnTwoRail1Rev && m_btnTwoRail1Rev->isChecked();
    cfg.params.reverseRail2 = m_btnTwoRail2Rev && m_btnTwoRail2Rev->isChecked();
    cfg.params.alignClosedSeam = !m_chkTwoRailAutoSeam || m_chkTwoRailAutoSeam->isChecked();
    cfg.params.closedSeamShift = m_spinTwoRailSeamShift ? (m_spinTwoRailSeamShift->value() / 100.0) : 0.0;
    cfg.params.scalingMode = (m_twoRailScaleMode == 1)
        ? relief::SweepScalingMode::ConstantHeight
        : relief::SweepScalingMode::Proportional;
    cfg.params.sweepBetweenSpans = m_chkTwoRailSpanAlign && m_chkTwoRailSpanAlign->isChecked();
    cfg.params.smoothSectionBlend = !m_chkTwoRailSmoothBlend || m_chkTwoRailSmoothBlend->isChecked();
    cfg.params.heightScale = m_spinTwoRailHeightScale ? m_spinTwoRailHeightScale->value() : 1.0;

    static constexpr relief::BlendMode kModes[6] = {
        relief::BlendMode::Add,
        relief::BlendMode::Subtract,
        relief::BlendMode::MergeHigh,
        relief::BlendMode::MergeLow,
        relief::BlendMode::Multiply,
        relief::BlendMode::Replace
    };
    cfg.params.blendMode = kModes[std::clamp(m_twoRailBlendModeIndex, 0, 5)];
    return cfg;
}

void ToolSettingsDock::resetTwoRailSweepConfig() {
    m_isUpdatingTwoRailUi = true;
    if (m_btnTwoRail1Rev) m_btnTwoRail1Rev->setChecked(false);
    if (m_btnTwoRail2Rev) m_btnTwoRail2Rev->setChecked(false);
    if (m_chkTwoRailAutoSeam) m_chkTwoRailAutoSeam->setChecked(true);
    if (m_spinTwoRailSeamShift) m_spinTwoRailSeamShift->setValue(0.0);
    m_twoRailScaleMode = 0;
    for (int i = 0; i < 2; ++i) {
        if (m_btnTwoRailScale[i]) {
            QSignalBlocker b(m_btnTwoRailScale[i]);
            m_btnTwoRailScale[i]->setChecked(i == 0);
        }
    }
    if (m_chkTwoRailSpanAlign) m_chkTwoRailSpanAlign->setChecked(false);
    if (m_chkTwoRailSmoothBlend) m_chkTwoRailSmoothBlend->setChecked(true);
    if (m_spinTwoRailHeightScale) m_spinTwoRailHeightScale->setValue(1.0);
    m_twoRailBlendModeIndex = 0;
    for (int i = 0; i < 6; ++i) {
        if (m_btnTwoRailBlend[i]) {
            QSignalBlocker b(m_btnTwoRailBlend[i]);
            m_btnTwoRailBlend[i]->setChecked(i == 0);
        }
    }
    setTwoRail1(std::nullopt);
    setTwoRail2(std::nullopt);
    clearTwoRailCrossSections();
    m_isUpdatingTwoRailUi = false;
}

void ToolSettingsDock::scheduleTwoRailPreview(bool immediate) {
    if (immediate) {
        if (m_twoRailPreviewTimer) m_twoRailPreviewTimer->stop();
        emit twoRailPreviewRequested(twoRailSweepConfig());
    } else if (m_twoRailPreviewTimer) {
        m_twoRailPreviewTimer->start();
    }
}

namespace {

template <typename OnChangedFn>
void buildCombineModeCard(
    QWidget* panel,
    QVBoxLayout* parentLay,
    QPushButton* outBtns[6],
    int& indexRef,
    const bool* isUpdatingFlag,
    bool isLight,
    OnChangedFn&& onChanged
) {
    auto* grpComb = new QGroupBox(ToolSettingsDock::tr("COMBINE MODE"), panel);
    auto* combLay = new QVBoxLayout(grpComb);
    combLay->setSpacing(5);
    auto* combGrid = new QGridLayout();
    combGrid->setSpacing(5);

    struct CombineDef { const char* label; const char* iconPath; };
    static constexpr CombineDef kCombineDefs[6] = {
        {"Add",        ":/icons/icons/relief/ReliefLayerAdd.svg"},
        {"Subtract",   ":/icons/icons/relief/ReliefLayerSubtract.svg"},
        {"Merge High", ":/icons/icons/relief/ReliefLayerMergeHigh.svg"},
        {"Merge Low",  ":/icons/icons/relief/ReliefLayerMergeLow.svg"},
        {"Multiply",   ":/icons/icons/relief/ReliefLayerMultiply.svg"},
        {"Replace",    ":/icons/icons/relief/ReliefLayerReplace.svg"}
    };

    for (int i = 0; i < 6; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCombineDefs[i].label), grpComb);
        btn->setCheckable(true);
        btn->setChecked(i == indexRef);
        btn->setProperty("iconPath", QString::fromLatin1(kCombineDefs[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kCombineDefs[i].iconPath), isLight));
        btn->setIconSize(QSize(16, 16));
        outBtns[i] = btn;
        combGrid->addWidget(btn, i / 3, i % 3);

        QObject::connect(btn, &QPushButton::clicked, grpComb, [outBtns, &indexRef, isUpdatingFlag, onChanged, i]() {
            indexRef = i;
            for (int j = 0; j < 6; ++j) {
                if (outBtns[j]) {
                    QSignalBlocker b(outBtns[j]);
                    outBtns[j]->setChecked(j == i);
                }
            }
            if (!isUpdatingFlag || !(*isUpdatingFlag)) {
                onChanged();
            }
        });
    }
    combLay->addLayout(combGrid);
    parentLay->addWidget(grpComb);
}

relief::BlendMode blendModeFromIndex(int idx) noexcept {
    static constexpr relief::BlendMode kModes[6] = {
        relief::BlendMode::Add,
        relief::BlendMode::Subtract,
        relief::BlendMode::MergeHigh,
        relief::BlendMode::MergeLow,
        relief::BlendMode::Multiply,
        relief::BlendMode::Replace
    };
    return kModes[std::clamp(idx, 0, 5)];
}

void buildPreviewAndActionFooter(
    QWidget* panel,
    QVBoxLayout* parentLay,
    QPushButton*& outPreview,
    QPushButton*& outApply,
    QPushButton*& outReset,
    QPushButton*& outClose
) {
    outPreview = new QPushButton(ToolSettingsDock::tr("Live Preview 3D"), panel);
    outPreview->setCheckable(true);
    outPreview->setChecked(true);
    parentLay->addWidget(outPreview);

    auto* actRow = new QHBoxLayout();
    actRow->setSpacing(6);
    outApply = new QPushButton(ToolSettingsDock::tr("Apply"), panel);
    outApply->setObjectName(QStringLiteral("BtnPrimaryAction"));
    outReset = new QPushButton(ToolSettingsDock::tr("Reset"), panel);
    outClose = new QPushButton(ToolSettingsDock::tr("Close"), panel);
    actRow->addWidget(outApply, 2);
    actRow->addWidget(outReset, 1);
    actRow->addWidget(outClose, 1);
    parentLay->addLayout(actRow);
    parentLay->addStretch();
}

} // namespace

QWidget* ToolSettingsDock::createSpinTurnPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("SpinTurnPanel"));
    m_spinTurnPanelRoot = panel;

    m_spinPreviewTimer = new QTimer(panel);
    m_spinPreviewTimer->setSingleShot(true);
    m_spinPreviewTimer->setInterval(85);
    connect(m_spinPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingSpinUi) {
            emit spinTurnPreviewRequested(spinTurnConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: MODE & PROFILE VECTOR
    auto* grpMode = new QGroupBox(tr("MODE & PROFILE VECTOR"), panel);
    auto* modeLay = new QVBoxLayout(grpMode);
    modeLay->setSpacing(6);

    auto* modeRow = new QHBoxLayout();
    modeRow->setSpacing(5);
    static constexpr const char* kSpinModeLabels[2] = {"Spin (360° Radial)", "Turn (Linear Lathe)"};
    for (int i = 0; i < 2; ++i) {
        auto* btn = new QPushButton(QString::fromUtf8(kSpinModeLabels[i]), grpMode);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnSpinMode[i] = btn;
        modeRow->addWidget(btn, 1);
    }
    modeLay->addLayout(modeRow);

    auto* slotCard = new QFrame(grpMode);
    slotCard->setObjectName(QStringLiteral("SlotCard"));
    auto* slotLay = new QVBoxLayout(slotCard);
    slotLay->setContentsMargins(7, 6, 7, 6);
    slotLay->setSpacing(5);

    auto* slotTop = new QHBoxLayout();
    slotTop->setSpacing(6);
    auto* lblSlotTitle = new QLabel(tr("Open Profile Curve"), slotCard);
    lblSlotTitle->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 11px;"));
    m_lblSpinProfileStatus = new QLabel(tr("Select an open profile curve"), slotCard);
    m_lblSpinProfileStatus->setObjectName(QStringLiteral("SlotStatusPill"));
    m_lblSpinProfileStatus->setProperty("statusState", QStringLiteral("missing"));
    m_lblSpinProfileStatus->setWordWrap(true);
    slotTop->addWidget(lblSlotTitle);
    slotTop->addWidget(m_lblSpinProfileStatus, 1);
    slotLay->addLayout(slotTop);

    auto* slotBtns = new QHBoxLayout();
    slotBtns->setSpacing(4);
    auto* btnSelect = new QPushButton(tr("Select"), slotCard);
    m_btnSpinFlipProfile = new QPushButton(tr("Flip"), slotCard);
    m_btnSpinFlipProfile->setCheckable(true);
    m_btnSpinFlipProfile->setToolTip(tr("Non-destructively flip profile radial direction"));
    m_btnSpinReverseAxis = new QPushButton(tr("Rev"), slotCard);
    m_btnSpinReverseAxis->setCheckable(true);
    m_btnSpinReverseAxis->setToolTip(tr("Non-destructively swap axis start/end anchor"));
    m_btnSpinClearProfile = new QPushButton(tr("Clear"), slotCard);
    slotBtns->addWidget(btnSelect);
    slotBtns->addWidget(m_btnSpinFlipProfile);
    slotBtns->addWidget(m_btnSpinReverseAxis);
    slotBtns->addWidget(m_btnSpinClearProfile);
    slotLay->addLayout(slotBtns);
    modeLay->addWidget(slotCard);

    m_chkSpinMirrorHalf = new QCheckBox(tr("Mirror Half-Profile"), grpMode);
    modeLay->addWidget(m_chkSpinMirrorHalf);
    layout->addWidget(grpMode);

    // Card 2: REVOLUTION & ELEVATION
    auto* grpRev = new QGroupBox(tr("REVOLUTION & ELEVATION"), panel);
    auto* revLay = new QVBoxLayout(grpRev);
    revLay->setSpacing(6);

    auto spinDraft = [this]() { scheduleSpinTurnPreview(false); };
    auto spinCommit = [this]() { scheduleSpinTurnPreview(true); };

    addDoubleSliderSpinRow(
        grpRev, revLay, tr("Start Angle"), 78,
        m_sliderSpinStartAngle, m_spinSpinStartAngle,
        0.0, 360.0, 5.0, 1, 10.0, 0.0, QStringLiteral("°"), 74,
        &m_isUpdatingSpinUi, spinDraft, spinCommit, &m_lblSpinStartAngle);

    addDoubleSliderSpinRow(
        grpRev, revLay, tr("Sweep Angle"), 78,
        m_sliderSpinSweepAngle, m_spinSpinSweepAngle,
        1.0, 360.0, 5.0, 1, 10.0, 360.0, QStringLiteral("°"), 74,
        &m_isUpdatingSpinUi, spinDraft, spinCommit, &m_lblSpinSweepAngle);

    addDoubleSliderSpinRow(
        grpRev, revLay, tr("Z Scale"), 78,
        m_sliderSpinZScale, m_spinSpinZScale,
        0.10, 5.00, 0.05, 2, 100.0, 1.00, tr(" x"), 74,
        &m_isUpdatingSpinUi, spinDraft, spinCommit);

    addDistanceSliderSpinRow(
        grpRev, revLay, tr("Z Offset"), 78,
        m_sliderSpinZOffset, m_spinSpinZOffset,
        SpinUnitKind::CoarseLength, -50.0, 100.0, 0.5, 10.0, 0.0, 74,
        &m_isUpdatingSpinUi, spinDraft, spinCommit);

    layout->addWidget(grpRev);

    buildCombineModeCard(
        panel, layout, m_btnSpinBlend, m_spinBlendModeIndex,
        &m_isUpdatingSpinUi, m_isLight,
        [this]() { scheduleSpinTurnPreview(true); });

    buildPreviewAndActionFooter(panel, layout, m_btnSpinPreview, m_btnSpinApply, m_btnSpinReset, m_btnSpinClose);
    updateSpinTurnEnablement();

    for (int i = 0; i < 2; ++i) {
        connect(m_btnSpinMode[i], &QPushButton::clicked, this, [this, i]() {
            m_spinModeIndex = i;
            for (int j = 0; j < 2; ++j) {
                if (m_btnSpinMode[j]) {
                    QSignalBlocker b(m_btnSpinMode[j]);
                    m_btnSpinMode[j]->setChecked(j == i);
                }
            }
            updateSpinTurnEnablement();
            if (!m_isUpdatingSpinUi) scheduleSpinTurnPreview(true);
        });
    }
    connect(btnSelect, &QPushButton::clicked, this, [this]() {
        emit spinTurnSelectProfileRequested();
    });
    connect(m_btnSpinFlipProfile, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingSpinUi) scheduleSpinTurnPreview(true);
    });
    connect(m_btnSpinReverseAxis, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingSpinUi) scheduleSpinTurnPreview(true);
    });
    connect(m_btnSpinClearProfile, &QPushButton::clicked, this, [this]() {
        setSpinTurnProfile(std::nullopt);
        scheduleSpinTurnPreview(true);
    });
    connect(m_chkSpinMirrorHalf, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingSpinUi) scheduleSpinTurnPreview(true);
    });
    connect(m_btnSpinPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingSpinUi) scheduleSpinTurnPreview(true);
    });
    connect(m_btnSpinApply, &QPushButton::clicked, this, [this]() {
        if (m_spinPreviewTimer) m_spinPreviewTimer->stop();
        emit spinTurnApplyRequested(spinTurnConfig());
    });
    connect(m_btnSpinReset, &QPushButton::clicked, this, [this]() {
        resetSpinTurnConfig();
        scheduleSpinTurnPreview(true);
    });
    connect(m_btnSpinClose, &QPushButton::clicked, this, [this]() {
        if (m_spinPreviewTimer) m_spinPreviewTimer->stop();
        emit spinTurnCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateSpinTurnEnablement() {
    const bool hasProfile = (m_spinProfileCurve.pointCount() >= 2 && !m_spinProfileCurve.isClosed());
    const bool isSpin = (m_spinModeIndex == 0);

    if (m_btnSpinFlipProfile) m_btnSpinFlipProfile->setEnabled(hasProfile);
    if (m_btnSpinReverseAxis) m_btnSpinReverseAxis->setEnabled(hasProfile);
    if (m_btnSpinClearProfile) m_btnSpinClearProfile->setEnabled(hasProfile);
    if (m_btnSpinApply) m_btnSpinApply->setEnabled(hasProfile);

    if (m_lblSpinStartAngle) m_lblSpinStartAngle->setEnabled(isSpin);
    if (m_sliderSpinStartAngle) m_sliderSpinStartAngle->setEnabled(isSpin);
    if (m_spinSpinStartAngle) m_spinSpinStartAngle->setEnabled(isSpin);
    if (m_lblSpinSweepAngle) m_lblSpinSweepAngle->setEnabled(isSpin);
    if (m_sliderSpinSweepAngle) m_sliderSpinSweepAngle->setEnabled(isSpin);
    if (m_spinSpinSweepAngle) m_spinSpinSweepAngle->setEnabled(isSpin);
}

void ToolSettingsDock::setSpinTurnProfile(const std::optional<core::Polyline>& profile) {
    if (profile.has_value() && profile->pointCount() >= 2 && !profile->isClosed()) {
        m_spinProfileCurve = *profile;
        const auto bb = m_spinProfileCurve.boundingBox();
        setSlotStatusBadge(
            m_lblSpinProfileStatus,
            tr("Open (%1 × %2 mm)").arg(bb.width(), 0, 'f', 1).arg(bb.height(), 0, 'f', 1),
            "ok");
    } else {
        m_spinProfileCurve.clear();
        setSlotStatusBadge(m_lblSpinProfileStatus, tr("Select an open profile curve"), "missing");
    }
    updateSpinTurnEnablement();
}

SpinTurnUiConfig ToolSettingsDock::spinTurnConfig() const {
    SpinTurnUiConfig cfg;
    cfg.livePreview = !m_btnSpinPreview || m_btnSpinPreview->isChecked();
    cfg.params.profileCurve = m_spinProfileCurve;
    cfg.params.mode = (m_spinModeIndex == 1) ? relief::SpinMode::Turn : relief::SpinMode::Spin;
    cfg.params.flipProfile = m_btnSpinFlipProfile && m_btnSpinFlipProfile->isChecked();
    cfg.params.reverseAxis = m_btnSpinReverseAxis && m_btnSpinReverseAxis->isChecked();
    cfg.params.mirrorProfile = m_chkSpinMirrorHalf && m_chkSpinMirrorHalf->isChecked();
    cfg.params.startAngleDeg = m_spinSpinStartAngle ? m_spinSpinStartAngle->value() : 0.0;
    cfg.params.sweepAngleDeg = m_spinSpinSweepAngle ? m_spinSpinSweepAngle->value() : 360.0;
    cfg.params.zScale = m_spinSpinZScale ? m_spinSpinZScale->value() : 1.0;
    cfg.params.zOffset = m_spinSpinZOffset ? readDistanceMm(m_spinSpinZOffset) : 0.0;
    cfg.params.blendMode = blendModeFromIndex(m_spinBlendModeIndex);
    return cfg;
}

void ToolSettingsDock::resetSpinTurnConfig() {
    m_isUpdatingSpinUi = true;
    m_spinModeIndex = 0;
    for (int i = 0; i < 2; ++i) {
        if (m_btnSpinMode[i]) {
            QSignalBlocker b(m_btnSpinMode[i]);
            m_btnSpinMode[i]->setChecked(i == 0);
        }
    }
    if (m_btnSpinFlipProfile) m_btnSpinFlipProfile->setChecked(false);
    if (m_btnSpinReverseAxis) m_btnSpinReverseAxis->setChecked(false);
    if (m_chkSpinMirrorHalf) m_chkSpinMirrorHalf->setChecked(false);
    if (m_spinSpinStartAngle) m_spinSpinStartAngle->setValue(0.0);
    if (m_spinSpinSweepAngle) m_spinSpinSweepAngle->setValue(360.0);
    if (m_spinSpinZScale) m_spinSpinZScale->setValue(1.0);
    writeDistanceSliderMm(m_sliderSpinZOffset, 10.0, m_spinSpinZOffset, 0.0);
    m_spinBlendModeIndex = 0;
    for (int i = 0; i < 6; ++i) {
        if (m_btnSpinBlend[i]) {
            QSignalBlocker b(m_btnSpinBlend[i]);
            m_btnSpinBlend[i]->setChecked(i == 0);
        }
    }
    setSpinTurnProfile(std::nullopt);
    m_isUpdatingSpinUi = false;
}

void ToolSettingsDock::scheduleSpinTurnPreview(bool immediate) {
    if (immediate) {
        if (m_spinPreviewTimer) m_spinPreviewTimer->stop();
        emit spinTurnPreviewRequested(spinTurnConfig());
    } else if (m_spinPreviewTimer) {
        m_spinPreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createWeaveReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("WeaveReliefPanel"));
    m_weavePanelRoot = panel;

    m_weavePreviewTimer = new QTimer(panel);
    m_weavePreviewTimer->setSingleShot(true);
    m_weavePreviewTimer->setInterval(85);
    connect(m_weavePreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingWeaveUi) {
            emit weavePreviewRequested(weaveReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    // Card 1: RIBBON PATHS
    auto* grpPaths = new QGroupBox(tr("RIBBON PATHS"), panel);
    auto* pathsLay = new QVBoxLayout(grpPaths);
    pathsLay->setSpacing(6);

    auto* slotCard = new QFrame(grpPaths);
    slotCard->setObjectName(QStringLiteral("SlotCard"));
    auto* slotLay = new QVBoxLayout(slotCard);
    slotLay->setContentsMargins(7, 6, 7, 6);
    slotLay->setSpacing(5);

    auto* slotTop = new QHBoxLayout();
    slotTop->setSpacing(6);
    auto* lblTitle = new QLabel(tr("Ribbon Vectors"), slotCard);
    lblTitle->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 11px;"));
    m_lblWeavePathStatus = new QLabel(tr("No ribbon vectors assigned"), slotCard);
    m_lblWeavePathStatus->setObjectName(QStringLiteral("SlotStatusPill"));
    m_lblWeavePathStatus->setProperty("statusState", QStringLiteral("missing"));
    m_lblWeavePathStatus->setWordWrap(true);
    slotTop->addWidget(lblTitle);
    slotTop->addWidget(m_lblWeavePathStatus, 1);
    slotLay->addLayout(slotTop);

    auto* slotBtns = new QHBoxLayout();
    slotBtns->setSpacing(4);
    auto* btnSelect = new QPushButton(tr("Select"), slotCard);
    m_btnWeaveInvertCrossings = new QPushButton(tr("Invert Crossings"), slotCard);
    m_btnWeaveInvertCrossings->setCheckable(true);
    m_btnWeaveClearRibbons = new QPushButton(tr("Clear"), slotCard);
    slotBtns->addWidget(btnSelect);
    slotBtns->addWidget(m_btnWeaveInvertCrossings, 1);
    slotBtns->addWidget(m_btnWeaveClearRibbons);
    slotLay->addLayout(slotBtns);
    pathsLay->addWidget(slotCard);
    layout->addWidget(grpPaths);

    // Card 2: PROFILE & CROSSING GEOMETRY
    auto* grpGeom = new QGroupBox(tr("PROFILE & CROSSING GEOMETRY"), panel);
    auto* geomLay = new QVBoxLayout(grpGeom);
    geomLay->setSpacing(6);

    auto* shapeRow = new QHBoxLayout();
    shapeRow->setSpacing(5);
    static constexpr const char* kShapeLabels[3] = {"Domed", "Bevelled", "Flat"};
    for (int i = 0; i < 3; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kShapeLabels[i]), grpGeom);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnWeaveShape[i] = btn;
        shapeRow->addWidget(btn, 1);
    }
    geomLay->addLayout(shapeRow);

    auto* cornerRow = new QHBoxLayout();
    cornerRow->setSpacing(5);
    static constexpr const char* kCornerLabels[2] = {"Round Corners", "Square Corners"};
    for (int i = 0; i < 2; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kCornerLabels[i]), grpGeom);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnWeaveCorner[i] = btn;
        cornerRow->addWidget(btn, 1);
    }
    geomLay->addLayout(cornerRow);

    auto weaveDraft = [this]() { scheduleWeavePreview(false); };
    auto weaveCommit = [this]() { scheduleWeavePreview(true); };

    addDistanceSliderSpinRow(
        grpGeom, geomLay, tr("Ribbon Width"), 78,
        m_sliderWeaveWidth, m_spinWeaveWidth,
        SpinUnitKind::CoarseLength, 0.5, 50.0, 0.5, 10.0, 5.0, 74,
        &m_isUpdatingWeaveUi, weaveDraft, weaveCommit);

    addDistanceSliderSpinRow(
        grpGeom, geomLay, tr("Ribbon Height"), 78,
        m_sliderWeaveHeight, m_spinWeaveHeight,
        SpinUnitKind::FineLength, 0.1, 30.0, 0.25, 20.0, 2.0, 74,
        &m_isUpdatingWeaveUi, weaveDraft, weaveCommit);

    addDistanceSliderSpinRow(
        grpGeom, geomLay, tr("Crossing Gap"), 78,
        m_sliderWeaveGap, m_spinWeaveGap,
        SpinUnitKind::FineLength, 0.0, 20.0, 0.25, 20.0, 1.5, 74,
        &m_isUpdatingWeaveUi, weaveDraft, weaveCommit);

    addDistanceSliderSpinRow(
        grpGeom, geomLay, tr("Z Offset"), 78,
        m_sliderWeaveZOffset, m_spinWeaveZOffset,
        SpinUnitKind::CoarseLength, -50.0, 100.0, 0.5, 10.0, 0.0, 74,
        &m_isUpdatingWeaveUi, weaveDraft, weaveCommit);

    layout->addWidget(grpGeom);

    buildCombineModeCard(
        panel, layout, m_btnWeaveBlend, m_weaveBlendModeIndex,
        &m_isUpdatingWeaveUi, m_isLight,
        [this]() { scheduleWeavePreview(true); });

    buildPreviewAndActionFooter(panel, layout, m_btnWeavePreview, m_btnWeaveApply, m_btnWeaveReset, m_btnWeaveClose);
    updateWeaveEnablement();

    connect(btnSelect, &QPushButton::clicked, this, [this]() {
        emit weaveSelectRibbonsRequested();
    });
    connect(m_btnWeaveInvertCrossings, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingWeaveUi) scheduleWeavePreview(true);
    });
    connect(m_btnWeaveClearRibbons, &QPushButton::clicked, this, [this]() {
        setWeaveRibbons({});
        scheduleWeavePreview(true);
    });
    for (int i = 0; i < 3; ++i) {
        connect(m_btnWeaveShape[i], &QPushButton::clicked, this, [this, i]() {
            m_weaveShapeIndex = i;
            for (int j = 0; j < 3; ++j) {
                if (m_btnWeaveShape[j]) {
                    QSignalBlocker b(m_btnWeaveShape[j]);
                    m_btnWeaveShape[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingWeaveUi) scheduleWeavePreview(true);
        });
    }
    for (int i = 0; i < 2; ++i) {
        connect(m_btnWeaveCorner[i], &QPushButton::clicked, this, [this, i]() {
            m_weaveCornerIndex = i;
            for (int j = 0; j < 2; ++j) {
                if (m_btnWeaveCorner[j]) {
                    QSignalBlocker b(m_btnWeaveCorner[j]);
                    m_btnWeaveCorner[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingWeaveUi) scheduleWeavePreview(true);
        });
    }
    connect(m_btnWeavePreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingWeaveUi) scheduleWeavePreview(true);
    });
    connect(m_btnWeaveApply, &QPushButton::clicked, this, [this]() {
        if (m_weavePreviewTimer) m_weavePreviewTimer->stop();
        emit weaveApplyRequested(weaveReliefConfig());
    });
    connect(m_btnWeaveReset, &QPushButton::clicked, this, [this]() {
        resetWeaveReliefConfig();
        scheduleWeavePreview(true);
    });
    connect(m_btnWeaveClose, &QPushButton::clicked, this, [this]() {
        if (m_weavePreviewTimer) m_weavePreviewTimer->stop();
        emit weaveCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateWeaveEnablement() {
    const bool hasRibbons = !m_weaveRibbons.empty();
    if (m_btnWeaveInvertCrossings) m_btnWeaveInvertCrossings->setEnabled(hasRibbons);
    if (m_btnWeaveClearRibbons) m_btnWeaveClearRibbons->setEnabled(hasRibbons);
    if (m_btnWeaveApply) m_btnWeaveApply->setEnabled(hasRibbons);
}

void ToolSettingsDock::setWeaveRibbons(const std::vector<core::Polyline>& ribbons) {
    m_weaveRibbons.clear();
    for (const auto& r : ribbons) {
        if (r.pointCount() >= 2) {
            m_weaveRibbons.push_back(r);
        }
    }
    if (m_weaveRibbons.empty()) {
        setSlotStatusBadge(m_lblWeavePathStatus, tr("No ribbon vectors assigned"), "missing");
    } else {
        setSlotStatusBadge(
            m_lblWeavePathStatus,
            tr("%1 ribbon vector(s) assigned").arg(m_weaveRibbons.size()),
            "ok");
    }
    updateWeaveEnablement();
}

WeaveReliefUiConfig ToolSettingsDock::weaveReliefConfig() const {
    WeaveReliefUiConfig cfg;
    cfg.livePreview = !m_btnWeavePreview || m_btnWeavePreview->isChecked();
    cfg.params.ribbons = m_weaveRibbons;
    cfg.params.invertCrossings = m_btnWeaveInvertCrossings && m_btnWeaveInvertCrossings->isChecked();
    switch (m_weaveShapeIndex) {
        case 1: cfg.params.profileShape = relief::RibbonProfileShape::Bevelled; break;
        case 2: cfg.params.profileShape = relief::RibbonProfileShape::Flat; break;
        default: cfg.params.profileShape = relief::RibbonProfileShape::Domed; break;
    }
    cfg.params.cornerMode = (m_weaveCornerIndex == 1)
        ? relief::WeaveCornerMode::Square
        : relief::WeaveCornerMode::Round;
    cfg.params.ribbonWidth = m_spinWeaveWidth ? readDistanceMm(m_spinWeaveWidth) : 5.0;
    cfg.params.ribbonHeight = m_spinWeaveHeight ? readDistanceMm(m_spinWeaveHeight) : 2.0;
    cfg.params.underOverAltitudeGap = m_spinWeaveGap ? readDistanceMm(m_spinWeaveGap) : 1.5;
    cfg.params.zOffset = m_spinWeaveZOffset ? readDistanceMm(m_spinWeaveZOffset) : 0.0;
    cfg.params.blendMode = blendModeFromIndex(m_weaveBlendModeIndex);
    return cfg;
}

void ToolSettingsDock::resetWeaveReliefConfig() {
    m_isUpdatingWeaveUi = true;
    if (m_btnWeaveInvertCrossings) m_btnWeaveInvertCrossings->setChecked(false);
    m_weaveShapeIndex = 0;
    for (int i = 0; i < 3; ++i) {
        if (m_btnWeaveShape[i]) {
            QSignalBlocker b(m_btnWeaveShape[i]);
            m_btnWeaveShape[i]->setChecked(i == 0);
        }
    }
    m_weaveCornerIndex = 0;
    for (int i = 0; i < 2; ++i) {
        if (m_btnWeaveCorner[i]) {
            QSignalBlocker b(m_btnWeaveCorner[i]);
            m_btnWeaveCorner[i]->setChecked(i == 0);
        }
    }
    writeDistanceSliderMm(m_sliderWeaveWidth, 10.0, m_spinWeaveWidth, 5.0);
    writeDistanceSliderMm(m_sliderWeaveHeight, 20.0, m_spinWeaveHeight, 2.0);
    writeDistanceSliderMm(m_sliderWeaveGap, 20.0, m_spinWeaveGap, 1.5);
    writeDistanceSliderMm(m_sliderWeaveZOffset, 10.0, m_spinWeaveZOffset, 0.0);
    m_weaveBlendModeIndex = 0;
    for (int i = 0; i < 6; ++i) {
        if (m_btnWeaveBlend[i]) {
            QSignalBlocker b(m_btnWeaveBlend[i]);
            m_btnWeaveBlend[i]->setChecked(i == 0);
        }
    }
    setWeaveRibbons({});
    m_isUpdatingWeaveUi = false;
}

void ToolSettingsDock::scheduleWeavePreview(bool immediate) {
    if (immediate) {
        if (m_weavePreviewTimer) m_weavePreviewTimer->stop();
        emit weavePreviewRequested(weaveReliefConfig());
    } else if (m_weavePreviewTimer) {
        m_weavePreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createTextureReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("TextureReliefPanel"));
    m_texturePanelRoot = panel;

    m_texturePreviewTimer = new QTimer(panel);
    m_texturePreviewTimer->setSingleShot(true);
    m_texturePreviewTimer->setInterval(85);
    connect(m_texturePreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingTextureUi) {
            emit texturePreviewRequested(textureReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto* grpPat = new QGroupBox(tr("PATTERN & VECTOR MASK"), panel);
    auto* patLay = new QVBoxLayout(grpPat);
    patLay->setSpacing(6);

    auto* patGrid = new QGridLayout();
    patGrid->setSpacing(5);
    static constexpr const char* kPatLabels[4] = {
        "Spherical Stipple", "Pyramid Faceted", "Wave Ripple", "Woodgrain"
    };
    for (int i = 0; i < 4; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kPatLabels[i]), grpPat);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnTexturePattern[i] = btn;
        patGrid->addWidget(btn, i / 2, i % 2);
    }
    patLay->addLayout(patGrid);

    m_lblTextureMaskInfo = new QLabel(tr("Scope: Whole Relief Block"), grpPat);
    m_lblTextureMaskInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblTextureMaskInfo->setWordWrap(true);
    patLay->addWidget(m_lblTextureMaskInfo);

    m_chkTextureClipMask = new QCheckBox(tr("Clip to Selected Closed Vectors"), grpPat);
    m_chkTextureClipMask->setChecked(true);
    m_chkTextureConcave = new QCheckBox(tr("Concave Dimples (Stipple)"), grpPat);
    m_chkTextureConcave->setChecked(true);
    patLay->addWidget(m_chkTextureClipMask);
    patLay->addWidget(m_chkTextureConcave);
    layout->addWidget(grpPat);

    auto* grpParams = new QGroupBox(tr("SPACING & DEPTH"), panel);
    auto* paramsLay = new QVBoxLayout(grpParams);
    paramsLay->setSpacing(6);

    auto texDraft = [this]() { scheduleTexturePreview(false); };
    auto texCommit = [this]() { scheduleTexturePreview(true); };

    addDistanceSliderSpinRow(
        grpParams, paramsLay, tr("Pitch X"), 78,
        m_sliderTexturePitchX, m_spinTexturePitchX,
        SpinUnitKind::CoarseLength, 0.5, 50.0, 0.5, 10.0, 5.0, 74,
        &m_isUpdatingTextureUi, texDraft, texCommit);
    addDistanceSliderSpinRow(
        grpParams, paramsLay, tr("Pitch Y"), 78,
        m_sliderTexturePitchY, m_spinTexturePitchY,
        SpinUnitKind::CoarseLength, 0.5, 50.0, 0.5, 10.0, 5.0, 74,
        &m_isUpdatingTextureUi, texDraft, texCommit);
    addDistanceSliderSpinRow(
        grpParams, paramsLay, tr("Amplitude"), 78,
        m_sliderTextureAmplitude, m_spinTextureAmplitude,
        SpinUnitKind::FineLength, 0.05, 20.0, 0.1, 20.0, 1.0, 74,
        &m_isUpdatingTextureUi, texDraft, texCommit);
    addDoubleSliderSpinRow(
        grpParams, paramsLay, tr("Angle"), 78,
        m_sliderTextureAngle, m_spinTextureAngle,
        -180.0, 180.0, 5.0, 1, 10.0, 0.0, QStringLiteral("°"), 74,
        &m_isUpdatingTextureUi, texDraft, texCommit);
    addDistanceSliderSpinRow(
        grpParams, paramsLay, tr("Z Offset"), 78,
        m_sliderTextureZOffset, m_spinTextureZOffset,
        SpinUnitKind::FineLength, -25.0, 25.0, 0.25, 20.0, 0.0, 74,
        &m_isUpdatingTextureUi, texDraft, texCommit);
    layout->addWidget(grpParams);

    buildCombineModeCard(
        panel, layout, m_btnTextureBlend, m_textureBlendModeIndex,
        &m_isUpdatingTextureUi, m_isLight,
        [this]() { scheduleTexturePreview(true); });

    buildPreviewAndActionFooter(panel, layout, m_btnTexturePreview, m_btnTextureApply, m_btnTextureReset, m_btnTextureClose);
    updateTextureEnablement();

    for (int i = 0; i < 4; ++i) {
        connect(m_btnTexturePattern[i], &QPushButton::clicked, this, [this, i]() {
            m_texturePatternIndex = i;
            for (int j = 0; j < 4; ++j) {
                if (m_btnTexturePattern[j]) {
                    QSignalBlocker b(m_btnTexturePattern[j]);
                    m_btnTexturePattern[j]->setChecked(j == i);
                }
            }
            updateTextureEnablement();
            if (!m_isUpdatingTextureUi) scheduleTexturePreview(true);
        });
    }
    connect(m_chkTextureClipMask, &QCheckBox::toggled, this, [this](bool) {
        updateTextureEnablement();
        if (!m_isUpdatingTextureUi) scheduleTexturePreview(true);
    });
    connect(m_chkTextureConcave, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingTextureUi) scheduleTexturePreview(true);
    });
    connect(m_btnTexturePreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingTextureUi) scheduleTexturePreview(true);
    });
    connect(m_btnTextureApply, &QPushButton::clicked, this, [this]() {
        if (m_texturePreviewTimer) m_texturePreviewTimer->stop();
        emit textureApplyRequested(textureReliefConfig());
    });
    connect(m_btnTextureReset, &QPushButton::clicked, this, [this]() {
        resetTextureReliefConfig();
        scheduleTexturePreview(true);
    });
    connect(m_btnTextureClose, &QPushButton::clicked, this, [this]() {
        if (m_texturePreviewTimer) m_texturePreviewTimer->stop();
        emit textureCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateTextureEnablement() {
    const bool hasMask = !m_textureMaskVectors.empty();
    const bool isStipple = (m_texturePatternIndex == 0);
    if (m_chkTextureClipMask) m_chkTextureClipMask->setEnabled(hasMask);
    if (m_chkTextureConcave) m_chkTextureConcave->setEnabled(isStipple);
}

void ToolSettingsDock::setTextureContext(const std::vector<core::Polyline>& closedMaskVectors) {
    m_textureMaskVectors.clear();
    for (const auto& poly : closedMaskVectors) {
        if (poly.isClosed() && poly.pointCount() >= 3) {
            m_textureMaskVectors.push_back(poly);
        }
    }
    if (m_lblTextureMaskInfo) {
        if (m_textureMaskVectors.empty()) {
            m_lblTextureMaskInfo->setText(tr("Scope: Whole Relief Block (no closed vector selected)"));
        } else {
            m_lblTextureMaskInfo->setText(
                tr("Mask: %1 closed vector(s) (islands preserved)").arg(m_textureMaskVectors.size()));
        }
    }
    updateTextureEnablement();
}

TextureReliefUiConfig ToolSettingsDock::textureReliefConfig() const {
    TextureReliefUiConfig cfg;
    cfg.livePreview = !m_btnTexturePreview || m_btnTexturePreview->isChecked();
    switch (m_texturePatternIndex) {
        case 1: cfg.params.patternType = relief::TexturePatternType::PyramidFaceted; break;
        case 2: cfg.params.patternType = relief::TexturePatternType::WaveRipple; break;
        case 3: cfg.params.patternType = relief::TexturePatternType::WoodgrainNoise; break;
        default: cfg.params.patternType = relief::TexturePatternType::SphericalStipple; break;
    }
    cfg.params.pitchX = m_spinTexturePitchX ? readDistanceMm(m_spinTexturePitchX) : 5.0;
    cfg.params.pitchY = m_spinTexturePitchY ? readDistanceMm(m_spinTexturePitchY) : 5.0;
    cfg.params.radius = std::min(cfg.params.pitchX, cfg.params.pitchY) * 0.4;
    cfg.params.amplitude = m_spinTextureAmplitude ? readDistanceMm(m_spinTextureAmplitude) : 1.0;
    cfg.params.angleDeg = m_spinTextureAngle ? m_spinTextureAngle->value() : 0.0;
    cfg.params.zOffset = m_spinTextureZOffset ? readDistanceMm(m_spinTextureZOffset) : 0.0;
    cfg.params.concave = !m_chkTextureConcave || m_chkTextureConcave->isChecked();
    cfg.params.maskVectors = m_textureMaskVectors;
    cfg.params.clipToVectors = !m_textureMaskVectors.empty() && (!m_chkTextureClipMask || m_chkTextureClipMask->isChecked());
    cfg.params.blendMode = blendModeFromIndex(m_textureBlendModeIndex);
    return cfg;
}

void ToolSettingsDock::resetTextureReliefConfig() {
    m_isUpdatingTextureUi = true;
    m_texturePatternIndex = 0;
    for (int i = 0; i < 4; ++i) {
        if (m_btnTexturePattern[i]) {
            QSignalBlocker b(m_btnTexturePattern[i]);
            m_btnTexturePattern[i]->setChecked(i == 0);
        }
    }
    if (m_chkTextureClipMask) m_chkTextureClipMask->setChecked(true);
    if (m_chkTextureConcave) m_chkTextureConcave->setChecked(true);
    writeDistanceSliderMm(m_sliderTexturePitchX, 10.0, m_spinTexturePitchX, 5.0);
    writeDistanceSliderMm(m_sliderTexturePitchY, 10.0, m_spinTexturePitchY, 5.0);
    writeDistanceSliderMm(m_sliderTextureAmplitude, 20.0, m_spinTextureAmplitude, 1.0);
    if (m_spinTextureAngle) m_spinTextureAngle->setValue(0.0);
    writeDistanceSliderMm(m_sliderTextureZOffset, 20.0, m_spinTextureZOffset, 0.0);
    m_textureBlendModeIndex = 0;
    for (int i = 0; i < 6; ++i) {
        if (m_btnTextureBlend[i]) {
            QSignalBlocker b(m_btnTextureBlend[i]);
            m_btnTextureBlend[i]->setChecked(i == 0);
        }
    }
    updateTextureEnablement();
    m_isUpdatingTextureUi = false;
}

void ToolSettingsDock::scheduleTexturePreview(bool immediate) {
    if (immediate) {
        if (m_texturePreviewTimer) m_texturePreviewTimer->stop();
        emit texturePreviewRequested(textureReliefConfig());
    } else if (m_texturePreviewTimer) {
        m_texturePreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createOffsetReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("OffsetReliefPanel"));
    m_offsetReliefPanelRoot = panel;

    m_offsetReliefPreviewTimer = new QTimer(panel);
    m_offsetReliefPreviewTimer->setSingleShot(true);
    m_offsetReliefPreviewTimer->setInterval(85);
    connect(m_offsetReliefPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingOffsetReliefUi && m_offsetReliefHasRelief) {
            emit offsetReliefPreviewRequested(offsetReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto* grp = new QGroupBox(tr("OFFSET RELIEF (3D SHELL)"), panel);
    auto* grpLay = new QVBoxLayout(grp);
    grpLay->setSpacing(6);

    auto* lblHint = new QLabel(tr("3D shell dilation (+) or erosion (-) along surface normals."), grp);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("font-size: 10px; opacity: 0.78;"));
    grpLay->addWidget(lblHint);

    m_lblOffsetReliefInfo = new QLabel(tr("Scope: Whole Active Layer"), grp);
    m_lblOffsetReliefInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblOffsetReliefInfo->setWordWrap(true);
    grpLay->addWidget(m_lblOffsetReliefInfo);

    auto offDraft = [this]() { scheduleOffsetReliefPreview(false); };
    auto offCommit = [this]() { scheduleOffsetReliefPreview(true); };

    addDistanceSliderSpinRow(
        grp, grpLay, tr("Offset Distance"), 88,
        m_sliderOffsetReliefDist, m_spinOffsetReliefDist,
        SpinUnitKind::FineLength, -9999.0, 9999.0, 0.25, 20.0, 1.0, 74,
        &m_isUpdatingOffsetReliefUi, offDraft, offCommit, nullptr, -25.0, 25.0);

    m_chkOffsetReliefVertical = new QCheckBox(tr("Vertical Z Shift Only"), grp);
    m_chkOffsetReliefClipMask = new QCheckBox(tr("Clip to Selected Vectors"), grp);
    grpLay->addWidget(m_chkOffsetReliefVertical);
    grpLay->addWidget(m_chkOffsetReliefClipMask);

    addDistanceSliderSpinRow(
        grp, grpLay, tr("Feather Edge"), 88,
        m_sliderOffsetReliefFeather, m_spinOffsetReliefFeather,
        SpinUnitKind::FineLength, 0.0, 9999.0, 0.25, 20.0, 0.0, 74,
        &m_isUpdatingOffsetReliefUi, offDraft, offCommit, &m_lblOffsetReliefFeather, 0.0, 15.0);

    layout->addWidget(grp);
    buildPreviewAndActionFooter(
        panel, layout, m_btnOffsetReliefPreview, m_btnOffsetReliefApply, m_btnOffsetReliefReset, m_btnOffsetReliefClose);
    updateOffsetReliefEnablement();

    connect(m_chkOffsetReliefVertical, &QCheckBox::toggled, this, [this](bool) {
        if (!m_isUpdatingOffsetReliefUi) scheduleOffsetReliefPreview(true);
    });
    connect(m_chkOffsetReliefClipMask, &QCheckBox::toggled, this, [this](bool) {
        updateOffsetReliefEnablement();
        if (!m_isUpdatingOffsetReliefUi) scheduleOffsetReliefPreview(true);
    });
    connect(m_btnOffsetReliefPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingOffsetReliefUi) scheduleOffsetReliefPreview(true);
    });
    connect(m_btnOffsetReliefApply, &QPushButton::clicked, this, [this]() {
        if (m_offsetReliefPreviewTimer) m_offsetReliefPreviewTimer->stop();
        emit offsetReliefApplyRequested(offsetReliefConfig());
    });
    connect(m_btnOffsetReliefReset, &QPushButton::clicked, this, [this]() {
        resetOffsetReliefConfig();
        scheduleOffsetReliefPreview(true);
    });
    connect(m_btnOffsetReliefClose, &QPushButton::clicked, this, [this]() {
        if (m_offsetReliefPreviewTimer) m_offsetReliefPreviewTimer->stop();
        emit offsetReliefCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateOffsetReliefEnablement() {
    const bool hasVecs = (m_offsetReliefClosedVectorCount > 0);
    const bool clipOn = hasVecs && m_chkOffsetReliefClipMask && m_chkOffsetReliefClipMask->isChecked();
    if (m_chkOffsetReliefClipMask) m_chkOffsetReliefClipMask->setEnabled(m_offsetReliefHasRelief && hasVecs);
    if (m_lblOffsetReliefFeather) m_lblOffsetReliefFeather->setEnabled(m_offsetReliefHasRelief && clipOn);
    if (m_sliderOffsetReliefFeather) m_sliderOffsetReliefFeather->setEnabled(m_offsetReliefHasRelief && clipOn);
    if (m_spinOffsetReliefFeather) m_spinOffsetReliefFeather->setEnabled(m_offsetReliefHasRelief && clipOn);
    if (m_btnOffsetReliefApply) m_btnOffsetReliefApply->setEnabled(m_offsetReliefHasRelief);
}

void ToolSettingsDock::setOffsetReliefContext(size_t closedVectorCount, bool hasRelief, double stockThicknessMm) {
    m_offsetReliefClosedVectorCount = closedVectorCount;
    m_offsetReliefHasRelief = hasRelief;
    if (m_sliderOffsetReliefDist) {
        const double maxSlide = std::max(20.0, stockThicknessMm);
        const int maxTicks = static_cast<int>(std::lround(maxSlide * 20.0));
        QSignalBlocker b(m_sliderOffsetReliefDist);
        m_sliderOffsetReliefDist->setRange(-maxTicks, maxTicks);
        if (m_spinOffsetReliefDist) {
            const int curTicks = static_cast<int>(std::lround(readDistanceMm(m_spinOffsetReliefDist) * 20.0));
            m_sliderOffsetReliefDist->setValue(std::clamp(curTicks, -maxTicks, maxTicks));
        }
    }
    if (m_lblOffsetReliefInfo) {
        if (!hasRelief) {
            m_lblOffsetReliefInfo->setText(tr("Active relief layer is flat (create or import a relief first)"));
        } else if (closedVectorCount == 0) {
            m_lblOffsetReliefInfo->setText(tr("Scope: Whole Active Layer"));
        } else {
            m_lblOffsetReliefInfo->setText(tr("Closed vectors selected: %1").arg(closedVectorCount));
        }
    }
    updateOffsetReliefEnablement();
}

OffsetReliefUiConfig ToolSettingsDock::offsetReliefConfig() const {
    OffsetReliefUiConfig cfg;
    cfg.livePreview = !m_btnOffsetReliefPreview || m_btnOffsetReliefPreview->isChecked();
    cfg.params.offsetMm = m_spinOffsetReliefDist ? readDistanceMm(m_spinOffsetReliefDist) : 1.0;
    cfg.params.verticalShiftOnly = m_chkOffsetReliefVertical && m_chkOffsetReliefVertical->isChecked();
    cfg.params.clipToVectors = (m_offsetReliefClosedVectorCount > 0) &&
                               m_chkOffsetReliefClipMask && m_chkOffsetReliefClipMask->isChecked();
    cfg.params.featherMm = m_spinOffsetReliefFeather ? readDistanceMm(m_spinOffsetReliefFeather) : 0.0;
    return cfg;
}

void ToolSettingsDock::resetOffsetReliefConfig() {
    m_isUpdatingOffsetReliefUi = true;
    writeDistanceSliderMm(m_sliderOffsetReliefDist, 20.0, m_spinOffsetReliefDist, 1.0);
    if (m_chkOffsetReliefVertical) m_chkOffsetReliefVertical->setChecked(false);
    if (m_chkOffsetReliefClipMask) m_chkOffsetReliefClipMask->setChecked(false);
    writeDistanceSliderMm(m_sliderOffsetReliefFeather, 20.0, m_spinOffsetReliefFeather, 0.0);
    updateOffsetReliefEnablement();
    m_isUpdatingOffsetReliefUi = false;
}

void ToolSettingsDock::scheduleOffsetReliefPreview(bool immediate) {
    if (!m_offsetReliefHasRelief) return;
    if (immediate) {
        if (m_offsetReliefPreviewTimer) m_offsetReliefPreviewTimer->stop();
        emit offsetReliefPreviewRequested(offsetReliefConfig());
    } else if (m_offsetReliefPreviewTimer) {
        m_offsetReliefPreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createEmbossReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("EmbossReliefPanel"));
    m_embossPanelRoot = panel;

    m_embossPreviewTimer = new QTimer(panel);
    m_embossPreviewTimer->setSingleShot(true);
    m_embossPreviewTimer->setInterval(85);
    connect(m_embossPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingEmbossUi && m_embossHasRelief) {
            emit embossReliefPreviewRequested(embossReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto* grp = new QGroupBox(tr("EMBOSS RELIEF (LOW-RELIEF)"), panel);
    auto* grpLay = new QVBoxLayout(grp);
    grpLay->setSpacing(6);

    auto* lblHint = new QLabel(tr("Compresses macro height to Target Height while keeping fine details crisp."), grp);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("font-size: 10px; opacity: 0.78;"));
    grpLay->addWidget(lblHint);

    m_lblEmbossInfo = new QLabel(tr("Scope: Whole Active Layer"), grp);
    m_lblEmbossInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblEmbossInfo->setWordWrap(true);
    grpLay->addWidget(m_lblEmbossInfo);

    auto embDraft = [this]() { scheduleEmbossReliefPreview(false); };
    auto embCommit = [this]() { scheduleEmbossReliefPreview(true); };

    addDistanceSliderSpinRow(
        grp, grpLay, tr("Target Height"), 88,
        m_sliderEmbossTargetH, m_spinEmbossTargetH,
        SpinUnitKind::FineLength, 0.05, 9999.0, 0.25, 20.0, 3.0, 74,
        &m_isUpdatingEmbossUi, embDraft, embCommit, nullptr, 0.2, 25.0);

    addDoubleSliderSpinRow(
        grp, grpLay, tr("Detail Boost"), 88,
        m_sliderEmbossDetail, m_spinEmbossDetail,
        0.0, 1.0, 0.05, 2, 100.0, 0.65, QString(), 74,
        &m_isUpdatingEmbossUi, embDraft, embCommit);

    m_chkEmbossClipMask = new QCheckBox(tr("Clip to Selected Vectors"), grp);
    grpLay->addWidget(m_chkEmbossClipMask);

    addDistanceSliderSpinRow(
        grp, grpLay, tr("Feather Edge"), 88,
        m_sliderEmbossFeather, m_spinEmbossFeather,
        SpinUnitKind::FineLength, 0.0, 9999.0, 0.25, 20.0, 0.0, 74,
        &m_isUpdatingEmbossUi, embDraft, embCommit, &m_lblEmbossFeather, 0.0, 15.0);

    layout->addWidget(grp);
    buildPreviewAndActionFooter(
        panel, layout, m_btnEmbossPreview, m_btnEmbossApply, m_btnEmbossReset, m_btnEmbossClose);
    updateEmbossReliefEnablement();

    connect(m_chkEmbossClipMask, &QCheckBox::toggled, this, [this](bool) {
        updateEmbossReliefEnablement();
        if (!m_isUpdatingEmbossUi) scheduleEmbossReliefPreview(true);
    });
    connect(m_btnEmbossPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingEmbossUi) scheduleEmbossReliefPreview(true);
    });
    connect(m_btnEmbossApply, &QPushButton::clicked, this, [this]() {
        if (m_embossPreviewTimer) m_embossPreviewTimer->stop();
        emit embossReliefApplyRequested(embossReliefConfig());
    });
    connect(m_btnEmbossReset, &QPushButton::clicked, this, [this]() {
        resetEmbossReliefConfig();
        scheduleEmbossReliefPreview(true);
    });
    connect(m_btnEmbossClose, &QPushButton::clicked, this, [this]() {
        if (m_embossPreviewTimer) m_embossPreviewTimer->stop();
        emit embossReliefCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateEmbossReliefEnablement() {
    const bool hasVecs = (m_embossClosedVectorCount > 0);
    const bool clipOn = hasVecs && m_chkEmbossClipMask && m_chkEmbossClipMask->isChecked();
    if (m_chkEmbossClipMask) m_chkEmbossClipMask->setEnabled(m_embossHasRelief && hasVecs);
    if (m_lblEmbossFeather) m_lblEmbossFeather->setEnabled(m_embossHasRelief && clipOn);
    if (m_sliderEmbossFeather) m_sliderEmbossFeather->setEnabled(m_embossHasRelief && clipOn);
    if (m_spinEmbossFeather) m_spinEmbossFeather->setEnabled(m_embossHasRelief && clipOn);
    if (m_btnEmbossApply) m_btnEmbossApply->setEnabled(m_embossHasRelief);
}

void ToolSettingsDock::setEmbossReliefContext(size_t closedVectorCount, bool hasRelief, double stockThicknessMm) {
    m_embossClosedVectorCount = closedVectorCount;
    m_embossHasRelief = hasRelief;
    if (m_sliderEmbossTargetH) {
        const double maxSlide = std::max(25.0, stockThicknessMm);
        const int minTicks = static_cast<int>(std::lround(0.2 * 20.0));
        const int maxTicks = static_cast<int>(std::lround(maxSlide * 20.0));
        QSignalBlocker b(m_sliderEmbossTargetH);
        m_sliderEmbossTargetH->setRange(minTicks, maxTicks);
        if (m_spinEmbossTargetH) {
            const int curTicks = static_cast<int>(std::lround(readDistanceMm(m_spinEmbossTargetH) * 20.0));
            m_sliderEmbossTargetH->setValue(std::clamp(curTicks, minTicks, maxTicks));
        }
    }
    if (m_lblEmbossInfo) {
        if (!hasRelief) {
            m_lblEmbossInfo->setText(tr("Active relief layer is flat (create or import a relief first)"));
        } else if (closedVectorCount == 0) {
            m_lblEmbossInfo->setText(tr("Scope: Whole Active Layer"));
        } else {
            m_lblEmbossInfo->setText(tr("Closed vectors selected: %1").arg(closedVectorCount));
        }
    }
    updateEmbossReliefEnablement();
}

EmbossReliefUiConfig ToolSettingsDock::embossReliefConfig() const {
    EmbossReliefUiConfig cfg;
    cfg.livePreview = !m_btnEmbossPreview || m_btnEmbossPreview->isChecked();
    cfg.params.targetMaxHeightMm = m_spinEmbossTargetH ? readDistanceMm(m_spinEmbossTargetH) : 3.0;
    cfg.params.detailPreservation = m_spinEmbossDetail ? m_spinEmbossDetail->value() : 0.65;
    cfg.params.clipToVectors = (m_embossClosedVectorCount > 0) &&
                               m_chkEmbossClipMask && m_chkEmbossClipMask->isChecked();
    cfg.params.featherMm = m_spinEmbossFeather ? readDistanceMm(m_spinEmbossFeather) : 0.0;
    return cfg;
}

void ToolSettingsDock::resetEmbossReliefConfig() {
    m_isUpdatingEmbossUi = true;
    writeDistanceSliderMm(m_sliderEmbossTargetH, 20.0, m_spinEmbossTargetH, 3.0);
    if (m_spinEmbossDetail) m_spinEmbossDetail->setValue(0.65);
    if (m_chkEmbossClipMask) m_chkEmbossClipMask->setChecked(false);
    writeDistanceSliderMm(m_sliderEmbossFeather, 20.0, m_spinEmbossFeather, 0.0);
    updateEmbossReliefEnablement();
    m_isUpdatingEmbossUi = false;
}

void ToolSettingsDock::scheduleEmbossReliefPreview(bool immediate) {
    if (!m_embossHasRelief) return;
    if (immediate) {
        if (m_embossPreviewTimer) m_embossPreviewTimer->stop();
        emit embossReliefPreviewRequested(embossReliefConfig());
    } else if (m_embossPreviewTimer) {
        m_embossPreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createScaleReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("ScaleReliefPanel"));
    m_scaleReliefPanelRoot = panel;

    m_scalePreviewTimer = new QTimer(panel);
    m_scalePreviewTimer->setSingleShot(true);
    m_scalePreviewTimer->setInterval(85);
    connect(m_scalePreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingScaleReliefUi && m_scaleHasRelief) {
            emit scaleReliefPreviewRequested(scaleReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto* grp = new QGroupBox(tr("SCALE RELIEF (Z HEIGHT)"), panel);
    auto* grpLay = new QVBoxLayout(grp);
    grpLay->setSpacing(6);

    auto* lblHint = new QLabel(tr("Scales active relief height proportionally by Factor or Target Peak Height with live 3D preview."), grp);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("font-size: 10px; opacity: 0.78;"));
    grpLay->addWidget(lblHint);

    m_lblScaleReliefInfo = new QLabel(tr("Scope: Whole Active Layer"), grp);
    m_lblScaleReliefInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblScaleReliefInfo->setWordWrap(true);
    grpLay->addWidget(m_lblScaleReliefInfo);

    auto* modeRow = new QHBoxLayout();
    modeRow->setSpacing(5);
    const QString modeLabels[2] = {tr("Scale Factor (x)"), tr("Target Height")};
    for (int i = 0; i < 2; ++i) {
        auto* btn = new QPushButton(modeLabels[i], grp);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnScaleMode[i] = btn;
        modeRow->addWidget(btn, 1);
    }
    grpLay->addLayout(modeRow);

    auto syncFromFactor = [this]() {
        if (!m_isUpdatingScaleReliefUi && m_scalePeakAbsMm > 1e-6 && m_spinScaleFactor && m_spinScaleTargetH) {
            m_isUpdatingScaleReliefUi = true;
            const double f = std::clamp(m_spinScaleFactor->value(), 0.001, 100.0);
            writeDistanceSliderMm(m_sliderScaleTargetH, 20.0, m_spinScaleTargetH, m_scalePeakAbsMm * f);
            m_isUpdatingScaleReliefUi = false;
        }
        updateScaleReliefRangeLabel();
    };
    auto syncFromTargetH = [this]() {
        if (!m_isUpdatingScaleReliefUi && m_scalePeakAbsMm > 1e-6 && m_spinScaleFactor && m_spinScaleTargetH) {
            m_isUpdatingScaleReliefUi = true;
            const double targetMm = std::max(0.001, readDistanceMm(m_spinScaleTargetH));
            const double f = std::clamp(targetMm / m_scalePeakAbsMm, 0.001, 100.0);
            m_spinScaleFactor->setValue(f);
            if (m_sliderScaleFactor) {
                const QSignalBlocker b(m_sliderScaleFactor);
                m_sliderScaleFactor->setValue(std::clamp(static_cast<int>(std::lround(f * 100.0)),
                                                         m_sliderScaleFactor->minimum(),
                                                         m_sliderScaleFactor->maximum()));
            }
            m_isUpdatingScaleReliefUi = false;
        }
        updateScaleReliefRangeLabel();
    };

    auto scaleFactorDraft = [this, syncFromFactor]() {
        syncFromFactor();
        scheduleScaleReliefPreview(false);
    };
    auto scaleFactorCommit = [this, syncFromFactor]() {
        syncFromFactor();
        scheduleScaleReliefPreview(true);
    };
    auto targetHDraft = [this, syncFromTargetH]() {
        syncFromTargetH();
        scheduleScaleReliefPreview(false);
    };
    auto targetHCommit = [this, syncFromTargetH]() {
        syncFromTargetH();
        scheduleScaleReliefPreview(true);
    };

    addDoubleSliderSpinRow(
        grp, grpLay, tr("Scale Factor"), 88,
        m_sliderScaleFactor, m_spinScaleFactor,
        0.001, 100.0, 0.05, 3, 100.0, 1.0, QStringLiteral(" x"), 74,
        &m_isUpdatingScaleReliefUi, scaleFactorDraft, scaleFactorCommit,
        &m_lblScaleFactor, 0.05, 5.0);

    addDistanceSliderSpinRow(
        grp, grpLay, tr("Target Height"), 88,
        m_sliderScaleTargetH, m_spinScaleTargetH,
        SpinUnitKind::FineLength, 0.001, 9999.0, 0.25, 20.0, 5.0, 74,
        &m_isUpdatingScaleReliefUi, targetHDraft, targetHCommit,
        &m_lblScaleTargetH, 0.05, 50.0);

    m_lblScaleReliefRange = new QLabel(tr("Z Range: --"), grp);
    m_lblScaleReliefRange->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblScaleReliefRange->setWordWrap(true);
    grpLay->addWidget(m_lblScaleReliefRange);

    m_chkScaleClipMask = new QCheckBox(tr("Clip to Selected Vectors"), grp);
    grpLay->addWidget(m_chkScaleClipMask);

    auto scaleFeatherDraft = [this]() { scheduleScaleReliefPreview(false); };
    auto scaleFeatherCommit = [this]() { scheduleScaleReliefPreview(true); };
    addDistanceSliderSpinRow(
        grp, grpLay, tr("Feather Edge"), 88,
        m_sliderScaleFeather, m_spinScaleFeather,
        SpinUnitKind::FineLength, 0.0, 9999.0, 0.25, 20.0, 0.0, 74,
        &m_isUpdatingScaleReliefUi, scaleFeatherDraft, scaleFeatherCommit,
        &m_lblScaleFeather, 0.0, 15.0);

    layout->addWidget(grp);
    buildPreviewAndActionFooter(
        panel, layout, m_btnScalePreview, m_btnScaleApply, m_btnScaleReset, m_btnScaleClose);
    updateScaleReliefEnablement();

    for (int i = 0; i < 2; ++i) {
        connect(m_btnScaleMode[i], &QPushButton::clicked, this, [this, i]() {
            m_scaleModeIndex = i;
            for (int j = 0; j < 2; ++j) {
                if (m_btnScaleMode[j]) {
                    QSignalBlocker b(m_btnScaleMode[j]);
                    m_btnScaleMode[j]->setChecked(j == i);
                }
            }
            updateScaleReliefEnablement();
            updateScaleReliefRangeLabel();
            if (!m_isUpdatingScaleReliefUi) scheduleScaleReliefPreview(true);
        });
    }
    connect(m_chkScaleClipMask, &QCheckBox::toggled, this, [this](bool) {
        updateScaleReliefEnablement();
        if (!m_isUpdatingScaleReliefUi) scheduleScaleReliefPreview(true);
    });
    connect(m_btnScalePreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingScaleReliefUi) scheduleScaleReliefPreview(true);
    });
    connect(m_btnScaleApply, &QPushButton::clicked, this, [this]() {
        if (m_scalePreviewTimer) m_scalePreviewTimer->stop();
        emit scaleReliefApplyRequested(scaleReliefConfig());
    });
    connect(m_btnScaleReset, &QPushButton::clicked, this, [this]() {
        resetScaleReliefConfig();
        scheduleScaleReliefPreview(true);
    });
    connect(m_btnScaleClose, &QPushButton::clicked, this, [this]() {
        if (m_scalePreviewTimer) m_scalePreviewTimer->stop();
        emit scaleReliefCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateScaleReliefEnablement() {
    const bool hasVecs = (m_scaleClosedVectorCount > 0);
    const bool clipOn = hasVecs && m_chkScaleClipMask && m_chkScaleClipMask->isChecked();
    const bool factorMode = (m_scaleModeIndex == 0);

    if (m_lblScaleFactor) m_lblScaleFactor->setEnabled(m_scaleHasRelief && factorMode);
    if (m_sliderScaleFactor) m_sliderScaleFactor->setEnabled(m_scaleHasRelief && factorMode);
    if (m_spinScaleFactor) m_spinScaleFactor->setEnabled(m_scaleHasRelief && factorMode);

    if (m_lblScaleTargetH) m_lblScaleTargetH->setEnabled(m_scaleHasRelief && !factorMode);
    if (m_sliderScaleTargetH) m_sliderScaleTargetH->setEnabled(m_scaleHasRelief && !factorMode);
    if (m_spinScaleTargetH) m_spinScaleTargetH->setEnabled(m_scaleHasRelief && !factorMode);

    if (m_chkScaleClipMask) m_chkScaleClipMask->setEnabled(m_scaleHasRelief && hasVecs);
    if (m_lblScaleFeather) m_lblScaleFeather->setEnabled(m_scaleHasRelief && clipOn);
    if (m_sliderScaleFeather) m_sliderScaleFeather->setEnabled(m_scaleHasRelief && clipOn);
    if (m_spinScaleFeather) m_spinScaleFeather->setEnabled(m_scaleHasRelief && clipOn);
    if (m_btnScaleApply) m_btnScaleApply->setEnabled(m_scaleHasRelief);
}

void ToolSettingsDock::updateScaleReliefRangeLabel() {
    if (!m_lblScaleReliefRange) return;
    if (!m_scaleHasRelief) {
        m_lblScaleReliefRange->setText(tr("Z Range: --"));
        return;
    }
    double effFactor = 1.0;
    if (m_scaleModeIndex == 1 && m_scalePeakAbsMm > 1e-6 && m_spinScaleTargetH) {
        effFactor = std::clamp(std::max(0.001, readDistanceMm(m_spinScaleTargetH)) / m_scalePeakAbsMm, 0.001, 100.0);
    } else if (m_spinScaleFactor) {
        effFactor = std::clamp(m_spinScaleFactor->value(), 0.001, 100.0);
    }
    const double curMin = core::AppSettings::mmToUnit(m_scaleBaseMinZMm, m_displayUnit);
    const double curMax = core::AppSettings::mmToUnit(m_scaleBaseMaxZMm, m_displayUnit);
    const double newMin = core::AppSettings::mmToUnit(m_scaleBaseMinZMm * effFactor, m_displayUnit);
    const double newMax = core::AppSettings::mmToUnit(m_scaleBaseMaxZMm * effFactor, m_displayUnit);
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
    m_lblScaleReliefRange->setText(
        tr("Z: [%1 .. %2] -> [%3 .. %4]%5")
            .arg(curMin, 0, 'f', m_displayDecimals)
            .arg(curMax, 0, 'f', m_displayDecimals)
            .arg(newMin, 0, 'f', m_displayDecimals)
            .arg(newMax, 0, 'f', m_displayDecimals)
            .arg(sfx));
}

void ToolSettingsDock::setScaleReliefContext(
    size_t closedVectorCount,
    bool hasRelief,
    double minZMm,
    double maxZMm,
    double stockThicknessMm
) {
    m_scaleClosedVectorCount = closedVectorCount;
    m_scaleHasRelief = hasRelief;
    m_scaleBaseMinZMm = minZMm;
    m_scaleBaseMaxZMm = maxZMm;
    m_scalePeakAbsMm = std::max(std::abs(minZMm), std::abs(maxZMm));

    if (m_sliderScaleTargetH) {
        const double maxSlide = std::max({25.0, stockThicknessMm * 2.0, m_scalePeakAbsMm * 3.0});
        const int minTicks = std::max(1, static_cast<int>(std::lround(0.05 * 20.0)));
        const int maxTicks = static_cast<int>(std::lround(maxSlide * 20.0));
        QSignalBlocker b(m_sliderScaleTargetH);
        m_sliderScaleTargetH->setRange(minTicks, maxTicks);
    }

    m_isUpdatingScaleReliefUi = true;
    const double f = m_spinScaleFactor ? std::clamp(m_spinScaleFactor->value(), 0.001, 100.0) : 1.0;
    if (m_scalePeakAbsMm > 1e-6 && m_spinScaleTargetH) {
        if (m_scaleModeIndex == 0) {
            writeDistanceSliderMm(m_sliderScaleTargetH, 20.0, m_spinScaleTargetH, m_scalePeakAbsMm * f);
        } else if (m_spinScaleFactor) {
            const double desiredMm = std::max(0.001, readDistanceMm(m_spinScaleTargetH));
            const double syncedF = std::clamp(desiredMm / m_scalePeakAbsMm, 0.001, 100.0);
            m_spinScaleFactor->setValue(syncedF);
            if (m_sliderScaleFactor) {
                QSignalBlocker b(m_sliderScaleFactor);
                m_sliderScaleFactor->setValue(std::clamp(static_cast<int>(std::lround(syncedF * 100.0)),
                                                         m_sliderScaleFactor->minimum(),
                                                         m_sliderScaleFactor->maximum()));
            }
        }
    }
    m_isUpdatingScaleReliefUi = false;

    if (m_lblScaleReliefInfo) {
        if (!hasRelief) {
            m_lblScaleReliefInfo->setText(tr("Active relief layer is flat (create or import a relief first)"));
        } else if (closedVectorCount == 0) {
            m_lblScaleReliefInfo->setText(tr("Scope: Whole Active Layer"));
        } else {
            m_lblScaleReliefInfo->setText(tr("Closed vectors selected: %1").arg(closedVectorCount));
        }
    }
    updateScaleReliefRangeLabel();
    updateScaleReliefEnablement();
}

ScaleReliefUiConfig ToolSettingsDock::scaleReliefConfig() const {
    ScaleReliefUiConfig cfg;
    cfg.livePreview = !m_btnScalePreview || m_btnScalePreview->isChecked();
    cfg.params.mode = (m_scaleModeIndex == 1)
        ? relief::ScaleReliefMode::TargetHeight
        : relief::ScaleReliefMode::Factor;
    cfg.params.scaleFactor = m_spinScaleFactor ? m_spinScaleFactor->value() : 1.0;
    cfg.params.targetHeightMm = m_spinScaleTargetH ? readDistanceMm(m_spinScaleTargetH) : 5.0;
    cfg.params.clipToVectors = (m_scaleClosedVectorCount > 0) &&
                               m_chkScaleClipMask && m_chkScaleClipMask->isChecked();
    cfg.params.featherMm = m_spinScaleFeather ? readDistanceMm(m_spinScaleFeather) : 0.0;
    return cfg;
}

void ToolSettingsDock::resetScaleReliefConfig() {
    m_isUpdatingScaleReliefUi = true;
    m_scaleModeIndex = 0;
    for (int i = 0; i < 2; ++i) {
        if (m_btnScaleMode[i]) {
            QSignalBlocker b(m_btnScaleMode[i]);
            m_btnScaleMode[i]->setChecked(i == 0);
        }
    }
    if (m_spinScaleFactor) {
        QSignalBlocker b(m_spinScaleFactor);
        m_spinScaleFactor->setValue(1.0);
    }
    if (m_sliderScaleFactor) {
        QSignalBlocker b(m_sliderScaleFactor);
        m_sliderScaleFactor->setValue(100);
    }
    const double basePeak = (m_scalePeakAbsMm > 1e-6) ? m_scalePeakAbsMm : 5.0;
    writeDistanceSliderMm(m_sliderScaleTargetH, 20.0, m_spinScaleTargetH, basePeak);
    if (m_chkScaleClipMask) m_chkScaleClipMask->setChecked(false);
    writeDistanceSliderMm(m_sliderScaleFeather, 20.0, m_spinScaleFeather, 0.0);
    m_isUpdatingScaleReliefUi = false;
    updateScaleReliefRangeLabel();
    updateScaleReliefEnablement();
}

void ToolSettingsDock::scheduleScaleReliefPreview(bool immediate) {
    if (!m_scaleHasRelief) return;
    if (immediate) {
        if (m_scalePreviewTimer) m_scalePreviewTimer->stop();
        emit scaleReliefPreviewRequested(scaleReliefConfig());
    } else if (m_scalePreviewTimer) {
        m_scalePreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createZeroReliefPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("ZeroReliefPanel"));
    m_zeroReliefPanelRoot = panel;

    m_zeroPreviewTimer = new QTimer(panel);
    m_zeroPreviewTimer->setSingleShot(true);
    m_zeroPreviewTimer->setInterval(85);
    connect(m_zeroPreviewTimer, &QTimer::timeout, this, [this]() {
        if (!m_isUpdatingZeroUi && m_zeroHasRelief && m_zeroClosedVectorCount > 0) {
            emit zeroReliefPreviewRequested(zeroReliefConfig());
        }
    });

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto* grpScope = new QGroupBox(tr("ZERO SCOPE (BY CLOSED VECTORS)"), panel);
    auto* scopeLay = new QVBoxLayout(grpScope);
    scopeLay->setSpacing(6);

    auto* scopeRow = new QHBoxLayout();
    scopeRow->setSpacing(5);
    static constexpr const char* kZeroLabels[2] = {"Zero Inside", "Zero Outside"};
    static constexpr const char* kZeroIcons[2] = {
        ":/icons/icons/relief/ReliefZeroInside.svg",
        ":/icons/icons/relief/ReliefZeroOutside.svg"
    };
    for (int i = 0; i < 2; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kZeroLabels[i]), grpScope);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("iconPath", QString::fromLatin1(kZeroIcons[i]));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kZeroIcons[i]), m_isLight));
        btn->setIconSize(QSize(16, 16));
        m_btnZeroScope[i] = btn;
        scopeRow->addWidget(btn, 1);
    }
    scopeLay->addLayout(scopeRow);

    m_lblZeroReliefInfo = new QLabel(tr("Select closed vector(s) on the 2D canvas"), grpScope);
    m_lblZeroReliefInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblZeroReliefInfo->setWordWrap(true);
    scopeLay->addWidget(m_lblZeroReliefInfo);
    layout->addWidget(grpScope);

    auto* grpEdge = new QGroupBox(tr("EDGE TRANSITION"), panel);
    auto* edgeLay = new QVBoxLayout(grpEdge);
    edgeLay->setSpacing(6);

    auto zeroDraft = [this]() { scheduleZeroReliefPreview(false); };
    auto zeroCommit = [this]() { scheduleZeroReliefPreview(true); };

    addDistanceSliderSpinRow(
        grpEdge, edgeLay, tr("Feather Edge"), 88,
        m_sliderZeroFeather, m_spinZeroFeather,
        SpinUnitKind::FineLength, 0.0, 9999.0, 0.25, 20.0, 0.0, 74,
        &m_isUpdatingZeroUi, zeroDraft, zeroCommit, nullptr, 0.0, 15.0);
    layout->addWidget(grpEdge);

    buildPreviewAndActionFooter(
        panel, layout, m_btnZeroPreview, m_btnZeroApply, m_btnZeroReset, m_btnZeroClose);
    updateZeroReliefEnablement();

    for (int i = 0; i < 2; ++i) {
        connect(m_btnZeroScope[i], &QPushButton::clicked, this, [this, i]() {
            m_zeroScopeIndex = i;
            for (int j = 0; j < 2; ++j) {
                if (m_btnZeroScope[j]) {
                    QSignalBlocker b(m_btnZeroScope[j]);
                    m_btnZeroScope[j]->setChecked(j == i);
                }
            }
            if (!m_isUpdatingZeroUi) scheduleZeroReliefPreview(true);
        });
    }
    connect(m_btnZeroPreview, &QPushButton::toggled, this, [this](bool) {
        if (!m_isUpdatingZeroUi) scheduleZeroReliefPreview(true);
    });
    connect(m_btnZeroApply, &QPushButton::clicked, this, [this]() {
        if (m_zeroPreviewTimer) m_zeroPreviewTimer->stop();
        emit zeroReliefApplyRequested(zeroReliefConfig());
    });
    connect(m_btnZeroReset, &QPushButton::clicked, this, [this]() {
        resetZeroReliefConfig();
        scheduleZeroReliefPreview(true);
    });
    connect(m_btnZeroClose, &QPushButton::clicked, this, [this]() {
        if (m_zeroPreviewTimer) m_zeroPreviewTimer->stop();
        emit zeroReliefCancelRequested();
    });

    return panel;
}

void ToolSettingsDock::updateZeroReliefEnablement() {
    const bool ready = m_zeroHasRelief && (m_zeroClosedVectorCount > 0);
    if (m_btnZeroApply) m_btnZeroApply->setEnabled(ready);
}

void ToolSettingsDock::setZeroReliefContext(size_t closedVectorCount, bool hasRelief) {
    m_zeroClosedVectorCount = closedVectorCount;
    m_zeroHasRelief = hasRelief;
    if (m_lblZeroReliefInfo) {
        if (!hasRelief) {
            m_lblZeroReliefInfo->setText(tr("Active relief layer is flat (create or import a relief first)"));
        } else if (closedVectorCount == 0) {
            m_lblZeroReliefInfo->setText(tr("Select 1+ closed vector(s) on the 2D canvas (islands preserved)"));
        } else {
            m_lblZeroReliefInfo->setText(
                tr("%1 closed vector(s) selected (even-odd islands preserved)").arg(closedVectorCount));
        }
    }
    updateZeroReliefEnablement();
}

void ToolSettingsDock::setZeroReliefScope(relief::ZeroVectorScope scope) {
    m_zeroScopeIndex = (scope == relief::ZeroVectorScope::Outside) ? 1 : 0;
    for (int i = 0; i < 2; ++i) {
        if (m_btnZeroScope[i]) {
            QSignalBlocker b(m_btnZeroScope[i]);
            m_btnZeroScope[i]->setChecked(i == m_zeroScopeIndex);
        }
    }
}

ZeroReliefUiConfig ToolSettingsDock::zeroReliefConfig() const {
    ZeroReliefUiConfig cfg;
    cfg.scope = (m_zeroScopeIndex == 1)
        ? relief::ZeroVectorScope::Outside
        : relief::ZeroVectorScope::Inside;
    cfg.featherMm = m_spinZeroFeather ? readDistanceMm(m_spinZeroFeather) : 0.0;
    cfg.livePreview = !m_btnZeroPreview || m_btnZeroPreview->isChecked();
    return cfg;
}

void ToolSettingsDock::resetZeroReliefConfig() {
    m_isUpdatingZeroUi = true;
    setZeroReliefScope(relief::ZeroVectorScope::Inside);
    writeDistanceSliderMm(m_sliderZeroFeather, 20.0, m_spinZeroFeather, 0.0);
    updateZeroReliefEnablement();
    m_isUpdatingZeroUi = false;
}

void ToolSettingsDock::scheduleZeroReliefPreview(bool immediate) {
    if (!m_zeroHasRelief || m_zeroClosedVectorCount == 0) return;
    if (immediate) {
        if (m_zeroPreviewTimer) m_zeroPreviewTimer->stop();
        emit zeroReliefPreviewRequested(zeroReliefConfig());
    } else if (m_zeroPreviewTimer) {
        m_zeroPreviewTimer->start();
    }
}

QWidget* ToolSettingsDock::createSculptingPanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("SculptingPanel"));
    m_sculptPanelRoot = panel;

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto emitChange = [this]() {
        if (m_isUpdatingSculptUi) return;
        updateSculptEnablement();
        emit sculptConfigChanged(sculptConfig());
    };

    // Card 1: SCULPT BRUSH
    auto* grpBrush = new QGroupBox(tr("SCULPT BRUSH"), panel);
    auto* brushLay = new QVBoxLayout(grpBrush);
    brushLay->setSpacing(6);

    auto* brushGrid = new QGridLayout();
    brushGrid->setSpacing(5);
    struct BrushDef {
        const char* label;
        const char* iconPath;
    };
    static constexpr BrushDef kBrushDefs[5] = {
        {"Smooth",  ":/icons/icons/relief/sculpt_smooth.svg"},
        {"Deposit", ":/icons/icons/relief/sculpt_deposit.svg"},
        {"Carve",   ":/icons/icons/relief/sculpt_carve.svg"},
        {"Smudge",  ":/icons/icons/relief/sculpt_smudge.svg"},
        {"Eraser",  ":/icons/icons/relief/sculpt_eraser.svg"}
    };
    for (int i = 0; i < 5; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kBrushDefs[i].label), grpBrush);
        btn->setCheckable(true);
        btn->setChecked(i == 1);
        btn->setProperty("iconPath", QString::fromLatin1(kBrushDefs[i].iconPath));
        btn->setIcon(ThemeIcon::get(QString::fromLatin1(kBrushDefs[i].iconPath), m_isLight));
        btn->setIconSize(QSize(16, 16));
        m_btnSculptBrush[i] = btn;
        brushGrid->addWidget(btn, i / 3, i % 3);
    }
    brushLay->addLayout(brushGrid);

    auto* falloffRow = new QHBoxLayout();
    falloffRow->setSpacing(6);
    auto* lblFalloff = new QLabel(tr("Falloff Curve"), grpBrush);
    lblFalloff->setFixedWidth(88);
    m_comboSculptFalloff = new QComboBox(grpBrush);
    m_comboSculptFalloff->addItem(tr("Hermite (S-Curve)"), static_cast<int>(relief::FalloffType::Hermite));
    m_comboSculptFalloff->addItem(tr("Cosine Bell"),       static_cast<int>(relief::FalloffType::CosineBell));
    m_comboSculptFalloff->addItem(tr("Spherical"),         static_cast<int>(relief::FalloffType::Spherical));
    m_comboSculptFalloff->addItem(tr("Linear"),            static_cast<int>(relief::FalloffType::Linear));
    m_comboSculptFalloff->addItem(tr("Gaussian"),          static_cast<int>(relief::FalloffType::Gaussian));
    m_comboSculptFalloff->addItem(tr("Flat"),              static_cast<int>(relief::FalloffType::Flat));
    falloffRow->addWidget(lblFalloff);
    falloffRow->addWidget(m_comboSculptFalloff, 1);
    brushLay->addLayout(falloffRow);
    layout->addWidget(grpBrush);

    // Card 2: BRUSH SETTINGS
    auto* grpSettings = new QGroupBox(tr("BRUSH SETTINGS"), panel);
    auto* settingsLay = new QVBoxLayout(grpSettings);
    settingsLay->setSpacing(6);

    addDistanceSliderSpinRow(
        grpSettings, settingsLay, tr("Radius"), 88,
        m_sliderSculptRadius, m_spinSculptRadius,
        SpinUnitKind::CoarseLength, 0.5, 9999.0, 0.5, 10.0, 12.0, 74,
        &m_isUpdatingSculptUi, emitChange, emitChange, nullptr, 0.5, 80.0);

    addDoubleSliderSpinRow(
        grpSettings, settingsLay, tr("Strength"), 88,
        m_sliderSculptStrength, m_spinSculptStrength,
        1.0, 100.0, 1.0, 0, 1.0, 50.0, QStringLiteral(" %"), 74,
        &m_isUpdatingSculptUi, emitChange, emitChange);

    addDistanceSliderSpinRow(
        grpSettings, settingsLay, tr("Max Rate"), 88,
        m_sliderSculptMaxRate, m_spinSculptMaxRate,
        SpinUnitKind::FineLength, 0.05, 9999.0, 0.05, 20.0, 1.50, 74,
        &m_isUpdatingSculptUi, emitChange, emitChange, nullptr, 0.05, 10.0);

    addDistanceSliderSpinRow(
        grpSettings, settingsLay, tr("Filter Radius"), 88,
        m_sliderSculptFilterRadius, m_spinSculptFilterRadius,
        SpinUnitKind::FineLength, 0.5, 9999.0, 0.25, 20.0, 3.00, 74,
        &m_isUpdatingSculptUi, emitChange, emitChange, &m_lblSculptFilterRadius, 0.5, 20.0);

    addDoubleSliderSpinRow(
        grpSettings, settingsLay, tr("Stroke Spacing"), 88,
        m_sliderSculptSpacing, m_spinSculptSpacing,
        5.0, 50.0, 1.0, 0, 1.0, 15.0, QStringLiteral(" %"), 74,
        &m_isUpdatingSculptUi, emitChange, emitChange);

    layout->addWidget(grpSettings);

    // Card 3: LIMITS, MASK & BASELINE
    auto* grpLimits = new QGroupBox(tr("LIMITS, MASK & BASELINE"), panel);
    auto* limitsLay = new QVBoxLayout(grpLimits);
    limitsLay->setSpacing(6);

    auto* modeRow = new QHBoxLayout();
    modeRow->setSpacing(5);
    static constexpr const char* kModeLabels[3] = {"Normal", "Raise Only", "Lower Only"};
    for (int i = 0; i < 3; ++i) {
        auto* btn = new QPushButton(QString::fromLatin1(kModeLabels[i]), grpLimits);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        m_btnSculptHeightMode[i] = btn;
        modeRow->addWidget(btn, 1);
    }
    limitsLay->addLayout(modeRow);

    m_chkSculptNegativeZ = new QCheckBox(tr("Allow Negative Z (Below Zero Plane)"), grpLimits);
    m_chkSculptNegativeZ->setChecked(false);
    limitsLay->addWidget(m_chkSculptNegativeZ);

    m_chkSculptClipMask = new QCheckBox(tr("Clip to Selected Vectors (0 closed)"), grpLimits);
    m_chkSculptClipMask->setChecked(false);
    limitsLay->addWidget(m_chkSculptClipMask);

    auto* matRow = new QHBoxLayout();
    matRow->setSpacing(6);
    auto* lblMat = new QLabel(tr("3D Material"), grpLimits);
    lblMat->setFixedWidth(88);
    m_comboSculptMaterial = new QComboBox(grpLimits);
    m_comboSculptMaterial->addItem(tr("Light Wood"),       0);
    m_comboSculptMaterial->addItem(tr("Gold / Brass"),     1);
    m_comboSculptMaterial->addItem(tr("Silver CAD"),       2);
    m_comboSculptMaterial->addItem(tr("Resin / Wax (Sculpt)"), 3);
    m_comboSculptMaterial->addItem(tr("Height Spectrum"),  4);
    {
        const int defMat = core::AppSettings::instance().data().default3DMaterial;
        const int matIdx = m_comboSculptMaterial->findData(defMat);
        m_comboSculptMaterial->setCurrentIndex(matIdx >= 0 ? matIdx : 3);
    }
    matRow->addWidget(lblMat);
    matRow->addWidget(m_comboSculptMaterial, 1);
    limitsLay->addLayout(matRow);

    auto* detailRow = new QHBoxLayout();
    detailRow->setSpacing(6);
    auto* lblDetail = new QLabel(tr("Sculpt Display"), grpLimits);
    lblDetail->setFixedWidth(88);
    m_comboSculptDetail = new QComboBox(grpLimits);
    m_comboSculptDetail->addItem(tr("Native (1:1)"),       0);
    m_comboSculptDetail->addItem(tr("Balanced (1024px)"), 1024);
    m_comboSculptDetail->addItem(tr("Fast (512px)"),      512);
    {
        const int defDisp = core::AppSettings::instance().data().defaultSculptDisplay;
        const int dispIdx = m_comboSculptDetail->findData(defDisp);
        m_comboSculptDetail->setCurrentIndex(dispIdx >= 0 ? dispIdx : 0);
    }
    m_comboSculptDetail->setToolTip(
        tr("Display mesh resolution during sculpting (internal relief always stays full 1:1)."));
    detailRow->addWidget(lblDetail);
    detailRow->addWidget(m_comboSculptDetail, 1);
    limitsLay->addLayout(detailRow);

    m_lblSculptInfo = new QLabel(
        tr("LMB Sculpt · MMB / Alt+LMB Orbit · RMB Pan · [ / ] or Shift+Wheel Resize"),
        grpLimits);
    m_lblSculptInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblSculptInfo->setWordWrap(true);
    limitsLay->addWidget(m_lblSculptInfo);

    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(6);
    m_btnSculptResetBaseline = new QPushButton(tr("Reset Baseline"), grpLimits);
    m_btnSculptResetBaseline->setObjectName(QStringLiteral("BtnSecondary"));
    m_btnSculptClose = new QPushButton(tr("Close"), grpLimits);
    m_btnSculptClose->setObjectName(QStringLiteral("BtnPrimary"));
    actionRow->addWidget(m_btnSculptResetBaseline, 1);
    actionRow->addWidget(m_btnSculptClose, 1);
    limitsLay->addLayout(actionRow);

    layout->addWidget(grpLimits);
    layout->addStretch(1);

    updateSculptEnablement();

    for (int i = 0; i < 5; ++i) {
        connect(m_btnSculptBrush[i], &QPushButton::clicked, this, [this, i, emitChange]() {
            m_sculptBrushIndex = i;
            for (int j = 0; j < 5; ++j) {
                if (m_btnSculptBrush[j]) {
                    QSignalBlocker b(m_btnSculptBrush[j]);
                    m_btnSculptBrush[j]->setChecked(j == i);
                }
            }
            emitChange();
        });
    }
    for (int i = 0; i < 3; ++i) {
        connect(m_btnSculptHeightMode[i], &QPushButton::clicked, this, [this, i, emitChange]() {
            m_sculptHeightModeIndex = i;
            for (int j = 0; j < 3; ++j) {
                if (m_btnSculptHeightMode[j]) {
                    QSignalBlocker b(m_btnSculptHeightMode[j]);
                    m_btnSculptHeightMode[j]->setChecked(j == i);
                }
            }
            emitChange();
        });
    }
    connect(m_comboSculptFalloff, qOverload<int>(&QComboBox::currentIndexChanged), this, [emitChange](int) {
        emitChange();
    });
    connect(m_chkSculptNegativeZ, &QCheckBox::toggled, this, [emitChange](bool) { emitChange(); });
    connect(m_chkSculptClipMask, &QCheckBox::toggled, this, [emitChange](bool) { emitChange(); });
    connect(m_comboSculptMaterial, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (m_isUpdatingSculptUi || idx < 0) return;
        const int preset = m_comboSculptMaterial->itemData(idx).toInt();
        emit sculptMaterialChanged(preset);
    });
    connect(m_comboSculptDetail, qOverload<int>(&QComboBox::currentIndexChanged), this, [emitChange](int) {
        emitChange();
    });
    connect(m_btnSculptResetBaseline, &QPushButton::clicked, this, [this]() {
        emit sculptResetBaselineRequested();
    });
    connect(m_btnSculptClose, &QPushButton::clicked, this, [this]() {
        emit sculptCloseRequested();
    });

    return panel;
}

void ToolSettingsDock::updateSculptEnablement() {
    const bool isSmooth = (m_sculptBrushIndex == static_cast<int>(relief::BrushType::Smooth));
    if (m_lblSculptFilterRadius) m_lblSculptFilterRadius->setEnabled(isSmooth);
    if (m_sliderSculptFilterRadius) m_sliderSculptFilterRadius->setEnabled(isSmooth);
    if (m_spinSculptFilterRadius) m_spinSculptFilterRadius->setEnabled(isSmooth);
}

void ToolSettingsDock::setSculptContext(size_t closedVectorCount, const QString& layerName, int currentMaterialPreset) {
    m_sculptClosedVectorCount = closedVectorCount;
    m_sculptLayerName = layerName;

    const bool prevUpd = m_isUpdatingSculptUi;
    m_isUpdatingSculptUi = true;
    if (m_chkSculptClipMask) {
        m_chkSculptClipMask->setText(
            tr("Clip to Selected Vectors (%1 closed)").arg(closedVectorCount));
    }
    if (m_comboSculptMaterial) {
        const int idx = m_comboSculptMaterial->findData(currentMaterialPreset);
        if (idx >= 0) m_comboSculptMaterial->setCurrentIndex(idx);
    }
    if (m_lblSculptInfo) {
        const QString targetName = layerName.isEmpty() ? tr("Active Layer") : layerName;
        m_lblSculptInfo->setText(
            tr("Target: %1 · LMB Sculpt · MMB / Alt+LMB Orbit · RMB Pan · [ / ] Resize")
                .arg(targetName));
    }
    m_isUpdatingSculptUi = prevUpd;
}

void ToolSettingsDock::setSculptBrushType(relief::BrushType type) {
    const int idx = std::clamp(static_cast<int>(type), 0, 4);
    m_sculptBrushIndex = idx;
    for (int j = 0; j < 5; ++j) {
        if (m_btnSculptBrush[j]) {
            QSignalBlocker b(m_btnSculptBrush[j]);
            m_btnSculptBrush[j]->setChecked(j == idx);
        }
    }
    updateSculptEnablement();
    if (!m_isUpdatingSculptUi) {
        emit sculptConfigChanged(sculptConfig());
    }
}

void ToolSettingsDock::adjustSculptBrushRadius(int steps) {
    if (!m_spinSculptRadius || steps == 0) return;
    const double curMm = readDistanceMm(m_spinSculptRadius);
    const double deltaMm = (curMm >= 20.0 ? 2.0 : (curMm >= 5.0 ? 1.0 : 0.5)) * static_cast<double>(steps);
    writeDistanceMm(m_spinSculptRadius, std::clamp(curMm + deltaMm, 0.5, 9999.0));
}

SculptUiConfig ToolSettingsDock::sculptConfig() const {
    SculptUiConfig cfg;
    cfg.brush.type = static_cast<relief::BrushType>(std::clamp(m_sculptBrushIndex, 0, 4));
    cfg.brush.falloff = m_comboSculptFalloff
        ? static_cast<relief::FalloffType>(m_comboSculptFalloff->currentData().toInt())
        : relief::FalloffType::Hermite;
    cfg.brush.heightMode = static_cast<relief::SculptHeightMode>(std::clamp(m_sculptHeightModeIndex, 0, 2));
    cfg.brush.allowNegativeZ = m_chkSculptNegativeZ ? m_chkSculptNegativeZ->isChecked() : false;
    cfg.brush.radius = m_spinSculptRadius ? readDistanceMm(m_spinSculptRadius) : 12.0;
    cfg.brush.strength = m_spinSculptStrength ? (m_spinSculptStrength->value() / 100.0) : 0.50;
    cfg.brush.maxRate = m_spinSculptMaxRate ? readDistanceMm(m_spinSculptMaxRate) : 1.50;
    cfg.brush.filterRadius = m_spinSculptFilterRadius ? readDistanceMm(m_spinSculptFilterRadius) : 3.0;
    cfg.brush.strokeSpacing = m_spinSculptSpacing ? (m_spinSculptSpacing->value() / 100.0) : 0.15;
    cfg.clipToSelectedVectors = m_chkSculptClipMask ? m_chkSculptClipMask->isChecked() : false;
    cfg.materialPreset = m_comboSculptMaterial ? m_comboSculptMaterial->currentData().toInt() : 3;
    cfg.visualMaxDim = m_comboSculptDetail ? m_comboSculptDetail->currentData().toInt() : 0;
    return cfg;
}

void ToolSettingsDock::resetSculptConfig() {
    m_isUpdatingSculptUi = true;
    m_sculptBrushIndex = static_cast<int>(relief::BrushType::Deposit);
    for (int j = 0; j < 5; ++j) {
        if (m_btnSculptBrush[j]) {
            QSignalBlocker b(m_btnSculptBrush[j]);
            m_btnSculptBrush[j]->setChecked(j == m_sculptBrushIndex);
        }
    }
    if (m_comboSculptFalloff) m_comboSculptFalloff->setCurrentIndex(0);
    writeDistanceSliderMm(m_sliderSculptRadius, 10.0, m_spinSculptRadius, 12.0);
    if (m_spinSculptStrength) m_spinSculptStrength->setValue(50.0);
    writeDistanceSliderMm(m_sliderSculptMaxRate, 20.0, m_spinSculptMaxRate, 1.50);
    writeDistanceSliderMm(m_sliderSculptFilterRadius, 20.0, m_spinSculptFilterRadius, 3.0);
    if (m_spinSculptSpacing) m_spinSculptSpacing->setValue(15.0);
    m_sculptHeightModeIndex = 0;
    for (int j = 0; j < 3; ++j) {
        if (m_btnSculptHeightMode[j]) {
            QSignalBlocker b(m_btnSculptHeightMode[j]);
            m_btnSculptHeightMode[j]->setChecked(j == 0);
        }
    }
    if (m_chkSculptNegativeZ) m_chkSculptNegativeZ->setChecked(false);
    if (m_chkSculptClipMask) m_chkSculptClipMask->setChecked(false);
    {
        const auto& prefs = core::AppSettings::instance().data();
        if (m_comboSculptMaterial) {
            const int matIdx = m_comboSculptMaterial->findData(prefs.default3DMaterial);
            m_comboSculptMaterial->setCurrentIndex(matIdx >= 0 ? matIdx : 3);
        }
        if (m_comboSculptDetail) {
            const int dispIdx = m_comboSculptDetail->findData(prefs.defaultSculptDisplay);
            m_comboSculptDetail->setCurrentIndex(dispIdx >= 0 ? dispIdx : 0);
        }
    }
    updateSculptEnablement();
    m_isUpdatingSculptUi = false;
}

void ToolSettingsDock::applyDefaultPreferences() {
    const auto& prefs = core::AppSettings::instance().data();
    if (m_comboSculptDetail) {
        const QSignalBlocker b(m_comboSculptDetail);
        const int dispIdx = m_comboSculptDetail->findData(prefs.defaultSculptDisplay);
        if (dispIdx >= 0) m_comboSculptDetail->setCurrentIndex(dispIdx);
    }
    if (m_comboSculptMaterial) {
        const QSignalBlocker b(m_comboSculptMaterial);
        const int matIdx = m_comboSculptMaterial->findData(prefs.default3DMaterial);
        if (matIdx >= 0) m_comboSculptMaterial->setCurrentIndex(matIdx);
    }
    if (m_spinHalftoneSafeZ) {
        const QSignalBlocker b(m_spinHalftoneSafeZ);
        writeDistanceMm(m_spinHalftoneSafeZ, prefs.defaultSafeZMm);
    }
}

QWidget* ToolSettingsDock::createHalftonePanel() {
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("HalftonePanel"));
    m_halftonePanelRoot = panel;

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto emitParamChange = [this]() {
        if (m_isUpdatingHalftoneUi) return;
        updateHalftoneEnablement();
        emit halftoneSourceOrParamsChanged(halftoneConfig());
    };

    auto makeRowSpin = [&](QWidget* parentGrp, QVBoxLayout* parentLay, const QString& label,
                           double minV, double maxV, double step, int decimals, double initV, const QString& suffix) {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        row->addWidget(new QLabel(label, parentGrp), 1);
        auto* spin = new QDoubleSpinBox(parentGrp);
        spin->setRange(minV, maxV);
        spin->setSingleStep(step);
        spin->setDecimals(decimals);
        spin->setValue(initV);
        if (!suffix.isEmpty()) spin->setSuffix(suffix);
        spin->setMinimumWidth(82);
        row->addWidget(spin);
        parentLay->addLayout(row);
        connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [emitParamChange](double) {
            emitParamChange();
        });
        return spin;
    };

    auto makeDistRowSpin = [&](QWidget* parentGrp, QVBoxLayout* parentLay, const QString& label,
                               SpinUnitKind kind, double minMm, double maxMm, double stepMm, double initMm) {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);
        row->addWidget(new QLabel(label, parentGrp), 1);
        auto* spin = new QDoubleSpinBox(parentGrp);
        spin->setMinimumWidth(90);
        registerDistanceSpin(spin, minMm, maxMm, stepMm, initMm, kind);
        row->addWidget(spin);
        parentLay->addLayout(row);
        connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [emitParamChange](double) {
            emitParamChange();
        });
        return spin;
    };

    // Card 1: SOURCE & PATTERN
    auto* grpSource = new QGroupBox(tr("SOURCE & PATTERN"), panel);
    auto* srcLay = new QVBoxLayout(grpSource);
    srcLay->setSpacing(6);

    auto* srcRow = new QHBoxLayout();
    srcRow->setSpacing(6);
    srcRow->addWidget(new QLabel(tr("Source:"), grpSource));
    m_comboHalftoneSource = new QComboBox(grpSource);
    m_comboHalftoneSource->addItem(tr("Active Bitmap Layer"));
    m_comboHalftoneSource->addItem(tr("All Visible Layers (Merged)"));
    srcRow->addWidget(m_comboHalftoneSource, 1);
    srcLay->addLayout(srcRow);

    m_lblHalftoneSourceInfo = new QLabel(tr("No active bitmap layer"), grpSource);
    m_lblHalftoneSourceInfo->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblHalftoneSourceInfo->setWordWrap(true);
    srcLay->addWidget(m_lblHalftoneSourceInfo);

    m_chkHalftoneClipMask = new QCheckBox(tr("Clip to Selected Vector Boundary"), grpSource);
    srcLay->addWidget(m_chkHalftoneClipMask);
    m_spinHalftoneClipMargin = makeDistRowSpin(grpSource, srcLay, tr("Boundary Margin:"), SpinUnitKind::FineLength, -20.0, 20.0, 0.2, 0.0);

    auto* patGrid = new QGridLayout();
    patGrid->setSpacing(5);
    const char* patLabels[4] = {"Grid Dots", "Staggered Dots", "Linear Grooves", "Sine Wave"};
    for (int i = 0; i < 4; ++i) {
        auto* btn = new QPushButton(QString::fromUtf8(patLabels[i]), grpSource);
        btn->setCheckable(true);
        btn->setChecked(i == m_halftonePatternIndex);
        m_btnHalftonePattern[i] = btn;
        patGrid->addWidget(btn, i / 2, i % 2);
        connect(btn, &QPushButton::clicked, this, [this, i, emitParamChange]() {
            m_isUpdatingHalftoneUi = true;
            m_halftonePatternIndex = i;
            for (int k = 0; k < 4; ++k) {
                if (m_btnHalftonePattern[k]) m_btnHalftonePattern[k]->setChecked(k == i);
            }
            if (m_spinHalftoneAngle) {
                m_spinHalftoneAngle->setValue(i == 0 ? 0.0 : 45.0);
            }
            m_isUpdatingHalftoneUi = false;
            emitParamChange();
        });
    }
    srcLay->addLayout(patGrid);

    m_spinHalftoneAngle      = makeRowSpin(grpSource, srcLay, QStringLiteral("Angle:"), -180.0, 180.0, 5.0, 1, 45.0, QStringLiteral("°"));
    m_spinHalftonePitch      = makeDistRowSpin(grpSource, srcLay, tr("Pitch / Spacing:"), SpinUnitKind::FineLength, 0.4, 50.0, 0.25, 3.0);
    m_spinHalftoneSampleStep = makeDistRowSpin(grpSource, srcLay, tr("Sample Step:"), SpinUnitKind::FineLength, 0.1, 5.0, 0.05, 0.30);
    m_spinHalftoneWavePeriod = makeDistRowSpin(grpSource, srcLay, tr("Wave Period:"), SpinUnitKind::CoarseLength, 0.5, 50.0, 0.5, 6.0);
    layout->addWidget(grpSource);

    // Card 2: TONAL & SIZE MAPPING
    auto* grpTone = new QGroupBox(tr("TONAL & SIZE MAPPING"), panel);
    auto* toneLay = new QVBoxLayout(grpTone);
    toneLay->setSpacing(6);

    m_spinHalftoneMinSize   = makeDistRowSpin(grpTone, toneLay, tr("Min Size:"), SpinUnitKind::FineLength, 0.0, 20.0, 0.05, 0.30);
    m_spinHalftoneMaxSize   = makeDistRowSpin(grpTone, toneLay, tr("Max Size:"), SpinUnitKind::FineLength, 0.1, 30.0, 0.10, 2.80);
    m_spinHalftoneSkipBelow = makeDistRowSpin(grpTone, toneLay, tr("Skip Below:"), SpinUnitKind::FineLength, 0.0, 5.0, 0.05, 0.20);

    addDoubleSliderSpinRow(
        grpTone, toneLay, tr("Gamma"), 50,
        m_sliderHalftoneGamma, m_spinHalftoneGamma,
        0.20, 3.00, 0.05, 2, 100.0, 1.00, QString(), 68,
        &m_isUpdatingHalftoneUi, emitParamChange, emitParamChange);

    m_chkHalftoneInvert       = new QCheckBox(tr("Invert Tone (White Ink on Dark)"), grpTone);
    m_chkHalftoneAreaWeighted = new QCheckBox(tr("Area-Weighted Dots (Photographic)"), grpTone);
    m_chkHalftoneAreaWeighted->setChecked(true);
    m_chkHalftonePreSmooth    = new QCheckBox(tr("Pre-Smooth (Anti-Noise)"), grpTone);
    toneLay->addWidget(m_chkHalftoneInvert);
    toneLay->addWidget(m_chkHalftoneAreaWeighted);
    toneLay->addWidget(m_chkHalftonePreSmooth);
    layout->addWidget(grpTone);

    // Card 3: OUTPUT & TOOL
    auto* grpOut = new QGroupBox(tr("OUTPUT & TOOL"), panel);
    auto* outLay = new QVBoxLayout(grpOut);
    outLay->setSpacing(6);

    auto* outBtnRow = new QHBoxLayout();
    outBtnRow->setSpacing(6);
    m_btnHalftoneOutVectors = new QPushButton(tr("Generate CAD Vectors"), grpOut);
    m_btnHalftoneOutVectors->setCheckable(true);
    m_btnHalftoneOutToolpath = new QPushButton(tr("Generate V-Bit Toolpath"), grpOut);
    m_btnHalftoneOutToolpath->setCheckable(true);
    m_btnHalftoneOutToolpath->setChecked(true);
    outBtnRow->addWidget(m_btnHalftoneOutVectors, 1);
    outBtnRow->addWidget(m_btnHalftoneOutToolpath, 1);
    outLay->addLayout(outBtnRow);

    auto* nameRow = new QHBoxLayout();
    nameRow->setSpacing(6);
    nameRow->addWidget(new QLabel(tr("Name:"), grpOut));
    m_editHalftoneName = new QLineEdit(tr("CNC Halftone 1"), grpOut);
    nameRow->addWidget(m_editHalftoneName, 1);
    outLay->addLayout(nameRow);

    auto* toolRow = new QHBoxLayout();
    toolRow->setSpacing(6);
    toolRow->addWidget(new QLabel(tr("Tool:"), grpOut));
    m_comboHalftoneTool = new QComboBox(grpOut);
    toolRow->addWidget(m_comboHalftoneTool, 1);
    outLay->addLayout(toolRow);

    m_spinHalftoneMaxDepth = makeDistRowSpin(grpOut, outLay, tr("Max Cut Depth:"), SpinUnitKind::FineLength, 0.1, 25.0, 0.1, 3.00);
    m_spinHalftoneSafeZ    = makeDistRowSpin(grpOut, outLay, tr("Safe Z:"), SpinUnitKind::CoarseLength, 0.5, 50.0, 0.5,
                                             std::clamp(core::AppSettings::instance().data().defaultSafeZMm, 0.5, 50.0));
    m_spinHalftoneStepdown   = makeDistRowSpin(grpOut, outLay, tr("Stepdown:"), SpinUnitKind::FineLength, 0.05, 25.0, 0.10, 1.50);
    m_spinHalftoneFeedRate   = makeDistRowSpin(grpOut, outLay, tr("Feed Rate:"), SpinUnitKind::FeedRate, 10.0, 20000.0, 50.0, 1800.0);
    m_spinHalftonePlungeRate = makeDistRowSpin(grpOut, outLay, tr("Plunge Rate:"), SpinUnitKind::FeedRate, 10.0, 15000.0, 50.0, 500.0);

    {
        auto* rpmRow = new QHBoxLayout();
        rpmRow->setSpacing(6);
        rpmRow->addWidget(new QLabel(tr("Spindle Speed:"), grpOut), 1);
        m_spinHalftoneSpindleRpm = new QSpinBox(grpOut);
        m_spinHalftoneSpindleRpm->setRange(1000, 40000);
        m_spinHalftoneSpindleRpm->setSingleStep(1000);
        m_spinHalftoneSpindleRpm->setValue(18000);
        m_spinHalftoneSpindleRpm->setSuffix(QStringLiteral(" RPM"));
        m_spinHalftoneSpindleRpm->setMinimumWidth(82);
        rpmRow->addWidget(m_spinHalftoneSpindleRpm);
        outLay->addLayout(rpmRow);
        connect(m_spinHalftoneSpindleRpm, qOverload<int>(&QSpinBox::valueChanged), this, [emitParamChange](int) {
            emitParamChange();
        });
    }

    m_chkHalftoneBidirectional = new QCheckBox(tr("Bidirectional Zig-Zag"), grpOut);
    m_chkHalftoneBidirectional->setChecked(true);
    m_chkHalftoneLiftOnWhite = new QCheckBox(tr("Lift Z on White Gaps"), grpOut);
    m_chkHalftoneLiftOnWhite->setChecked(true);
    m_chkHalftoneModulateZ = new QCheckBox(tr("Modulate Z Depth (Sine Wave)"), grpOut);
    m_chkHalftoneModulateZ->setChecked(true);
    m_chkHalftoneStepdown = new QCheckBox(tr("Respect Tool Stepdown"), grpOut);
    m_chkHalftoneStepdown->setChecked(true);
    outLay->addWidget(m_chkHalftoneBidirectional);
    outLay->addWidget(m_chkHalftoneLiftOnWhite);
    outLay->addWidget(m_chkHalftoneModulateZ);
    outLay->addWidget(m_chkHalftoneStepdown);

    m_lblHalftoneEstimate = new QLabel(tr("Estimated: —"), grpOut);
    m_lblHalftoneEstimate->setObjectName(QStringLiteral("PanelInfoBox"));
    m_lblHalftoneEstimate->setWordWrap(true);
    outLay->addWidget(m_lblHalftoneEstimate);

    auto* actRow = new QHBoxLayout();
    actRow->setSpacing(6);
    m_btnHalftonePreview = new QPushButton(tr("Preview"), grpOut);
    m_btnHalftonePreview->setCheckable(true);
    m_btnHalftoneExecute = new QPushButton(tr("Calculate Toolpath"), grpOut);
    m_btnHalftoneExecute->setObjectName(QStringLiteral("BtnPrimaryAction"));
    actRow->addWidget(m_btnHalftonePreview, 1);
    actRow->addWidget(m_btnHalftoneExecute, 2);
    outLay->addLayout(actRow);
    layout->addWidget(grpOut);
    layout->addStretch();

    // Signal wiring
    connect(m_comboHalftoneSource, qOverload<int>(&QComboBox::currentIndexChanged), this, [emitParamChange](int) {
        emitParamChange();
    });
    connect(m_comboHalftoneTool, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, emitParamChange](int) {
        if (!m_isUpdatingHalftoneUi) {
            syncHalftoneToolFeedsFromSelection();
        }
        emitParamChange();
    });
    for (QCheckBox* chk : {m_chkHalftoneClipMask, m_chkHalftoneInvert, m_chkHalftoneAreaWeighted,
                           m_chkHalftonePreSmooth, m_chkHalftoneBidirectional, m_chkHalftoneLiftOnWhite,
                           m_chkHalftoneModulateZ, m_chkHalftoneStepdown}) {
        connect(chk, &QCheckBox::toggled, this, [emitParamChange](bool) { emitParamChange(); });
    }
    connect(m_btnHalftoneOutVectors, &QPushButton::clicked, this, [this, emitParamChange]() {
        m_isUpdatingHalftoneUi = true;
        m_btnHalftoneOutVectors->setChecked(true);
        m_btnHalftoneOutToolpath->setChecked(false);
        m_isUpdatingHalftoneUi = false;
        emitParamChange();
    });
    connect(m_btnHalftoneOutToolpath, &QPushButton::clicked, this, [this, emitParamChange]() {
        m_isUpdatingHalftoneUi = true;
        m_btnHalftoneOutVectors->setChecked(false);
        m_btnHalftoneOutToolpath->setChecked(true);
        m_isUpdatingHalftoneUi = false;
        emitParamChange();
    });
    connect(m_btnHalftonePreview, &QPushButton::toggled, this, [this](bool checked) {
        if (m_isUpdatingHalftoneUi) return;
        emit halftonePreviewRequested(halftoneConfig(), checked);
    });
    connect(m_btnHalftoneExecute, &QPushButton::clicked, this, [this]() {
        if (!m_halftoneHasValidSource) return;
        emit halftoneExecuteRequested(halftoneConfig());
    });

    updateHalftoneEnablement();
    return panel;
}

void ToolSettingsDock::updateHalftoneEnablement() {
    const bool hasSrc = m_halftoneHasValidSource;
    const bool hasMask = (m_halftoneMaskCount > 0);
    const bool clipOn = hasSrc && hasMask && m_chkHalftoneClipMask && m_chkHalftoneClipMask->isChecked();
    const bool isDots = (m_halftonePatternIndex == 0 || m_halftonePatternIndex == 1);
    const bool isSine = (m_halftonePatternIndex == 3);
    const bool isToolpath = m_btnHalftoneOutToolpath && m_btnHalftoneOutToolpath->isChecked();
    const bool hasTool = !m_halftoneTools.empty();

    if (m_comboHalftoneSource) m_comboHalftoneSource->setEnabled(hasSrc);
    if (m_chkHalftoneClipMask) m_chkHalftoneClipMask->setEnabled(hasSrc && hasMask);
    if (m_spinHalftoneClipMargin) m_spinHalftoneClipMargin->setEnabled(clipOn);

    for (int i = 0; i < 4; ++i) {
        if (m_btnHalftonePattern[i]) m_btnHalftonePattern[i]->setEnabled(hasSrc);
    }
    if (m_spinHalftoneAngle) m_spinHalftoneAngle->setEnabled(hasSrc);
    if (m_spinHalftonePitch) m_spinHalftonePitch->setEnabled(hasSrc);
    if (m_spinHalftoneSampleStep) m_spinHalftoneSampleStep->setEnabled(hasSrc && !isDots);
    if (m_spinHalftoneWavePeriod) m_spinHalftoneWavePeriod->setEnabled(hasSrc && isSine);

    if (m_spinHalftoneMinSize) m_spinHalftoneMinSize->setEnabled(hasSrc);
    if (m_spinHalftoneMaxSize) m_spinHalftoneMaxSize->setEnabled(hasSrc);
    if (m_spinHalftoneSkipBelow) m_spinHalftoneSkipBelow->setEnabled(hasSrc);
    if (m_sliderHalftoneGamma) m_sliderHalftoneGamma->setEnabled(hasSrc);
    if (m_spinHalftoneGamma) m_spinHalftoneGamma->setEnabled(hasSrc);
    if (m_chkHalftoneInvert) m_chkHalftoneInvert->setEnabled(hasSrc);
    if (m_chkHalftoneAreaWeighted) m_chkHalftoneAreaWeighted->setEnabled(hasSrc && isDots);
    if (m_chkHalftonePreSmooth) m_chkHalftonePreSmooth->setEnabled(hasSrc);

    if (m_btnHalftoneOutVectors) m_btnHalftoneOutVectors->setEnabled(hasSrc);
    if (m_btnHalftoneOutToolpath) m_btnHalftoneOutToolpath->setEnabled(hasSrc);

    if (m_editHalftoneName) m_editHalftoneName->setEnabled(hasSrc && isToolpath);
    if (m_comboHalftoneTool) m_comboHalftoneTool->setEnabled(hasSrc && isToolpath && hasTool);
    if (m_spinHalftoneMaxDepth) m_spinHalftoneMaxDepth->setEnabled(hasSrc && isToolpath);
    if (m_spinHalftoneSafeZ) m_spinHalftoneSafeZ->setEnabled(hasSrc && isToolpath);
    if (m_spinHalftoneStepdown) {
        const bool useStep = m_chkHalftoneStepdown && m_chkHalftoneStepdown->isChecked();
        m_spinHalftoneStepdown->setEnabled(hasSrc && isToolpath && useStep);
    }
    if (m_spinHalftoneFeedRate) m_spinHalftoneFeedRate->setEnabled(hasSrc && isToolpath);
    if (m_spinHalftonePlungeRate) m_spinHalftonePlungeRate->setEnabled(hasSrc && isToolpath);
    if (m_spinHalftoneSpindleRpm) m_spinHalftoneSpindleRpm->setEnabled(hasSrc && isToolpath);
    if (m_chkHalftoneBidirectional) m_chkHalftoneBidirectional->setEnabled(hasSrc && isToolpath);
    if (m_chkHalftoneLiftOnWhite) m_chkHalftoneLiftOnWhite->setEnabled(hasSrc && isToolpath && !isDots);
    if (m_chkHalftoneModulateZ) m_chkHalftoneModulateZ->setEnabled(hasSrc && isToolpath && isSine);
    if (m_chkHalftoneStepdown) m_chkHalftoneStepdown->setEnabled(hasSrc && isToolpath);

    if (m_btnHalftonePreview) m_btnHalftonePreview->setEnabled(hasSrc);
    if (m_btnHalftoneExecute) {
        m_btnHalftoneExecute->setText(isToolpath
            ? tr("Calculate Toolpath")
            : tr("Create Vectors"));
        m_btnHalftoneExecute->setEnabled(hasSrc && (!isToolpath || hasTool));
        m_btnHalftoneExecute->setToolTip((isToolpath && !hasTool)
            ? tr("Add a V-Bit or Engraving tool in the Tool Database first")
            : QString());
    }
}

void ToolSettingsDock::setHalftoneContext(const QString& sourceSummary, bool hasValidSource, size_t closedMaskVectorCount) {
    m_isUpdatingHalftoneUi = true;
    m_halftoneHasValidSource = hasValidSource;
    m_halftoneMaskCount = closedMaskVectorCount;
    if (m_lblHalftoneSourceInfo) {
        m_lblHalftoneSourceInfo->setText(sourceSummary.isEmpty()
            ? tr("No active bitmap layer")
            : sourceSummary);
    }
    if (m_chkHalftoneClipMask && closedMaskVectorCount == 0 && m_chkHalftoneClipMask->isChecked()) {
        m_chkHalftoneClipMask->setChecked(false);
    }
    m_isUpdatingHalftoneUi = false;
    updateHalftoneEnablement();
}

void ToolSettingsDock::syncHalftoneToolFeedsFromSelection() {
    const int tid = (m_comboHalftoneTool && m_comboHalftoneTool->currentIndex() >= 0)
        ? m_comboHalftoneTool->currentData().toInt()
        : -1;
    db::ToolDefinition src;
    bool found = false;
    for (const auto& t : m_halftoneTools) {
        if (t.id == tid) {
            src = t;
            found = true;
            break;
        }
    }
    if (!found && !m_halftoneTools.empty()) {
        src = m_halftoneTools.front();
        found = true;
    }
    if (!found) return;

    const bool prevGuard = m_isUpdatingHalftoneUi;
    m_isUpdatingHalftoneUi = true;
    if (m_spinHalftoneStepdown) {
        writeDistanceMm(m_spinHalftoneStepdown, src.stepdown > 1e-4 ? src.stepdown : 1.5);
    }
    if (m_spinHalftoneFeedRate) {
        writeDistanceMm(m_spinHalftoneFeedRate, src.feedRate > 1e-3 ? src.feedRate : 1800.0);
    }
    if (m_spinHalftonePlungeRate) {
        writeDistanceMm(m_spinHalftonePlungeRate, src.plungeRate > 1e-3 ? src.plungeRate : 500.0);
    }
    if (m_spinHalftoneSpindleRpm) {
        m_spinHalftoneSpindleRpm->setValue(src.spindleSpeed > 0 ? src.spindleSpeed : 18000);
    }
    m_isUpdatingHalftoneUi = prevGuard;
}

void ToolSettingsDock::setHalftoneTools(const std::vector<db::ToolDefinition>& tools, int selectToolId) {
    const bool hadTools = !m_halftoneTools.empty();
    int oldToolId = -1;
    if (m_comboHalftoneTool && m_comboHalftoneTool->currentIndex() >= 0) {
        oldToolId = m_comboHalftoneTool->currentData().toInt();
    }

    m_isUpdatingHalftoneUi = true;
    int targetToolId = selectToolId;
    if (targetToolId < 0) {
        targetToolId = oldToolId;
    }
    m_halftoneTools = tools;
    int selectedToolId = -1;
    if (m_comboHalftoneTool) {
        m_comboHalftoneTool->clear();
        int idxToSelect = 0;
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
        for (size_t i = 0; i < tools.size(); ++i) {
            const auto& t = tools[i];
            const QString label = tr("%1 (%2° | Tip %3%4)")
                .arg(QString::fromStdString(t.name))
                .arg(t.vAngle, 0, 'f', 0)
                .arg(core::AppSettings::mmToUnit(t.effectiveTipDiameter(), m_displayUnit), 0, 'f', dec)
                .arg(sfx);
            m_comboHalftoneTool->addItem(label, t.id);
            if (t.id == targetToolId) idxToSelect = static_cast<int>(i);
        }
        if (m_comboHalftoneTool->count() > 0) {
            m_comboHalftoneTool->setCurrentIndex(idxToSelect);
            selectedToolId = m_comboHalftoneTool->currentData().toInt();
        }
    }
    m_isUpdatingHalftoneUi = false;
    if (!hadTools || selectToolId >= 0 || selectedToolId != oldToolId) {
        syncHalftoneToolFeedsFromSelection();
    }
    updateHalftoneEnablement();
}

void ToolSettingsDock::setHalftoneOutputMode(geometry::HalftoneOutput output) {
    m_isUpdatingHalftoneUi = true;
    const bool isTp = (output == geometry::HalftoneOutput::VBitToolpath);
    if (m_btnHalftoneOutVectors) m_btnHalftoneOutVectors->setChecked(!isTp);
    if (m_btnHalftoneOutToolpath) m_btnHalftoneOutToolpath->setChecked(isTp);
    m_isUpdatingHalftoneUi = false;
    updateHalftoneEnablement();
}

void ToolSettingsDock::setHalftonePreviewActive(bool active) {
    if (!m_btnHalftonePreview) return;
    const QSignalBlocker b(m_btnHalftonePreview);
    m_btnHalftonePreview->setChecked(active);
}

void ToolSettingsDock::setHalftoneEstimate(const geometry::HalftoneEstimate& estimate) {
    m_lastHalftoneEstimate = estimate;
    if (!m_lblHalftoneEstimate) return;
    if (!estimate.valid) {
        m_lblHalftoneEstimate->setText(tr("Estimated: —"));
        return;
    }
    const bool isDots = (m_halftonePatternIndex == 0 || m_halftonePatternIndex == 1);
    const QString unitWord = isDots ? tr("dots") : tr("spans");
    const auto unit = core::AppSettings::instance().data().displayUnit;
    const int dec = core::AppSettings::decimalsForUnit(unit);
    const QString sfx = core::AppSettings::suffixForUnit(unit);
    QString text = tr("Estimated: %1 %2 · Max Cut Z: %3%4")
        .arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(static_cast<qulonglong>(estimate.elementCount)))
        .arg(unitWord)
        .arg(core::AppSettings::mmToUnit(estimate.deepestCutZ, unit), 0, 'f', dec)
        .arg(sfx);
    if (estimate.exceedsToolDiameter) {
        text += tr("\nWarning: Max Size exceeds selected tool diameter.");
    }
    m_lblHalftoneEstimate->setText(text);
}

void ToolSettingsDock::loadFromHalftoneToolpath(const cam::Toolpath& tp) {
    geometry::HalftoneParams p;
    if (!tp.extraParamsJson.empty()) {
        try {
            const auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("halftone") && j["halftone"].is_object()) {
                p = cam::CamEngine::halftoneParamsFromJson(j["halftone"]);
            }
        } catch (...) {
        }
    }

    m_isUpdatingHalftoneUi = true;
    m_halftonePatternIndex = std::clamp(static_cast<int>(p.pattern), 0, 3);
    for (int i = 0; i < 4; ++i) {
        if (m_btnHalftonePattern[i]) m_btnHalftonePattern[i]->setChecked(i == m_halftonePatternIndex);
    }
    if (m_comboHalftoneSource) m_comboHalftoneSource->setCurrentIndex(std::clamp(p.bitmapSourceMode, 0, 1));
    if (m_chkHalftoneClipMask) m_chkHalftoneClipMask->setChecked(p.clipToSelectedVectors && m_halftoneMaskCount > 0);
    if (m_spinHalftoneClipMargin) writeDistanceMm(m_spinHalftoneClipMargin, p.clipMarginMm);
    if (m_spinHalftoneAngle) m_spinHalftoneAngle->setValue(p.patternAngleDeg);
    if (m_spinHalftonePitch) writeDistanceMm(m_spinHalftonePitch, p.pitchMm);
    if (m_spinHalftoneSampleStep) writeDistanceMm(m_spinHalftoneSampleStep, p.sampleStepMm);
    if (m_spinHalftoneWavePeriod) writeDistanceMm(m_spinHalftoneWavePeriod, p.wavePeriodMm);
    if (m_spinHalftoneMinSize) writeDistanceMm(m_spinHalftoneMinSize, p.minSizeMm);
    if (m_spinHalftoneMaxSize) writeDistanceMm(m_spinHalftoneMaxSize, p.maxSizeMm);
    if (m_spinHalftoneSkipBelow) writeDistanceMm(m_spinHalftoneSkipBelow, p.skipBelowMm);
    if (m_spinHalftoneGamma) m_spinHalftoneGamma->setValue(p.gamma);
    if (m_sliderHalftoneGamma) m_sliderHalftoneGamma->setValue(static_cast<int>(std::lround(p.gamma * 100.0)));
    if (m_chkHalftoneInvert) m_chkHalftoneInvert->setChecked(p.invertTone);
    if (m_chkHalftoneAreaWeighted) m_chkHalftoneAreaWeighted->setChecked(p.areaWeighted);
    if (m_chkHalftonePreSmooth) m_chkHalftonePreSmooth->setChecked(p.preSmooth);
    if (m_btnHalftoneOutVectors) m_btnHalftoneOutVectors->setChecked(false);
    if (m_btnHalftoneOutToolpath) m_btnHalftoneOutToolpath->setChecked(true);
    if (m_editHalftoneName) m_editHalftoneName->setText(QString::fromStdString(tp.name));
    if (m_spinHalftoneMaxDepth) writeDistanceMm(m_spinHalftoneMaxDepth, p.maxCutDepthMm);
    if (m_spinHalftoneSafeZ) writeDistanceMm(m_spinHalftoneSafeZ, tp.safeZ > 0.0 ? tp.safeZ : p.safeZ);
    if (m_chkHalftoneBidirectional) m_chkHalftoneBidirectional->setChecked(p.bidirectional);
    if (m_chkHalftoneLiftOnWhite) m_chkHalftoneLiftOnWhite->setChecked(p.liftOnWhite);
    if (m_chkHalftoneModulateZ) m_chkHalftoneModulateZ->setChecked(p.modulateZDepth);
    if (m_chkHalftoneStepdown) m_chkHalftoneStepdown->setChecked(p.respectToolStepdown);
    m_isUpdatingHalftoneUi = false;

    if (tp.tool.id > 0) {
        setHalftoneTools(m_halftoneTools, tp.tool.id);
    }

    m_isUpdatingHalftoneUi = true;
    const double tpStepdown = (tp.stepdown > 1e-4) ? tp.stepdown : tp.tool.stepdown;
    const double tpFeedRate = (tp.feedRate > 1e-3) ? tp.feedRate : tp.tool.feedRate;
    const double tpPlungeRate = (tp.plungeRate > 1e-3) ? tp.plungeRate : tp.tool.plungeRate;
    const int tpRpm = (tp.spindleSpeed > 0) ? tp.spindleSpeed : tp.tool.spindleSpeed;
    if (m_spinHalftoneStepdown && tpStepdown > 1e-4) writeDistanceMm(m_spinHalftoneStepdown, tpStepdown);
    if (m_spinHalftoneFeedRate && tpFeedRate > 1e-3) writeDistanceMm(m_spinHalftoneFeedRate, tpFeedRate);
    if (m_spinHalftonePlungeRate && tpPlungeRate > 1e-3) writeDistanceMm(m_spinHalftonePlungeRate, tpPlungeRate);
    if (m_spinHalftoneSpindleRpm && tpRpm > 0) m_spinHalftoneSpindleRpm->setValue(tpRpm);
    m_isUpdatingHalftoneUi = false;
    updateHalftoneEnablement();
}

HalftoneConfig ToolSettingsDock::halftoneConfig() const {
    HalftoneConfig cfg;
    cfg.params.bitmapSourceMode = m_comboHalftoneSource ? m_comboHalftoneSource->currentIndex() : 0;
    cfg.params.pattern = static_cast<geometry::HalftonePattern>(std::clamp(m_halftonePatternIndex, 0, 3));
    cfg.params.output = (m_btnHalftoneOutToolpath && m_btnHalftoneOutToolpath->isChecked())
        ? geometry::HalftoneOutput::VBitToolpath
        : geometry::HalftoneOutput::Vectors;
    cfg.params.clipToSelectedVectors = (m_chkHalftoneClipMask && m_chkHalftoneClipMask->isEnabled() && m_chkHalftoneClipMask->isChecked());
    cfg.params.clipMarginMm = m_spinHalftoneClipMargin ? readDistanceMm(m_spinHalftoneClipMargin) : 0.0;
    cfg.params.patternAngleDeg = m_spinHalftoneAngle ? m_spinHalftoneAngle->value() : 45.0;
    cfg.params.pitchMm = m_spinHalftonePitch ? readDistanceMm(m_spinHalftonePitch) : 3.0;
    cfg.params.sampleStepMm = m_spinHalftoneSampleStep ? readDistanceMm(m_spinHalftoneSampleStep) : 0.30;
    cfg.params.wavePeriodMm = m_spinHalftoneWavePeriod ? readDistanceMm(m_spinHalftoneWavePeriod) : 6.0;
    cfg.params.minSizeMm = m_spinHalftoneMinSize ? readDistanceMm(m_spinHalftoneMinSize) : 0.30;
    cfg.params.maxSizeMm = m_spinHalftoneMaxSize ? readDistanceMm(m_spinHalftoneMaxSize) : 2.80;
    cfg.params.skipBelowMm = m_spinHalftoneSkipBelow ? readDistanceMm(m_spinHalftoneSkipBelow) : 0.20;
    cfg.params.gamma = m_spinHalftoneGamma ? m_spinHalftoneGamma->value() : 1.00;
    cfg.params.invertTone = (m_chkHalftoneInvert && m_chkHalftoneInvert->isChecked());
    cfg.params.areaWeighted = (m_chkHalftoneAreaWeighted && m_chkHalftoneAreaWeighted->isChecked());
    cfg.params.preSmooth = (m_chkHalftonePreSmooth && m_chkHalftonePreSmooth->isChecked());
    cfg.params.maxCutDepthMm = m_spinHalftoneMaxDepth ? readDistanceMm(m_spinHalftoneMaxDepth) : 3.0;
    cfg.params.safeZ = m_spinHalftoneSafeZ ? readDistanceMm(m_spinHalftoneSafeZ) : 5.0;
    cfg.params.bidirectional = (m_chkHalftoneBidirectional && m_chkHalftoneBidirectional->isChecked());
    cfg.params.liftOnWhite = (m_chkHalftoneLiftOnWhite && m_chkHalftoneLiftOnWhite->isChecked());
    cfg.params.modulateZDepth = (m_chkHalftoneModulateZ && m_chkHalftoneModulateZ->isChecked());
    cfg.params.respectToolStepdown = (m_chkHalftoneStepdown && m_chkHalftoneStepdown->isChecked());
    cfg.toolId = (m_comboHalftoneTool && m_comboHalftoneTool->currentIndex() >= 0)
        ? m_comboHalftoneTool->currentData().toInt()
        : 0;
    cfg.toolpathName = m_editHalftoneName ? m_editHalftoneName->text().trimmed() : tr("CNC Halftone 1");
    if (cfg.toolpathName.isEmpty()) cfg.toolpathName = tr("CNC Halftone 1");
    cfg.stepdown = m_spinHalftoneStepdown ? readDistanceMm(m_spinHalftoneStepdown) : 1.5;
    cfg.feedRate = m_spinHalftoneFeedRate ? readDistanceMm(m_spinHalftoneFeedRate) : 1800.0;
    cfg.plungeRate = m_spinHalftonePlungeRate ? readDistanceMm(m_spinHalftonePlungeRate) : 500.0;
    cfg.spindleSpeed = m_spinHalftoneSpindleRpm ? m_spinHalftoneSpindleRpm->value() : 18000;
    return cfg;
}

db::ToolDefinition ToolSettingsDock::selectedHalftoneTool() const {
    const int tid = (m_comboHalftoneTool && m_comboHalftoneTool->currentIndex() >= 0)
        ? m_comboHalftoneTool->currentData().toInt()
        : -1;
    db::ToolDefinition chosen;
    bool found = false;
    for (const auto& t : m_halftoneTools) {
        if (t.id == tid) {
            chosen = t;
            found = true;
            break;
        }
    }
    if (!found) {
        if (!m_halftoneTools.empty()) {
            chosen = m_halftoneTools.front();
        } else {
            chosen.type = db::ToolType::VBit;
            chosen.diameter = 12.7;
            chosen.vAngle = 60.0;
        }
    }
    if (m_spinHalftoneStepdown && m_spinHalftoneStepdown->value() > 1e-4) {
        chosen.stepdown = m_spinHalftoneStepdown->value();
    }
    if (m_spinHalftoneFeedRate && m_spinHalftoneFeedRate->value() > 1e-3) {
        chosen.feedRate = m_spinHalftoneFeedRate->value();
    }
    if (m_spinHalftonePlungeRate && m_spinHalftonePlungeRate->value() > 1e-3) {
        chosen.plungeRate = m_spinHalftonePlungeRate->value();
    }
    if (m_spinHalftoneSpindleRpm && m_spinHalftoneSpindleRpm->value() > 0) {
        chosen.spindleSpeed = m_spinHalftoneSpindleRpm->value();
    }
    return chosen;
}

void ToolSettingsDock::loadTextEntity(int groupId, const QString& text, const QString& fontFamily, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm) {
    m_editingTextGroupId = groupId;
    if (m_editTextInput) {
        m_editTextInput->blockSignals(true);
        m_editTextInput->setText(text);
        m_editTextInput->blockSignals(false);
    }
    if (m_comboFontType) {
        m_comboFontType->blockSignals(true);
        m_comboFontType->setCurrentIndex(fontType);
        m_comboFontType->blockSignals(false);
    }
    if (m_comboFontFamily) {
        m_comboFontFamily->blockSignals(true);
        m_comboFontFamily->setCurrentFont(QFont(fontFamily));
        m_comboFontFamily->blockSignals(false);
    }
    const bool isTTF = (fontType == 0);
    if (m_comboFontFamily) m_comboFontFamily->setEnabled(isTTF);
    if (m_checkTextBold) {
        m_checkTextBold->setEnabled(isTTF);
        m_checkTextBold->blockSignals(true);
        m_checkTextBold->setChecked(bold);
        m_checkTextBold->blockSignals(false);
    }
    if (m_checkTextItalic) {
        m_checkTextItalic->setEnabled(isTTF);
        m_checkTextItalic->blockSignals(true);
        m_checkTextItalic->setChecked(italic);
        m_checkTextItalic->blockSignals(false);
    }
    if (m_spinTextHeight) {
        m_spinTextHeight->blockSignals(true);
        writeDistanceMm(m_spinTextHeight, heightMm);
        m_spinTextHeight->blockSignals(false);
    }
    if (m_spinTextTracking) {
        m_spinTextTracking->blockSignals(true);
        writeDistanceMm(m_spinTextTracking, trackingMm);
        m_spinTextTracking->blockSignals(false);
    }
    if (m_spinTextX) {
        m_spinTextX->blockSignals(true);
        writeDistanceMm(m_spinTextX, cx);
        m_spinTextX->blockSignals(false);
    }
    if (m_spinTextY) {
        m_spinTextY->blockSignals(true);
        writeDistanceMm(m_spinTextY, cy);
        m_spinTextY->blockSignals(false);
    }
    if (m_btnCreateText) {
        m_btnCreateText->setText(tr("Update Text (Group %1)").arg(groupId));
        m_btnCreateText->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px; background-color: #2e7d32; color: #ffffff;"));
    }
    if (m_btnNewText) {
        m_btnNewText->setVisible(true);
    }
    emitTextPreview();
}

void ToolSettingsDock::setTextOrigin(double cx, double cy) {
    if (m_spinTextX) {
        m_spinTextX->blockSignals(true);
        writeDistanceMm(m_spinTextX, cx);
        m_spinTextX->blockSignals(false);
    }
    if (m_spinTextY) {
        m_spinTextY->blockSignals(true);
        writeDistanceMm(m_spinTextY, cy);
        m_spinTextY->blockSignals(false);
    }
    emitTextPreview();
}

void ToolSettingsDock::cancelTextEdit() {
    m_editingTextGroupId = 0;
    if (m_btnCreateText) {
        m_btnCreateText->setText(tr("Create Text Vectors"));
        m_btnCreateText->setStyleSheet(QStringLiteral("font-weight: bold; padding: 6px;"));
    }
    if (m_btnNewText) {
        m_btnNewText->setVisible(false);
    }
    emitTextPreview();
}

void ToolSettingsDock::focusTextInput() {
    if (m_editTextInput) {
        m_editTextInput->setFocus();
        m_editTextInput->selectAll();
    }
}

void ToolSettingsDock::emitTextPreview() {
    if (!m_editTextInput) return;
    emit textPreviewChanged(
        m_editTextInput->text(),
        m_comboFontFamily ? m_comboFontFamily->currentFont().family() : QStringLiteral("Arial"),
        m_spinTextHeight ? readDistanceMm(m_spinTextHeight) : 20.0,
        m_checkTextBold ? m_checkTextBold->isChecked() : false,
        m_checkTextItalic ? m_checkTextItalic->isChecked() : false,
        m_spinTextX ? readDistanceMm(m_spinTextX) : 0.0,
        m_spinTextY ? readDistanceMm(m_spinTextY) : 0.0,
        m_comboFontType ? m_comboFontType->currentIndex() : 0,
        m_spinTextTracking ? readDistanceMm(m_spinTextTracking) : 0.0,
        true
    );
}

void ToolSettingsDock::updateSingleLineDraft(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY) {
    if (!m_spinLineStartX || !m_spinLineStartY || !m_spinLineLength || !m_spinLineAngle || !m_spinLineEndX || !m_spinLineEndY) return;
    const QSignalBlocker b0(m_spinLineStartX);
    const QSignalBlocker b1(m_spinLineStartY);
    const QSignalBlocker b2(m_spinLineLength);
    const QSignalBlocker b3(m_spinLineAngle);
    const QSignalBlocker b4(m_spinLineEndX);
    const QSignalBlocker b5(m_spinLineEndY);

    writeDistanceMm(m_spinLineStartX, startX);
    writeDistanceMm(m_spinLineStartY, startY);
    writeDistanceMm(m_spinLineLength, lengthMm);
    m_spinLineAngle->setValue(angleDeg);
    writeDistanceMm(m_spinLineEndX, endX);
    writeDistanceMm(m_spinLineEndY, endY);
}

void ToolSettingsDock::updateRectangleDraft(double width, double height, double cornerRadius, double cx, double cy) {
    if (!m_spinRectW || !m_spinRectH || !m_spinRectRadius || !m_spinRectX || !m_spinRectY) return;
    const QSignalBlocker bW(m_spinRectW);
    const QSignalBlocker bH(m_spinRectH);
    const QSignalBlocker bR(m_spinRectRadius);
    const QSignalBlocker bX(m_spinRectX);
    const QSignalBlocker bY(m_spinRectY);

    writeDistanceMm(m_spinRectW, width);
    writeDistanceMm(m_spinRectH, height);
    writeDistanceMm(m_spinRectRadius, cornerRadius);
    writeDistanceMm(m_spinRectX, cx);
    writeDistanceMm(m_spinRectY, cy);
}

void ToolSettingsDock::updateCircleDraft(double radius, double cx, double cy) {
    if (!m_spinCircleR || !m_spinCircleD || !m_spinCircleX || !m_spinCircleY) return;
    const QSignalBlocker bR(m_spinCircleR);
    const QSignalBlocker bD(m_spinCircleD);
    const QSignalBlocker bX(m_spinCircleX);
    const QSignalBlocker bY(m_spinCircleY);

    writeDistanceMm(m_spinCircleR, radius);
    writeDistanceMm(m_spinCircleD, radius * 2.0);
    writeDistanceMm(m_spinCircleX, cx);
    writeDistanceMm(m_spinCircleY, cy);
}

void ToolSettingsDock::updateEllipseDraft(double rx, double ry, double cx, double cy, double angleDeg) {
    if (!m_spinEllipseRx || !m_spinEllipseRy || !m_spinEllipseX || !m_spinEllipseY || !m_spinEllipseAngle) return;
    const QSignalBlocker bRx(m_spinEllipseRx);
    const QSignalBlocker bRy(m_spinEllipseRy);
    const QSignalBlocker bX(m_spinEllipseX);
    const QSignalBlocker bY(m_spinEllipseY);
    const QSignalBlocker bA(m_spinEllipseAngle);

    writeDistanceMm(m_spinEllipseRx, rx);
    writeDistanceMm(m_spinEllipseRy, ry);
    writeDistanceMm(m_spinEllipseX, cx);
    writeDistanceMm(m_spinEllipseY, cy);
    m_spinEllipseAngle->setValue(angleDeg);
}

void ToolSettingsDock::updatePolygonDraft(size_t sides, double radius, double cx, double cy, double angleDeg) {
    if (!m_spinPolygonSides || !m_spinPolygonRadius || !m_spinPolygonCx || !m_spinPolygonCy || !m_spinPolygonAngle) return;
    const QSignalBlocker bS(m_spinPolygonSides);
    const QSignalBlocker bR(m_spinPolygonRadius);
    const QSignalBlocker bX(m_spinPolygonCx);
    const QSignalBlocker bY(m_spinPolygonCy);
    const QSignalBlocker bA(m_spinPolygonAngle);

    m_spinPolygonSides->setValue(static_cast<int>(sides));
    writeDistanceMm(m_spinPolygonRadius, radius);
    writeDistanceMm(m_spinPolygonCx, cx);
    writeDistanceMm(m_spinPolygonCy, cy);
    m_spinPolygonAngle->setValue(angleDeg);
}

void ToolSettingsDock::updateStarDraft(size_t points, double rOuter, double rInner, double cx, double cy, double angleDeg) {
    if (!m_spinStarPoints || !m_spinStarOuterR || !m_spinStarInnerR || !m_spinStarCx || !m_spinStarCy || !m_spinStarAngle) return;
    const QSignalBlocker bP(m_spinStarPoints);
    const QSignalBlocker bRo(m_spinStarOuterR);
    const QSignalBlocker bRi(m_spinStarInnerR);
    const QSignalBlocker bX(m_spinStarCx);
    const QSignalBlocker bY(m_spinStarCy);
    const QSignalBlocker bA(m_spinStarAngle);

    m_spinStarPoints->setValue(static_cast<int>(points));
    writeDistanceMm(m_spinStarOuterR, rOuter);
    writeDistanceMm(m_spinStarInnerR, rInner);
    writeDistanceMm(m_spinStarCx, cx);
    writeDistanceMm(m_spinStarCy, cy);
    m_spinStarAngle->setValue(angleDeg);
}

void ToolSettingsDock::updateArcDraft(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy) {
    if (!m_spinArcRadius || !m_spinArcStartAngle || !m_spinArcEndAngle || !m_spinArcCx || !m_spinArcCy) return;
    const QSignalBlocker bR(m_spinArcRadius);
    const QSignalBlocker bS(m_spinArcStartAngle);
    const QSignalBlocker bE(m_spinArcEndAngle);
    const QSignalBlocker bX(m_spinArcCx);
    const QSignalBlocker bY(m_spinArcCy);

    writeDistanceMm(m_spinArcRadius, radius);
    m_spinArcStartAngle->setValue(startAngleDeg);
    m_spinArcEndAngle->setValue(endAngleDeg);
    writeDistanceMm(m_spinArcCx, cx);
    writeDistanceMm(m_spinArcCy, cy);
}

void ToolSettingsDock::applyModernPanelTheme(QWidget* panelRoot, bool isLight) {
    if (!panelRoot) return;
    const QString bgInput  = isLight ? QStringLiteral("#FFFFFF") : QStringLiteral("#101013");
    const QString bgBtn    = isLight ? QStringLiteral("#F1F2F4") : QStringLiteral("#222226");
    const QString bgHover  = isLight ? QStringLiteral("#EEEEEE") : QStringLiteral("#2A2A2E");
    const QString bgDis    = isLight ? QStringLiteral("#F1F5F9") : QStringLiteral("#141416");
    const QString border   = isLight ? QStringLiteral("#CBD5E1") : QStringLiteral("#38383C");
    const QString brdSub   = isLight ? QStringLiteral("#E2E8F0") : QStringLiteral("#27272A");
    const QString txtMain  = isLight ? QStringLiteral("#18181B") : QStringLiteral("#E4E4E7");
    const QString txtMuted = isLight ? QStringLiteral("#64748B") : QStringLiteral("#A1A1AA");
    const QString txtDis   = isLight ? QStringLiteral("#94A3B8") : QStringLiteral("#52525B");

    panelRoot->setStyleSheet(QStringLiteral(
        "QGroupBox:disabled { color: %9; border-color: %6; }"
        "QGroupBox::title:disabled { color: %9; border-left-color: %9; }"
        "QLabel:disabled, QCheckBox:disabled { color: %9; }"
        "QDoubleSpinBox:disabled, QSpinBox:disabled, QLineEdit:disabled, QComboBox:disabled { background-color: %4; color: %9; border-color: %6; }"
        "QLabel#VectorizeSourceInfo, QLabel#PanelInfoBox { background-color: %1; border: 1px solid %6; border-radius: 4px; padding: 4px 6px; color: %8; font-size: 11px; }"
        "QFrame#SlotCard { background-color: %1; border: 1px solid %6; border-radius: 5px; }"
        "QLabel#SlotStatusPill { border-radius: 3px; padding: 1px 6px; font-size: 10px; font-weight: 600; }"
        "QLabel#SlotStatusPill[statusState=\"ok\"] { background-color: %10; color: %11; }"
        "QLabel#SlotStatusPill[statusState=\"missing\"] { background-color: %12; color: %13; }"
        "QLabel#SlotStatusPill[statusState=\"optional\"] { background-color: %2; color: %8; }"
        "QListWidget { background-color: %1; border: 1px solid %5; border-radius: 4px; color: %7; font-size: 11px; }"
        "QListWidget::item { padding: 4px 6px; border-bottom: 1px solid %6; }"
        "QListWidget::item:selected { background-color: rgba(217, 119, 36, 0.22); color: %7; }"
        "QPushButton { background-color: %2; color: %7; border: 1px solid %5; border-radius: 4px; padding: 5px 8px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover:enabled { background-color: %3; border-color: #D97724; }"
        "QPushButton:checked { background-color: rgba(217, 119, 36, 0.16); border-color: #D97724; color: #D97724; }"
        "QPushButton:disabled { background-color: %4; color: %9; border-color: %6; }"
        "QPushButton#BtnPrimaryAction { background-color: #D97724; border-color: #D97724; color: #FFFFFF; }"
        "QPushButton#BtnPrimaryAction:hover:enabled { background-color: #E58430; }"
        "QPushButton#BtnPrimaryAction:disabled { background-color: %4; color: %9; border-color: %6; }"
        "QSlider::groove:horizontal { height: 4px; background: %6; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
        "QSlider::sub-page:horizontal:disabled { background: %9; }"
        "QSlider::handle:horizontal { background: #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
        "QSlider::handle:horizontal:disabled { background: %9; }"
    ).arg(bgInput, bgBtn, bgHover, bgDis, border, brdSub, txtMain, txtMuted, txtDis,
          isLight ? QStringLiteral("rgba(16, 185, 129, 0.14)") : QStringLiteral("rgba(0, 230, 118, 0.16)"),
          isLight ? QStringLiteral("#059669") : QStringLiteral("#34D399"),
          isLight ? QStringLiteral("rgba(220, 38, 38, 0.12)") : QStringLiteral("rgba(239, 68, 68, 0.16)"),
          isLight ? QStringLiteral("#DC2626") : QStringLiteral("#F87171")));
}

void ToolSettingsDock::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (!m_scrollArea) return;
    if (isLight) {
        m_scrollArea->setStyleSheet(QStringLiteral(
            "QScrollArea { background-color: #FFFFFF; border: none; }"
            "QStackedWidget { background-color: #FFFFFF; }"
            "QWidget { background-color: #FFFFFF; color: #18181B; }"
            "QGroupBox {"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 6px;"
            "  margin-top: 6px;"
            "  padding-top: 24px;"
            "  padding-left: 6px;"
            "  padding-right: 6px;"
            "  padding-bottom: 8px;"
            "  background-color: #FAFAFA;"
            "  color: #18181B;"
            "}"
            "QGroupBox::title {"
            "  subcontrol-origin: padding;"
            "  subcontrol-position: top left;"
            "  left: 8px;"
            "  top: 6px;"
            "  background-color: transparent;"
            "  border: none;"
            "  border-left: 3px solid #D97724;"
            "  color: #18181B;"
            "  padding-left: 6px;"
            "}"
            "QDoubleSpinBox, QSpinBox, QLineEdit {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QDoubleSpinBox:focus, QSpinBox:focus, QLineEdit:focus {"
            "  border: 1px solid #D97724;"
            "}"
            "QComboBox {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QComboBox:hover { border-color: #D97724; }"
            "QComboBox QAbstractItemView {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  color: #18181B;"
            "  selection-background-color: #EEEEEE;"
            "  selection-color: #18181B;"
            "}"
            "QToolButton { background-color: transparent; border: none; border-radius: 4px; margin: 1px; padding: 2px; color: #18181B; }"
            "QToolButton:hover { background-color: #EEEEEE; border: none; color: #18181B; }"
            "QToolButton:pressed { background-color: #E0E0E0; border: none; color: #18181B; }"
            "QToolButton:checked { background-color: #EEEEEE; border: none; color: #18181B; }"
            "QToolButton:checked:hover { background-color: #E0E0E0; border: none; color: #18181B; }"
            "QToolButton:disabled { background-color: transparent; opacity: 0.35; border: none; }"
        ));
    } else {
        m_scrollArea->setStyleSheet(QStringLiteral(
            "QScrollArea { background-color: #18181B; border: none; }"
            "QStackedWidget { background-color: #18181B; }"
            "QWidget { background-color: #18181B; color: #E4E4E7; }"
            "QGroupBox {"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "  border: 1px solid #38383C;"
            "  border-radius: 6px;"
            "  margin-top: 6px;"
            "  padding-top: 24px;"
            "  padding-left: 6px;"
            "  padding-right: 6px;"
            "  padding-bottom: 8px;"
            "  background-color: #18181B;"
            "  color: #E4E4E7;"
            "}"
            "QGroupBox::title {"
            "  subcontrol-origin: padding;"
            "  subcontrol-position: top left;"
            "  left: 8px;"
            "  top: 6px;"
            "  background-color: transparent;"
            "  border: none;"
            "  border-left: 3px solid #D97724;"
            "  color: #E4E4E7;"
            "  padding-left: 6px;"
            "}"
            "QDoubleSpinBox, QSpinBox, QLineEdit {"
            "  background-color: #101013;"
            "  border: 1px solid #2E2E33;"
            "  border-radius: 4px;"
            "  color: #F4F4F5;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QDoubleSpinBox:focus, QSpinBox:focus, QLineEdit:focus {"
            "  border: 1px solid #D97724;"
            "}"
            "QComboBox {"
            "  background-color: #101013;"
            "  border: 1px solid #2E2E33;"
            "  border-radius: 4px;"
            "  color: #F4F4F5;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QComboBox:hover { border-color: #38383C; }"
            "QComboBox QAbstractItemView {"
            "  background-color: #18181B;"
            "  border: 1px solid #38383C;"
            "  color: #F4F4F5;"
            "  selection-background-color: #38383E;"
            "  selection-color: #FFFFFF;"
            "}"
            "QToolButton { background-color: transparent; border: none; border-radius: 4px; margin: 1px; padding: 2px; color: #E4E4E7; }"
            "QToolButton:hover { background-color: rgba(255, 255, 255, 0.10); border: none; }"
            "QToolButton:pressed { background-color: #2F2F34; border: none; }"
            "QToolButton:checked { background-color: #38383E; border: none; }"
            "QToolButton:checked:hover { background-color: #424248; border: none; }"
            "QToolButton:disabled { background-color: transparent; opacity: 0.35; border: none; }"
        ));
    }

    const auto buttons = findChildren<QAbstractButton*>();
    for (auto* btn : buttons) {
        const QVariant p = btn->property("iconPath");
        if (p.isValid() && !p.toString().isEmpty()) {
            btn->setIcon(ThemeIcon::get(p.toString(), isLight));
        }
    }

    if (m_lblVertHeader && m_lblHorizHeader) {
        const QString headerStyle = isLight
            ? QStringLiteral("background-color: #E2E8F0; color: #1E293B; font-weight: bold; padding: 4px; border-radius: 3px;")
            : QStringLiteral("background-color: #383838; color: #ffffff; font-weight: bold; padding: 4px; border-radius: 3px;");
        m_lblVertHeader->setStyleSheet(headerStyle);
        m_lblHorizHeader->setStyleSheet(headerStyle);
    }

    updateBlockDirIcons();

    const auto grids = findChildren<ResponsiveToolGrid*>();
    for (auto* g : grids) {
        g->updateTheme(isLight);
    }

    applyModernPanelTheme(m_vecPanelRoot, isLight);
    if (m_vecPanelRoot) {
        updateVecSwatchStyles();
    }
    applyModernPanelTheme(m_relImgPanelRoot, isLight);
    applyModernPanelTheme(m_smoothPanelRoot, isLight);
    applyModernPanelTheme(m_halftonePanelRoot, isLight);
    applyModernPanelTheme(m_shapePanelRoot, isLight);
    applyModernPanelTheme(m_extrudePanelRoot, isLight);
    applyModernPanelTheme(m_twoRailPanelRoot, isLight);
    applyModernPanelTheme(m_spinTurnPanelRoot, isLight);
    applyModernPanelTheme(m_weavePanelRoot, isLight);
    applyModernPanelTheme(m_texturePanelRoot, isLight);
    applyModernPanelTheme(m_offsetReliefPanelRoot, isLight);
    applyModernPanelTheme(m_embossPanelRoot, isLight);
    applyModernPanelTheme(m_scaleReliefPanelRoot, isLight);
    applyModernPanelTheme(m_zeroReliefPanelRoot, isLight);
    applyModernPanelTheme(m_sculptPanelRoot, isLight);
}

} // namespace degmill::ui
