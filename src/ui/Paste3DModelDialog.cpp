// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "Paste3DModelDialog.hpp"
#include "UnitSpinHelper.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QPainter>
#include <QPolygonF>
#include <QSignalBlocker>
#include <cmath>

namespace degmill::ui {

namespace {

class BaseAnchorDiagramWidget : public QWidget {
public:
    explicit BaseAnchorDiagramWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedSize(130, 80);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        // Perspective plane (isometric parallelogram for clean CAD/CAM clarity)
        QPolygonF poly;
        poly << QPointF(35.0, 12.0)
             << QPointF(112.0, 12.0)
             << QPointF(92.0, 68.0)
             << QPointF(15.0, 68.0);

        p.setPen(QPen(QColor(130, 130, 130), 2));
        p.setBrush(QColor(230, 230, 235));
        p.drawPolygon(poly);

        // Subtle 3D thickness edge
        p.setPen(QPen(QColor(80, 80, 80), 2));
        p.drawLine(QPointF(15.0, 68.0), QPointF(92.0, 68.0));
        p.drawLine(QPointF(92.0, 68.0), QPointF(95.0, 72.0));
        p.drawLine(QPointF(15.0, 68.0), QPointF(18.0, 72.0));
        p.drawLine(QPointF(18.0, 72.0), QPointF(95.0, 72.0));
    }
};

QPixmap createTriadPixmap(char axis) {
    QPixmap pix(52, 42);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    const QPointF origin(22.0, 28.0);

    // Z axis (blue, pointing up)
    p.setPen(QPen(QColor(30, 110, 240), 2.5));
    p.drawLine(origin, QPointF(origin.x(), origin.y() - 20.0));
    p.drawLine(QPointF(origin.x() - 3, origin.y() - 17.0), QPointF(origin.x(), origin.y() - 21.0));
    p.drawLine(QPointF(origin.x() + 3, origin.y() - 17.0), QPointF(origin.x(), origin.y() - 21.0));

    // Y axis (green, pointing up-left)
    p.setPen(QPen(QColor(40, 160, 40), 2.5));
    p.drawLine(origin, QPointF(origin.x() - 15.0, origin.y() - 10.0));
    p.drawLine(QPointF(origin.x() - 11.0, origin.y() - 12.0), QPointF(origin.x() - 16.0, origin.y() - 11.0));
    p.drawLine(QPointF(origin.x() - 15.0, origin.y() - 6.0), QPointF(origin.x() - 16.0, origin.y() - 11.0));

    // X axis (red, horizontal to the right at 0 degrees)
    p.setPen(QPen(QColor(220, 40, 40), 2.5));
    p.drawLine(origin, QPointF(origin.x() + 20.0, origin.y()));
    p.drawLine(QPointF(origin.x() + 16.0, origin.y() - 3.5), QPointF(origin.x() + 20.5, origin.y()));
    p.drawLine(QPointF(origin.x() + 16.0, origin.y() + 3.5), QPointF(origin.x() + 20.5, origin.y()));

    // Axis labels
    QFont f = p.font();
    f.setPixelSize(9);
    f.setBold(true);
    p.setFont(f);
    p.setPen(QColor(30, 110, 240));
    p.drawText(QPointF(origin.x() + 3, origin.y() - 18.0), "Z");
    p.setPen(QColor(40, 160, 40));
    p.drawText(QPointF(origin.x() - 20.0, origin.y() - 8.0), "Y");
    p.setPen(QColor(220, 40, 40));
    p.drawText(QPointF(origin.x() + 22.0, origin.y() + 4.0), "X");

    // Rotation indicator curved arrow
    if (axis == 'X') {
        p.setPen(QPen(QColor(200, 30, 30), 2.0));
        QRectF arcRect(origin.x() + 3, origin.y() - 7, 14, 15);
        p.drawArc(arcRect, 30 * 16, 260 * 16);
    } else if (axis == 'Y') {
        p.setPen(QPen(QColor(30, 140, 30), 2.0));
        QRectF arcRect(origin.x() - 15, origin.y() - 12, 15, 13);
        p.drawArc(arcRect, 100 * 16, 260 * 16);
    } else { // Z
        p.setPen(QPen(QColor(30, 90, 220), 2.0));
        QRectF arcRect(origin.x() - 8, origin.y() - 17, 16, 13);
        p.drawArc(arcRect, 0 * 16, 260 * 16);
    }

    return pix;
}

} // namespace

Paste3DModelDialog::Paste3DModelDialog(
    QWidget* parent,
    const core::StockMaterial& stock,
    const relief::Mesh3D& mesh,
    const std::string& modelName
) : QDialog(parent),
    m_stock(stock),
    m_originalMesh(mesh),
    m_modelName(modelName)
{
    setWindowTitle(tr("Paste 3D Model"));
    setModal(false); // Modeless to allow interactive 3D navigation
    setMinimumWidth(460);

    m_origBbox = m_originalMesh.boundingBox();
    if (!m_origBbox.isValid) {
        m_origBbox.minPt = {0.0, 0.0, 0.0};
        m_origBbox.maxPt = {10.0, 10.0, 5.0};
        m_origBbox.isValid = true;
    }

    setAttribute(Qt::WA_DeleteOnClose);
    m_displayUnit = core::AppSettings::instance().data().displayUnit;
    setupUi();
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &Paste3DModelDialog::updateDisplayUnits);
    onCenterInModelClicked();
}

void Paste3DModelDialog::closeEvent(QCloseEvent* event) {
    emit dialogClosed();
    m_originalMesh.clear();
    QDialog::closeEvent(event);
}

void Paste3DModelDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(10, 10, 10, 10);

    // 1. Position Group
    auto* grpPos = new QGroupBox(tr("Position"), this);
    auto* posMainLayout = new QHBoxLayout(grpPos);
    posMainLayout->setSpacing(10);

    // Left: Description and Center button
    auto* leftPosLayout = new QVBoxLayout();
    auto* lblAnchorDesc = new QLabel(tr("Point on model base\nto specify position:"), grpPos);
    lblAnchorDesc->setWordWrap(true);
    leftPosLayout->addWidget(lblAnchorDesc);

    m_btnCenterModel = new QPushButton(tr("Center"), grpPos);
    m_btnCenterModel->setStyleSheet("padding: 4px 12px; font-weight: bold;");
    leftPosLayout->addWidget(m_btnCenterModel);
    leftPosLayout->addStretch();
    posMainLayout->addLayout(leftPosLayout);

    // Middle: Diagram widget with 5 radio buttons
    m_anchorDiagramWidget = new BaseAnchorDiagramWidget(grpPos);
    m_anchorGroup = new QButtonGroup(this);
    for (int i = 0; i < 5; ++i) {
        m_radBaseAnchor[i] = new QRadioButton(m_anchorDiagramWidget);
        m_radBaseAnchor[i]->setStyleSheet("background: transparent;");
        m_anchorGroup->addButton(m_radBaseAnchor[i], i);
    }
    // 0: TL, 1: TR, 2: BL, 3: BR, 4: Center
    m_radBaseAnchor[0]->setGeometry(25, 2, 20, 20);
    m_radBaseAnchor[1]->setGeometry(102, 2, 20, 20);
    m_radBaseAnchor[2]->setGeometry(5, 58, 20, 20);
    m_radBaseAnchor[3]->setGeometry(82, 58, 20, 20);
    m_radBaseAnchor[4]->setGeometry(54, 30, 20, 20);
    m_radBaseAnchor[4]->setChecked(true);
    posMainLayout->addWidget(m_anchorDiagramWidget);

    // Right: Position spinboxes
    auto* rightPosLayout = new QVBoxLayout();
    auto* posCoordsLayout = new QGridLayout();
    posCoordsLayout->addWidget(new QLabel(tr("X:"), grpPos), 0, 0);
    m_spinPosX = new QDoubleSpinBox(grpPos);
    UnitSpinHelper::configure(m_spinPosX, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, m_displayUnit);
    posCoordsLayout->addWidget(m_spinPosX, 0, 1);

    posCoordsLayout->addWidget(new QLabel(tr("Y:"), grpPos), 1, 0);
    m_spinPosY = new QDoubleSpinBox(grpPos);
    UnitSpinHelper::configure(m_spinPosY, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, m_displayUnit);
    posCoordsLayout->addWidget(m_spinPosY, 1, 1);

    posCoordsLayout->addWidget(new QLabel(tr("Z:"), grpPos), 2, 0);
    m_spinPosZ = new QDoubleSpinBox(grpPos);
    UnitSpinHelper::configure(m_spinPosZ, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, m_displayUnit);
    posCoordsLayout->addWidget(m_spinPosZ, 2, 1);
    rightPosLayout->addLayout(posCoordsLayout);
    posMainLayout->addLayout(rightPosLayout);

    // Far-right: Current Size readout
    auto* curSizeLayout = new QVBoxLayout();
    auto* lblCurSizeTitle = new QLabel(tr("Current Size"), grpPos);
    lblCurSizeTitle->setStyleSheet("font-weight: bold;");
    curSizeLayout->addWidget(lblCurSizeTitle);
    m_lblCurrentSizeX = new QLabel(grpPos);
    m_lblCurrentSizeY = new QLabel(grpPos);
    m_lblCurrentSizeZ = new QLabel(grpPos);
    curSizeLayout->addWidget(m_lblCurrentSizeX);
    curSizeLayout->addWidget(m_lblCurrentSizeY);
    curSizeLayout->addWidget(m_lblCurrentSizeZ);
    curSizeLayout->addStretch();
    posMainLayout->addLayout(curSizeLayout);

    mainLayout->addWidget(grpPos);

    // 2. Rotation & Mirror Group
    auto* grpRot = new QGroupBox(tr("Rotate Model About Axis"), this);
    auto* rotMainLayout = new QVBoxLayout(grpRot);
    rotMainLayout->setSpacing(6);

    // Top action bar: Orient Flat button
    auto* hRotTop = new QHBoxLayout();
    m_btnOrientFlat = new QPushButton(tr("Orient Flat (Lay on Bed)"), grpRot);
    m_btnOrientFlat->setStyleSheet("font-weight: bold; padding: 4px 12px; background-color: #37474f; color: white;");
    m_btnOrientFlat->setToolTip(tr("Automatically rotates model so its thinnest dimension lies along Z (relief height)."));
    hRotTop->addWidget(m_btnOrientFlat);
    hRotTop->addStretch();
    rotMainLayout->addLayout(hRotTop);

    auto* rotLayout = new QHBoxLayout();
    rotLayout->setSpacing(10);

    // Column X
    auto* colX = new QVBoxLayout();
    auto* lblTriadX = new QLabel(grpRot);
    lblTriadX->setPixmap(createTriadPixmap('X'));
    lblTriadX->setAlignment(Qt::AlignCenter);
    colX->addWidget(lblTriadX);
    auto* hRotX = new QHBoxLayout();
    hRotX->addWidget(new QLabel("X:", grpRot));
    m_spinRotX = new QDoubleSpinBox(grpRot);
    m_spinRotX->setRange(-360.0, 360.0);
    m_spinRotX->setDecimals(1);
    m_spinRotX->setSuffix("°");
    hRotX->addWidget(m_spinRotX);
    colX->addLayout(hRotX);

    auto* hQuickX = new QHBoxLayout();
    auto* btnMinus90X = new QPushButton(QStringLiteral("↶ -90°"), grpRot);
    auto* btnPlus90X  = new QPushButton(QStringLiteral("+90° ↷"), grpRot);
    btnMinus90X->setStyleSheet("padding: 2px 4px; font-size: 11px;");
    btnPlus90X->setStyleSheet("padding: 2px 4px; font-size: 11px;");
    btnMinus90X->setToolTip(tr("Rotate 90° Counter-Clockwise"));
    btnPlus90X->setToolTip(tr("Rotate 90° Clockwise"));
    connect(btnMinus90X, &QPushButton::clicked, this, [this] { onRotateStep('X',  90.0); });
    connect(btnPlus90X,  &QPushButton::clicked, this, [this] { onRotateStep('X', -90.0); });
    hQuickX->addWidget(btnMinus90X);
    hQuickX->addWidget(btnPlus90X);
    colX->addLayout(hQuickX);

    m_chkMirrorX = new QCheckBox(tr("Mirror"), grpRot);
    colX->addWidget(m_chkMirrorX);
    rotLayout->addLayout(colX);

    // Column Y
    auto* colY = new QVBoxLayout();
    auto* lblTriadY = new QLabel(grpRot);
    lblTriadY->setPixmap(createTriadPixmap('Y'));
    lblTriadY->setAlignment(Qt::AlignCenter);
    colY->addWidget(lblTriadY);
    auto* hRotY = new QHBoxLayout();
    hRotY->addWidget(new QLabel("Y:", grpRot));
    m_spinRotY = new QDoubleSpinBox(grpRot);
    m_spinRotY->setRange(-360.0, 360.0);
    m_spinRotY->setDecimals(1);
    m_spinRotY->setSuffix("°");
    hRotY->addWidget(m_spinRotY);
    colY->addLayout(hRotY);

    auto* hQuickY = new QHBoxLayout();
    auto* btnMinus90Y = new QPushButton(QStringLiteral("↶ -90°"), grpRot);
    auto* btnPlus90Y  = new QPushButton(QStringLiteral("+90° ↷"), grpRot);
    btnMinus90Y->setStyleSheet("padding: 2px 4px; font-size: 11px;");
    btnPlus90Y->setStyleSheet("padding: 2px 4px; font-size: 11px;");
    btnMinus90Y->setToolTip(tr("Rotate 90° Counter-Clockwise"));
    btnPlus90Y->setToolTip(tr("Rotate 90° Clockwise"));
    connect(btnMinus90Y, &QPushButton::clicked, this, [this] { onRotateStep('Y',  90.0); });
    connect(btnPlus90Y,  &QPushButton::clicked, this, [this] { onRotateStep('Y', -90.0); });
    hQuickY->addWidget(btnMinus90Y);
    hQuickY->addWidget(btnPlus90Y);
    colY->addLayout(hQuickY);

    m_chkMirrorY = new QCheckBox(tr("Mirror"), grpRot);
    colY->addWidget(m_chkMirrorY);
    rotLayout->addLayout(colY);

    // Column Z
    auto* colZ = new QVBoxLayout();
    auto* lblTriadZ = new QLabel(grpRot);
    lblTriadZ->setPixmap(createTriadPixmap('Z'));
    lblTriadZ->setAlignment(Qt::AlignCenter);
    colZ->addWidget(lblTriadZ);
    auto* hRotZ = new QHBoxLayout();
    hRotZ->addWidget(new QLabel("Z:", grpRot));
    m_spinRotZ = new QDoubleSpinBox(grpRot);
    m_spinRotZ->setRange(-360.0, 360.0);
    m_spinRotZ->setDecimals(1);
    m_spinRotZ->setSuffix("°");
    hRotZ->addWidget(m_spinRotZ);
    colZ->addLayout(hRotZ);

    auto* hQuickZ = new QHBoxLayout();
    auto* btnMinus90Z = new QPushButton(QStringLiteral("↶ -90°"), grpRot);
    auto* btnPlus90Z  = new QPushButton(QStringLiteral("+90° ↷"), grpRot);
    btnMinus90Z->setStyleSheet("padding: 2px 4px; font-size: 11px;");
    btnPlus90Z->setStyleSheet("padding: 2px 4px; font-size: 11px;");
    btnMinus90Z->setToolTip(tr("Rotate 90° Counter-Clockwise"));
    btnPlus90Z->setToolTip(tr("Rotate 90° Clockwise"));
    connect(btnMinus90Z, &QPushButton::clicked, this, [this] { onRotateStep('Z',  90.0); });
    connect(btnPlus90Z,  &QPushButton::clicked, this, [this] { onRotateStep('Z', -90.0); });
    hQuickZ->addWidget(btnMinus90Z);
    hQuickZ->addWidget(btnPlus90Z);
    colZ->addLayout(hQuickZ);

    m_chkMirrorZ = new QCheckBox(tr("Mirror"), grpRot);
    colZ->addWidget(m_chkMirrorZ);
    rotLayout->addLayout(colZ);

    rotMainLayout->addLayout(rotLayout);
    mainLayout->addWidget(grpRot);

    // 3. Size & Scale Group
    auto* grpSize = new QGroupBox(tr("Model Size"), this);
    auto* sizeLayout = new QVBoxLayout(grpSize);
    sizeLayout->setSpacing(6);

    auto* hQuickScaleLayout = new QHBoxLayout();

    m_btnMetersToMm = new QPushButton(tr("Meters → mm (×1000)"), grpSize);
    m_btnMetersToMm->setStyleSheet("padding: 2px 8px; font-weight: bold; background-color: #455a64; color: white;");
    m_btnMetersToMm->setToolTip(tr("Scales model from meters to millimeters (multiplies by 1000)."));
    hQuickScaleLayout->addWidget(m_btnMetersToMm);

    m_btnFitMaterial = new QPushButton(tr("Fit to Material"), grpSize);
    m_btnFitMaterial->setStyleSheet("padding: 2px 8px; font-weight: bold; background-color: #2e7d32; color: white;");
    m_btnFitMaterial->setToolTip(tr("Proportionally scales model to fit within 90% of material stock boundaries."));
    hQuickScaleLayout->addWidget(m_btnFitMaterial);

    hQuickScaleLayout->addStretch();
    sizeLayout->addLayout(hQuickScaleLayout);

    auto* colsSizeLayout = new QHBoxLayout();
    colsSizeLayout->setSpacing(10);

    core::Point3D initSize = m_origBbox.size();
    if (initSize.x <= 0.0) initSize.x = 10.0;
    if (initSize.y <= 0.0) initSize.y = 10.0;
    if (initSize.z <= 0.0) initSize.z = 5.0;

    double initScale = 100.0;
    // Auto-detect dimensions modeled in meters (e.g. 3D mesh models < 20 mm max dimension)
    if (initSize.x > 0.0 && initSize.x < 20.0 && initSize.y < 20.0 && initSize.z < 20.0) {
        initScale = 100000.0; // 1000x scale
        initSize.x *= 1000.0;
        initSize.y *= 1000.0;
        initSize.z *= 1000.0;
    }

    // Column X
    auto* colSizeX = new QVBoxLayout();
    m_chkLinkX = new QCheckBox(tr("Link X:"), grpSize);
    m_chkLinkX->setChecked(true);
    colSizeX->addWidget(m_chkLinkX);
    auto* hSzX = new QHBoxLayout();
    hSzX->addWidget(new QLabel(tr("Size"), grpSize));
    m_spinSizeX = new QDoubleSpinBox(grpSize);
    UnitSpinHelper::configure(m_spinSizeX, SpinUnitKind::FineLength, 0.0001, 100000.0, 0.5, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinSizeX, initSize.x, m_displayUnit, true);
    hSzX->addWidget(m_spinSizeX);
    colSizeX->addLayout(hSzX);
    auto* hScX = new QHBoxLayout();
    hScX->addWidget(new QLabel(tr("Scale X:"), grpSize));
    m_spinScaleX = new QDoubleSpinBox(grpSize);
    m_spinScaleX->setRange(0.001, 1000000.0);
    m_spinScaleX->setDecimals(1);
    m_spinScaleX->setSuffix(" %");
    m_spinScaleX->setValue(initScale);
    hScX->addWidget(m_spinScaleX);
    colSizeX->addLayout(hScX);
    colsSizeLayout->addLayout(colSizeX);

    // Column Y
    auto* colSizeY = new QVBoxLayout();
    m_chkLinkY = new QCheckBox(tr("Link Y:"), grpSize);
    m_chkLinkY->setChecked(true);
    colSizeY->addWidget(m_chkLinkY);
    auto* hSzY = new QHBoxLayout();
    hSzY->addWidget(new QLabel(tr("Size"), grpSize));
    m_spinSizeY = new QDoubleSpinBox(grpSize);
    UnitSpinHelper::configure(m_spinSizeY, SpinUnitKind::FineLength, 0.0001, 100000.0, 0.5, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinSizeY, initSize.y, m_displayUnit, true);
    hSzY->addWidget(m_spinSizeY);
    colSizeY->addLayout(hSzY);
    auto* hScY = new QHBoxLayout();
    hScY->addWidget(new QLabel(tr("Scale Y:"), grpSize));
    m_spinScaleY = new QDoubleSpinBox(grpSize);
    m_spinScaleY->setRange(0.001, 1000000.0);
    m_spinScaleY->setDecimals(1);
    m_spinScaleY->setSuffix(" %");
    m_spinScaleY->setValue(initScale);
    hScY->addWidget(m_spinScaleY);
    colSizeY->addLayout(hScY);
    colsSizeLayout->addLayout(colSizeY);

    // Column Z
    auto* colSizeZ = new QVBoxLayout();
    m_chkLinkZ = new QCheckBox(tr("Link Z:"), grpSize);
    m_chkLinkZ->setChecked(true);
    colSizeZ->addWidget(m_chkLinkZ);
    auto* hSzZ = new QHBoxLayout();
    hSzZ->addWidget(new QLabel(tr("Size"), grpSize));
    m_spinSizeZ = new QDoubleSpinBox(grpSize);
    UnitSpinHelper::configure(m_spinSizeZ, SpinUnitKind::FineLength, 0.0001, 100000.0, 0.5, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinSizeZ, initSize.z, m_displayUnit, true);
    hSzZ->addWidget(m_spinSizeZ);
    colSizeZ->addLayout(hSzZ);
    auto* hScZ = new QHBoxLayout();
    hScZ->addWidget(new QLabel(tr("Scale Z:"), grpSize));
    m_spinScaleZ = new QDoubleSpinBox(grpSize);
    m_spinScaleZ->setRange(0.001, 1000000.0);
    m_spinScaleZ->setDecimals(1);
    m_spinScaleZ->setSuffix(" %");
    m_spinScaleZ->setValue(initScale);
    hScZ->addWidget(m_spinScaleZ);
    colSizeZ->addLayout(hScZ);
    colsSizeLayout->addLayout(colSizeZ);

    sizeLayout->addLayout(colsSizeLayout);
    mainLayout->addWidget(grpSize);

    // 4. Combine Mode
    auto* modeLayout = new QHBoxLayout();
    modeLayout->addWidget(new QLabel(tr("Combine Mode:"), this));
    m_comboCombineMode = new QComboBox(this);
    m_comboCombineMode->addItem(tr("Merge High (Highest points)"), static_cast<int>(relief::ProjectionCombineMode::MergeHigh));
    m_comboCombineMode->addItem(tr("Add (Stack height)"), static_cast<int>(relief::ProjectionCombineMode::Add));
    m_comboCombineMode->addItem(tr("Replace (Overwrite)"), static_cast<int>(relief::ProjectionCombineMode::Replace));
    m_comboCombineMode->addItem(tr("Merge Low (Lowest points)"), static_cast<int>(relief::ProjectionCombineMode::MergeLow));
    modeLayout->addWidget(m_comboCombineMode);
    mainLayout->addLayout(modeLayout);

    // 5. Action Buttons (Apply, Paste, Paste to New Layer, Cancel/Close)
    auto* btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(8);

    m_btnApply = new QPushButton(tr("Apply"), this);
    m_btnApply->setStyleSheet("padding: 6px 14px; font-weight: bold;");
    btnLayout->addWidget(m_btnApply);

    m_btnPaste = new QPushButton(tr("Paste"), this);
    m_btnPaste->setStyleSheet("background-color: #2e7d32; color: white; font-weight: bold; padding: 6px 14px;");
    btnLayout->addWidget(m_btnPaste);

    m_btnClose = new QPushButton(tr("Cancel"), this);
    m_btnClose->setStyleSheet("padding: 6px 14px;");
    btnLayout->addWidget(m_btnClose);

    mainLayout->addLayout(btnLayout);

    // Initial update of size labels
    updateCurrentSizeLabels();

    // Signal connections
    connect(m_btnCenterModel, &QPushButton::clicked, this, &Paste3DModelDialog::onCenterInModelClicked);
    connect(m_anchorGroup, &QButtonGroup::idClicked, this, &Paste3DModelDialog::onBaseAnchorChanged);

    connect(m_spinPosX, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onPositionChanged);
    connect(m_spinPosY, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onPositionChanged);
    connect(m_spinPosZ, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onPositionChanged);

    connect(m_spinRotX, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onRotationChanged);
    connect(m_spinRotY, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onRotationChanged);
    connect(m_spinRotZ, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onRotationChanged);
    connect(m_chkMirrorX, &QCheckBox::toggled, this, &Paste3DModelDialog::onRotationChanged);
    connect(m_chkMirrorY, &QCheckBox::toggled, this, &Paste3DModelDialog::onRotationChanged);
    connect(m_chkMirrorZ, &QCheckBox::toggled, this, &Paste3DModelDialog::onRotationChanged);

    connect(m_spinSizeX, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onSizeMmChanged);
    connect(m_spinSizeY, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onSizeMmChanged);
    connect(m_spinSizeZ, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onSizeMmChanged);

    connect(m_spinScaleX, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onScalePercentChanged);
    connect(m_spinScaleY, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onScalePercentChanged);
    connect(m_spinScaleZ, &QDoubleSpinBox::valueChanged, this, &Paste3DModelDialog::onScalePercentChanged);

    connect(m_btnMetersToMm, &QPushButton::clicked, this, &Paste3DModelDialog::onMetersToMmClicked);
    connect(m_btnFitMaterial, &QPushButton::clicked, this, &Paste3DModelDialog::onFitToMaterialClicked);
    connect(m_btnOrientFlat, &QPushButton::clicked, this, &Paste3DModelDialog::onOrientFlatClicked);
    connect(m_btnApply, &QPushButton::clicked, this, &Paste3DModelDialog::onApplyClicked);
    connect(m_btnPaste, &QPushButton::clicked, this, &Paste3DModelDialog::onPasteClicked);
    connect(m_btnClose, &QPushButton::clicked, this, &Paste3DModelDialog::onCloseClicked);
}

void Paste3DModelDialog::onRotateStep(char axis, double deltaDeg) {
    if (m_originalMesh.empty()) return;

    // Preserve current scale percentages
    double curScaleX = m_spinScaleX ? m_spinScaleX->value() : 100.0;
    double curScaleY = m_spinScaleY ? m_spinScaleY->value() : 100.0;
    double curScaleZ = m_spinScaleZ ? m_spinScaleZ->value() : 100.0;

    m_originalMesh.centerAt(core::Point3D(0.0, 0.0, 0.0));
    if (axis == 'X') {
        m_originalMesh.rotateX(deltaDeg);
        if (!m_chkLinkY || !m_chkLinkY->isChecked()) {
            std::swap(curScaleY, curScaleZ);
        }
    } else if (axis == 'Y') {
        m_originalMesh.rotateY(deltaDeg);
        if (!m_chkLinkX || !m_chkLinkX->isChecked()) {
            std::swap(curScaleX, curScaleZ);
        }
    } else if (axis == 'Z') {
        m_originalMesh.rotateZ(deltaDeg);
        if (!m_chkLinkX || !m_chkLinkX->isChecked()) {
            std::swap(curScaleX, curScaleY);
        }
    }

    m_origBbox = m_originalMesh.boundingBox();
    core::Point3D newSz = m_origBbox.size();

    m_updating = true;
    if (m_spinRotX) m_spinRotX->setValue(0.0);
    if (m_spinRotY) m_spinRotY->setValue(0.0);
    if (m_spinRotZ) m_spinRotZ->setValue(0.0);

    if (m_spinScaleX) m_spinScaleX->setValue(curScaleX);
    if (m_spinScaleY) m_spinScaleY->setValue(curScaleY);
    if (m_spinScaleZ) m_spinScaleZ->setValue(curScaleZ);

    if (m_spinSizeX) UnitSpinHelper::writeMm(m_spinSizeX, newSz.x * (curScaleX / 100.0), m_displayUnit);
    if (m_spinSizeY) UnitSpinHelper::writeMm(m_spinSizeY, newSz.y * (curScaleY / 100.0), m_displayUnit);
    if (m_spinSizeZ) UnitSpinHelper::writeMm(m_spinSizeZ, newSz.z * (curScaleZ / 100.0), m_displayUnit);
    m_updating = false;

    updateCurrentSizeLabels();
    onApplyClicked();
}

void Paste3DModelDialog::onOrientFlatClicked() {
    core::Point3D sz = m_origBbox.size();
    if (sz.x <= 0.0 || sz.y <= 0.0 || sz.z <= 0.0) return;

    double curScaleX = m_spinScaleX ? m_spinScaleX->value() : 100.0;
    double curScaleY = m_spinScaleY ? m_spinScaleY->value() : 100.0;
    double curScaleZ = m_spinScaleZ ? m_spinScaleZ->value() : 100.0;

    m_originalMesh.centerAt(core::Point3D(0.0, 0.0, 0.0));
    if (sz.y < sz.x && sz.y < sz.z) {
        // Smallest is Y -> Rotate X by 90° to lay flat on Z
        m_originalMesh.rotateX(90.0);
        if (!m_chkLinkY || !m_chkLinkY->isChecked()) {
            std::swap(curScaleY, curScaleZ);
        }
    } else if (sz.x < sz.y && sz.x < sz.z) {
        // Smallest is X -> Rotate Y by 90° to lay flat on Z
        m_originalMesh.rotateY(90.0);
        if (!m_chkLinkX || !m_chkLinkX->isChecked()) {
            std::swap(curScaleX, curScaleZ);
        }
    }
    m_origBbox = m_originalMesh.boundingBox();
    core::Point3D newSz = m_origBbox.size();

    m_updating = true;
    if (m_spinRotX) m_spinRotX->setValue(0.0);
    if (m_spinRotY) m_spinRotY->setValue(0.0);
    if (m_spinRotZ) m_spinRotZ->setValue(0.0);

    if (m_spinScaleX) m_spinScaleX->setValue(curScaleX);
    if (m_spinScaleY) m_spinScaleY->setValue(curScaleY);
    if (m_spinScaleZ) m_spinScaleZ->setValue(curScaleZ);

    if (m_spinSizeX) UnitSpinHelper::writeMm(m_spinSizeX, newSz.x * (curScaleX / 100.0), m_displayUnit);
    if (m_spinSizeY) UnitSpinHelper::writeMm(m_spinSizeY, newSz.y * (curScaleY / 100.0), m_displayUnit);
    if (m_spinSizeZ) UnitSpinHelper::writeMm(m_spinSizeZ, newSz.z * (curScaleZ / 100.0), m_displayUnit);
    m_updating = false;

    updateCurrentSizeLabels();
    onCenterInModelClicked();
}

void Paste3DModelDialog::onMetersToMmClicked() {
    if (m_updating) return;
    double newScaleX = (m_spinScaleX ? m_spinScaleX->value() : 100.0) * 1000.0;
    double newScaleY = (m_spinScaleY ? m_spinScaleY->value() : 100.0) * 1000.0;
    double newScaleZ = (m_spinScaleZ ? m_spinScaleZ->value() : 100.0) * 1000.0;

    m_updating = true;
    if (m_spinScaleX) m_spinScaleX->setValue(newScaleX);
    if (m_spinScaleY) m_spinScaleY->setValue(newScaleY);
    if (m_spinScaleZ) m_spinScaleZ->setValue(newScaleZ);

    core::Point3D origSz = m_origBbox.size();
    if (m_spinSizeX) UnitSpinHelper::writeMm(m_spinSizeX, origSz.x * (newScaleX / 100.0), m_displayUnit);
    if (m_spinSizeY) UnitSpinHelper::writeMm(m_spinSizeY, origSz.y * (newScaleY / 100.0), m_displayUnit);
    if (m_spinSizeZ) UnitSpinHelper::writeMm(m_spinSizeZ, origSz.z * (newScaleZ / 100.0), m_displayUnit);
    m_updating = false;

    updateCurrentSizeLabels();
    onApplyClicked();
}

void Paste3DModelDialog::onFitToMaterialClicked() {
    if (m_updating) return;
    core::Point3D origSz = m_origBbox.size();
    if (origSz.x <= 1e-4 || origSz.y <= 1e-4) return;

    auto stockBounds = m_stock.physicalBounds();
    double targetW = stockBounds.width() * 0.9;
    double targetH = stockBounds.height() * 0.9;

    double ratioX = targetW / origSz.x;
    double ratioY = targetH / origSz.y;
    double uniformRatio = std::min(ratioX, ratioY);
    if (uniformRatio <= 0.0) uniformRatio = 1.0;

    double newScale = uniformRatio * 100.0;

    m_updating = true;
    if (m_spinScaleX) m_spinScaleX->setValue(newScale);
    if (m_spinScaleY) m_spinScaleY->setValue(newScale);
    if (m_spinScaleZ) m_spinScaleZ->setValue(newScale);

    if (m_spinSizeX) UnitSpinHelper::writeMm(m_spinSizeX, origSz.x * uniformRatio, m_displayUnit);
    if (m_spinSizeY) UnitSpinHelper::writeMm(m_spinSizeY, origSz.y * uniformRatio, m_displayUnit);
    if (m_spinSizeZ) UnitSpinHelper::writeMm(m_spinSizeZ, origSz.z * uniformRatio, m_displayUnit);
    m_updating = false;

    updateCurrentSizeLabels();
    onCenterInModelClicked();
}

void Paste3DModelDialog::setStockMaterial(const core::StockMaterial& stock) {
    const auto oldBounds = m_stock.physicalBounds();
    const auto newBounds = stock.physicalBounds();
    const double dx = newBounds.minPoint.x - oldBounds.minPoint.x;
    const double dy = newBounds.minPoint.y - oldBounds.minPoint.y;

    m_stock = stock;

    if ((std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) && m_spinPosX && m_spinPosY) {
        m_updating = true;
        UnitSpinHelper::writeMm(m_spinPosX, UnitSpinHelper::readMm(m_spinPosX, m_displayUnit) + dx, m_displayUnit);
        UnitSpinHelper::writeMm(m_spinPosY, UnitSpinHelper::readMm(m_spinPosY, m_displayUnit) + dy, m_displayUnit);
        m_updating = false;
    }
    onApplyClicked();
}

void Paste3DModelDialog::onCenterInModelClicked() {
    auto bounds = m_stock.physicalBounds();
    core::Point2D center = bounds.center();
    m_updating = true;
    m_selectedAnchor = 4;
    m_radBaseAnchor[4]->setChecked(true);
    UnitSpinHelper::writeMm(m_spinPosX, center.x, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinPosY, center.y, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinPosZ, 0.0, m_displayUnit);
    m_updating = false;
    onApplyClicked();
}

void Paste3DModelDialog::onPositionChanged() {
    if (m_updating) return;
    onApplyClicked();
}

void Paste3DModelDialog::onRotationChanged() {
    if (m_updating) return;
    onApplyClicked();
}

void Paste3DModelDialog::onSizeMmChanged() {
    if (m_updating) return;
    int axis = 0;
    if (sender() == m_spinSizeY) axis = 1;
    else if (sender() == m_spinSizeZ) axis = 2;
    recomputeTransform(true, axis);
}

void Paste3DModelDialog::onScalePercentChanged() {
    if (m_updating) return;
    int axis = 0;
    if (sender() == m_spinScaleY) axis = 1;
    else if (sender() == m_spinScaleZ) axis = 2;
    recomputeTransform(false, axis);
}

void Paste3DModelDialog::onBaseAnchorChanged(int id) {
    if (id < 0 || id > 4) return;
    relief::Mesh3D mesh = transformedMesh();
    auto curBbox = mesh.boundingBox();
    if (!curBbox.isValid) {
        m_selectedAnchor = id;
        return;
    }

    double newX = curBbox.minPt.x;
    double newY = curBbox.minPt.y;
    double newZ = curBbox.minPt.z;

    switch (id) {
        case 0: // TL
            newX = curBbox.minPt.x;
            newY = curBbox.maxPt.y;
            break;
        case 1: // TR
            newX = curBbox.maxPt.x;
            newY = curBbox.maxPt.y;
            break;
        case 2: // BL
            newX = curBbox.minPt.x;
            newY = curBbox.minPt.y;
            break;
        case 3: // BR
            newX = curBbox.maxPt.x;
            newY = curBbox.minPt.y;
            break;
        case 4: // Center
        default:
            newX = (curBbox.minPt.x + curBbox.maxPt.x) * 0.5;
            newY = (curBbox.minPt.y + curBbox.maxPt.y) * 0.5;
            break;
    }

    m_updating = true;
    m_selectedAnchor = id;
    UnitSpinHelper::writeMm(m_spinPosX, newX, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinPosY, newY, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinPosZ, newZ, m_displayUnit);
    m_updating = false;
    onApplyClicked();
}

void Paste3DModelDialog::onApplyClicked() {
    emit previewMeshUpdated(transformedMesh());
}

void Paste3DModelDialog::onPasteClicked() {
    emit pasteRequested(transformedMesh(), combineMode());
}

void Paste3DModelDialog::onCloseClicked() {
    close();
}

void Paste3DModelDialog::recomputeTransform(bool fromMm, int axis) {
    m_updating = true;
    core::Point3D origSz = m_origBbox.size();
    if (origSz.x <= 0.0) origSz.x = 1.0;
    if (origSz.y <= 0.0) origSz.y = 1.0;
    if (origSz.z <= 0.0) origSz.z = 1.0;

    double ratio = 1.0;
    if (fromMm) {
        if (axis == 1) ratio = UnitSpinHelper::readMm(m_spinSizeY, m_displayUnit) / origSz.y;
        else if (axis == 2) ratio = UnitSpinHelper::readMm(m_spinSizeZ, m_displayUnit) / origSz.z;
        else ratio = UnitSpinHelper::readMm(m_spinSizeX, m_displayUnit) / origSz.x;

        if (axis == 0 || m_chkLinkX->isChecked()) {
            UnitSpinHelper::writeMm(m_spinSizeX, origSz.x * ratio, m_displayUnit);
            m_spinScaleX->setValue(ratio * 100.0);
        }
        if (axis == 1 || m_chkLinkY->isChecked()) {
            UnitSpinHelper::writeMm(m_spinSizeY, origSz.y * ratio, m_displayUnit);
            m_spinScaleY->setValue(ratio * 100.0);
        }
        if (axis == 2 || m_chkLinkZ->isChecked()) {
            UnitSpinHelper::writeMm(m_spinSizeZ, origSz.z * ratio, m_displayUnit);
            m_spinScaleZ->setValue(ratio * 100.0);
        }
    } else {
        double scaleVal = 100.0;
        if (axis == 1) scaleVal = m_spinScaleY->value();
        else if (axis == 2) scaleVal = m_spinScaleZ->value();
        else scaleVal = m_spinScaleX->value();

        ratio = scaleVal / 100.0;
        if (axis == 0 || m_chkLinkX->isChecked()) {
            m_spinScaleX->setValue(scaleVal);
            UnitSpinHelper::writeMm(m_spinSizeX, origSz.x * ratio, m_displayUnit);
        }
        if (axis == 1 || m_chkLinkY->isChecked()) {
            m_spinScaleY->setValue(scaleVal);
            UnitSpinHelper::writeMm(m_spinSizeY, origSz.y * ratio, m_displayUnit);
        }
        if (axis == 2 || m_chkLinkZ->isChecked()) {
            m_spinScaleZ->setValue(scaleVal);
            UnitSpinHelper::writeMm(m_spinSizeZ, origSz.z * ratio, m_displayUnit);
        }
    }

    updateCurrentSizeLabels();
    m_updating = false;
}

void Paste3DModelDialog::updateDisplayUnits() {
    const core::Unit nextUnit = core::AppSettings::instance().data().displayUnit;
    if (nextUnit == m_displayUnit) {
        updateCurrentSizeLabels();
        return;
    }
    const core::Unit prevUnit = m_displayUnit;
    m_updating = true;
    UnitSpinHelper::convertUnits(m_spinPosX, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinPosY, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinPosZ, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinSizeX, SpinUnitKind::FineLength, 0.0001, 100000.0, 0.5, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinSizeY, SpinUnitKind::FineLength, 0.0001, 100000.0, 0.5, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinSizeZ, SpinUnitKind::FineLength, 0.0001, 100000.0, 0.5, prevUnit, nextUnit);
    m_displayUnit = nextUnit;
    m_updating = false;
    updateCurrentSizeLabels();
}

void Paste3DModelDialog::updateCurrentSizeLabels() {
    if (!m_lblCurrentSizeX || !m_lblCurrentSizeY || !m_lblCurrentSizeZ) return;
    const double szX = m_spinSizeX ? UnitSpinHelper::readMm(m_spinSizeX, m_displayUnit) : 0.0;
    const double szY = m_spinSizeY ? UnitSpinHelper::readMm(m_spinSizeY, m_displayUnit) : 0.0;
    const double szZ = m_spinSizeZ ? UnitSpinHelper::readMm(m_spinSizeZ, m_displayUnit) : 0.0;
    const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);

    m_lblCurrentSizeX->setText(tr("X: %1%2").arg(core::AppSettings::mmToUnit(szX, m_displayUnit), 0, 'f', dec).arg(sfx));
    m_lblCurrentSizeY->setText(tr("Y: %1%2").arg(core::AppSettings::mmToUnit(szY, m_displayUnit), 0, 'f', dec).arg(sfx));
    m_lblCurrentSizeZ->setText(tr("Z: %1%2").arg(core::AppSettings::mmToUnit(szZ, m_displayUnit), 0, 'f', dec).arg(sfx));
}

relief::Mesh3D Paste3DModelDialog::transformedMesh() const {
    relief::Mesh3D mesh = m_originalMesh;
    if (mesh.empty()) return mesh;

    mesh.centerAt(core::Point3D(0.0, 0.0, 0.0));

    double sx = (m_spinScaleX ? m_spinScaleX->value() : 100.0) / 100.0;
    double sy = (m_spinScaleY ? m_spinScaleY->value() : 100.0) / 100.0;
    double sz = (m_spinScaleZ ? m_spinScaleZ->value() : 100.0) / 100.0;

    if (m_chkMirrorX && m_chkMirrorX->isChecked()) sx = -sx;
    if (m_chkMirrorY && m_chkMirrorY->isChecked()) sy = -sy;
    if (m_chkMirrorZ && m_chkMirrorZ->isChecked()) sz = -sz;

    mesh.scale(sx, sy, sz);

    if (m_spinRotX && std::abs(m_spinRotX->value()) > 1e-4) mesh.rotateX(m_spinRotX->value());
    if (m_spinRotY && std::abs(m_spinRotY->value()) > 1e-4) mesh.rotateY(m_spinRotY->value());
    if (m_spinRotZ && std::abs(m_spinRotZ->value()) > 1e-4) mesh.rotateZ(m_spinRotZ->value());

    auto curBbox = mesh.boundingBox();
    if (!curBbox.isValid) return mesh;

    const double targetX = m_spinPosX ? UnitSpinHelper::readMm(m_spinPosX, m_displayUnit) : 0.0;
    const double targetY = m_spinPosY ? UnitSpinHelper::readMm(m_spinPosY, m_displayUnit) : 0.0;
    const double targetZ = m_spinPosZ ? UnitSpinHelper::readMm(m_spinPosZ, m_displayUnit) : 0.0;

    double anchorX = (curBbox.minPt.x + curBbox.maxPt.x) * 0.5;
    double anchorY = (curBbox.minPt.y + curBbox.maxPt.y) * 0.5;
    double anchorZ = curBbox.minPt.z;

    switch (m_selectedAnchor) {
        case 0: // TL
            anchorX = curBbox.minPt.x;
            anchorY = curBbox.maxPt.y;
            break;
        case 1: // TR
            anchorX = curBbox.maxPt.x;
            anchorY = curBbox.maxPt.y;
            break;
        case 2: // BL
            anchorX = curBbox.minPt.x;
            anchorY = curBbox.minPt.y;
            break;
        case 3: // BR
            anchorX = curBbox.maxPt.x;
            anchorY = curBbox.minPt.y;
            break;
        case 4: // Center
        default:
            anchorX = (curBbox.minPt.x + curBbox.maxPt.x) * 0.5;
            anchorY = (curBbox.minPt.y + curBbox.maxPt.y) * 0.5;
            break;
    }

    double dx = targetX - anchorX;
    double dy = targetY - anchorY;
    double dz = targetZ - anchorZ;

    mesh.translate(dx, dy, dz);
    return mesh;
}

relief::ProjectionCombineMode Paste3DModelDialog::combineMode() const {
    int val = m_comboCombineMode ? m_comboCombineMode->currentData().toInt() : 0;
    return static_cast<relief::ProjectionCombineMode>(val);
}

} // namespace degmill::ui
